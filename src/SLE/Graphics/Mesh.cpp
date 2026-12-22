#include "Mesh.h"

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include "../Engine.h"
#include "../Core/Transform.h"
#include "../Core/GlobalFunctionLibrary.h"
#include "../System/VulkanSwapchain.h"
#include "../Common/Error.h"

#include <cassert>

Mesh::Mesh(Model* _Model, Shader* _Shader, Texture* _Texture)
{
	m_Model = _Model;
	m_Shader = _Shader;
	m_Texture = _Texture;

	CreateConvertedVertexBuffer();

	CreateUniformBuffers();

	CreateDescriptorPool();

	UpdateDescriptorSets();
}

Mesh::~Mesh()
{
	Cleanup();
}

void Mesh::Draw(Transform* _Transform, VulkanFrameInfo& _FrameInfo)
{
	UpdateUniforms(_Transform, _FrameInfo.Camera, _FrameInfo.CurrentFrameIndexInFlight);

	VkCommandBuffer cmd = _FrameInfo.CommandBuffer;

	vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, m_Shader->GetPipeline());

	vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS,m_Shader->GetPipelineLayout(), 0, 1, &m_DescriptorSets[_FrameInfo.CurrentFrameIndexInFlight], 0, nullptr);

	VkBuffer vertexBuffers[] = { m_ConvertedVertexBuffer };
	VkDeviceSize offsets[] = { 0 };
	vkCmdBindVertexBuffers(cmd, 0, 1, vertexBuffers, offsets);

	vkCmdBindIndexBuffer(cmd, m_Model->GetIndexBuffer(), 0, VK_INDEX_TYPE_UINT32);

	VulkanPlatform* vulkanPlatform = GlobalFunctionLibrary::GetVulkanPlatform();
	VkExtent2D extent = vulkanPlatform->GetVulkanSwapchain()->GetExtent();

	CommandBufferRecordInfo commandBufferRecordInfo{};
	commandBufferRecordInfo.CommandBuffer = cmd;
	commandBufferRecordInfo.ImageIndex = _FrameInfo.CurrentFrameIndexInFlight;
	commandBufferRecordInfo.RenderPass = vulkanPlatform->GetVulkanRenderer()->GetRenderPass();
	commandBufferRecordInfo.Framebuffer = vulkanPlatform->GetFrameBuffer(_FrameInfo.CurrentFrameIndexInFlight);
	commandBufferRecordInfo.Extent = extent;
	commandBufferRecordInfo.Pipeline = m_Shader->GetPipeline();
	commandBufferRecordInfo.PipelineLayout = m_Shader->GetPipelineLayout();
	commandBufferRecordInfo.VertexBuffer = m_ConvertedVertexBuffer;
	commandBufferRecordInfo.IndexBuffer = m_Model->GetIndexBuffer();
	commandBufferRecordInfo.DescriptorSets = &m_DescriptorSets;
	commandBufferRecordInfo.CurrentFrame = _FrameInfo.CurrentFrameIndexInFlight;
	commandBufferRecordInfo.IndexCount = static_cast<uint32_t>(m_Model->GetIndices().size());

	GlobalFunctionLibrary::GetVulkanPlatform()->GetCommandManager()->RecordCommandBuffer(commandBufferRecordInfo);

}

void Mesh::Cleanup()
{
	VulkanPlatform* platform = GlobalFunctionLibrary::GetVulkanPlatform();
	
	if (!platform)
	{
		return;
	}

	VkDevice device = platform->GetDevice()->GetLogicalDevice();

	for (size_t i = 0; i < m_UniformBuffers.size(); i++)
	{
		if (m_UniformBuffersMemory[i] != VK_NULL_HANDLE)
		{
			vkUnmapMemory(device, m_UniformBuffersMemory[i]);
		}

		GlobalFunctionLibrary::GetVulkanPlatform()->GetBufferManager()->DestroyBuffer(m_UniformBuffers[i], m_UniformBuffersMemory[i]);
	}

	GlobalFunctionLibrary::GetVulkanPlatform()->GetBufferManager()->DestroyBuffer(m_ConvertedVertexBuffer, m_ConvertedVertexBufferMemory);

	if (m_DescriptorPool != VK_NULL_HANDLE)
	{
		vkDestroyDescriptorPool(device, m_DescriptorPool, nullptr);
		m_DescriptorPool = VK_NULL_HANDLE;
	}
}

void Mesh::UpdateDescriptorSets()
{
	Engine* engine = GlobalFunctionLibrary::GetEngine();

	if ((engine == nullptr) || (m_Shader == nullptr))
	{
		return;
	}

	VulkanDevice* vulkanDevice = GlobalFunctionLibrary::GetVulkanPlatform()->GetDevice();

	int maxFramesInFlight = GlobalFunctionLibrary::GetConfig()->MaxFramesInFlight;
	std::vector<VkDescriptorSetLayout> setLayouts(maxFramesInFlight, m_Shader->GetDescriptorSetLayout());

	m_DescriptorSets = std::vector<VkDescriptorSet>(maxFramesInFlight);

	VkDescriptorSetAllocateInfo setAllocateInfo{};
	setAllocateInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
	setAllocateInfo.descriptorPool = m_DescriptorPool;
	setAllocateInfo.descriptorSetCount = static_cast<uint32_t>(maxFramesInFlight);
	setAllocateInfo.pSetLayouts = setLayouts.data();

	if (vkAllocateDescriptorSets(vulkanDevice->GetLogicalDevice(), &setAllocateInfo, m_DescriptorSets.data()) != VK_SUCCESS)
	{
		Err() << "failed to allocate descriptor sets!" << std::endl;
	}

	for (size_t frameIndex = 0; frameIndex < maxFramesInFlight; frameIndex++)
	{
		auto layoutBindings = m_Shader->GetLayoutBinding();

		std::vector<VkWriteDescriptorSet> writeDescriptorSets{};

		std::vector<VkDescriptorBufferInfo> descriptorUniformBufferInfos{};
		std::vector<VkDescriptorImageInfo> descriptorImageInfos{};
		std::vector<VkDescriptorBufferInfo> descriptorStorageBufferInfos{};

		for (auto& layoutBinding : layoutBindings)
		{
			switch (layoutBinding.descriptorType)
			{
				case VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER:
				{
					VkDescriptorBufferInfo descriptorUniformBufferInfo{};
					descriptorUniformBufferInfo.buffer = GetUniformBuffer(frameIndex);
					descriptorUniformBufferInfo.offset = 0;
					descriptorUniformBufferInfo.range = sizeof(UniformBufferObject);

					descriptorUniformBufferInfos.push_back(descriptorUniformBufferInfo);

					m_Shader->GenertateUniformBufferDescriptorSetLayout(layoutBinding, m_DescriptorSets[frameIndex], descriptorUniformBufferInfos[descriptorUniformBufferInfos.size() - 1], writeDescriptorSets);
					break;
				}
				case VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER:
				{
					if (m_Texture)
					{
						VkDescriptorImageInfo descriptorImageInfo{};
						descriptorImageInfo.imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
						descriptorImageInfo.imageView = m_Texture->GetTextureImageView();
						descriptorImageInfo.sampler = m_Texture->GetTextureSampler();

						descriptorImageInfos.push_back(descriptorImageInfo);

						m_Shader->GenertateCombinedImageSamplerDescriptorSetLayout(layoutBinding, m_DescriptorSets[frameIndex], descriptorImageInfos[descriptorImageInfos.size() - 1], writeDescriptorSets);
					}
					else
					{
						Err() << "Mesh: binding COMBINED_IMAGE_SAMPLER déclaré mais aucune texture fournie !" << std::endl;
					}
					break;
				}
				case VK_DESCRIPTOR_TYPE_STORAGE_BUFFER:
				{
					VkDescriptorBufferInfo descriptorStorageBufferInfo{};

					descriptorStorageBufferInfos.push_back(descriptorStorageBufferInfo);
					m_Shader->GenertateStorageBufferDescriptorSetLayout(layoutBinding, m_DescriptorSets[frameIndex], descriptorStorageBufferInfos[descriptorStorageBufferInfos.size() - 1], writeDescriptorSets);
					
					break;
				}
			}
		}

		vkUpdateDescriptorSets(vulkanDevice->GetLogicalDevice(), static_cast<uint32_t>(writeDescriptorSets.size()), writeDescriptorSets.data(), 0, nullptr);
	}

}

void Mesh::CreateConvertedVertexBuffer()
{
	switch (m_Shader->GetVertexSize())
	{
		case sizeof(EmptyVertex) :
		{
			std::vector<EmptyVertex> emptyVertices;
			emptyVertices.reserve(m_Model->GetVertices().size());
			for (const StandardVertex& v : m_Model->GetVertices())
			{
				emptyVertices.push_back(EmptyVertex::ToVertexType(v, sizeof(StandardVertex)));
			}
			VulkanBufferManager* bufferManager = GlobalFunctionLibrary::GetVulkanPlatform()->GetBufferManager();
			bufferManager->CreateVertexBuffer(emptyVertices, m_ConvertedVertexBuffer, m_ConvertedVertexBufferMemory);
			return;
		}
		case sizeof(BasicVertex) :
		{
			std::vector<BasicVertex> basicVertices;
			basicVertices.reserve(m_Model->GetVertices().size());
			for (const StandardVertex& v : m_Model->GetVertices())
			{
				basicVertices.push_back(BasicVertex::ToVertexType(v, sizeof(StandardVertex)));
			}
			VulkanBufferManager* bufferManager = GlobalFunctionLibrary::GetVulkanPlatform()->GetBufferManager();
			bufferManager->CreateVertexBuffer(basicVertices, m_ConvertedVertexBuffer, m_ConvertedVertexBufferMemory);
			return;
		}
		case sizeof(ColoredVertex) :
		{
			std::vector<ColoredVertex> coloredVertices;
			coloredVertices.reserve(m_Model->GetVertices().size());
			for (const StandardVertex& v : m_Model->GetVertices())
			{
				coloredVertices.push_back(ColoredVertex::ToVertexType(v, sizeof(StandardVertex)));
			}
			VulkanBufferManager* bufferManager = GlobalFunctionLibrary::GetVulkanPlatform()->GetBufferManager();
			bufferManager->CreateVertexBuffer(coloredVertices, m_ConvertedVertexBuffer, m_ConvertedVertexBufferMemory);
			return;
		}
		case sizeof(StandardVertex) :
		{
			std::vector<StandardVertex> standardVertices;
			standardVertices.reserve(m_Model->GetVertices().size());
			for (const StandardVertex& v : m_Model->GetVertices())
			{
				standardVertices.push_back(v);
			}
			VulkanBufferManager* bufferManager = GlobalFunctionLibrary::GetVulkanPlatform()->GetBufferManager();
			bufferManager->CreateVertexBuffer(standardVertices, m_ConvertedVertexBuffer, m_ConvertedVertexBufferMemory);
			return;
		}
		case sizeof(Vertex) :
		{
			std::vector<Vertex> vertexVertices;
			vertexVertices.reserve(m_Model->GetVertices().size());
			for (const StandardVertex& v : m_Model->GetVertices())
			{
				vertexVertices.push_back(Vertex::ToVertexType(v, sizeof(StandardVertex)));
			}
			VulkanBufferManager* bufferManager = GlobalFunctionLibrary::GetVulkanPlatform()->GetBufferManager();
			bufferManager->CreateVertexBuffer(vertexVertices, m_ConvertedVertexBuffer, m_ConvertedVertexBufferMemory);
			return;
		}
		default:
			Err() << "Mesh: Type de vertex non supporté par le pipeline !" << std::endl;
			return; 
	}
}

void Mesh::CreateUniformBuffers()
{
	int maxFramesInFlight = GlobalFunctionLibrary::GetConfig()->MaxFramesInFlight;
	VulkanBufferManager* bufferManager = GlobalFunctionLibrary::GetVulkanPlatform()->GetBufferManager();

	bufferManager->CreateUniformBuffer(maxFramesInFlight, m_UniformBuffers, m_UniformBuffersMemory, m_UniformBuffersMapped);

}

void Mesh::CreateDescriptorPool()
{
	int maxFramesInFlight = GlobalFunctionLibrary::GetConfig()->MaxFramesInFlight;
	VulkanDevice* vulkanDevice = GlobalFunctionLibrary::GetVulkanPlatform()->GetDevice();

	std::array<VkDescriptorPoolSize, 3> poolSizes{};
	poolSizes[0].type = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
	poolSizes[0].descriptorCount = static_cast<uint32_t>(maxFramesInFlight);
	poolSizes[1].type = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
	poolSizes[1].descriptorCount = static_cast<uint32_t>(maxFramesInFlight);
	poolSizes[2].type = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;   // ← AJOUTÉ
	poolSizes[2].descriptorCount = static_cast<uint32_t>(maxFramesInFlight);

	VkDescriptorPoolCreateInfo poolCreateInfo{};
	poolCreateInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
	poolCreateInfo.poolSizeCount = static_cast<uint32_t>(poolSizes.size());
	poolCreateInfo.pPoolSizes = poolSizes.data();
	poolCreateInfo.maxSets = static_cast<uint32_t>(maxFramesInFlight);

	if (vkCreateDescriptorPool(vulkanDevice->GetLogicalDevice(), &poolCreateInfo, nullptr, &m_DescriptorPool) != VK_SUCCESS)
	{
		Err() << "failed to create descriptor pool!" << std::endl;
	}
}

void Mesh::UpdateUniforms(Transform* _Transform, CameraBase* _Camera, uint32_t _ImageIndex)
{

	UniformBufferObject ubo{};

	glm::mat4 translation = glm::translate(glm::mat4(1.0f), _Transform->GetPosition());
	glm::mat4 rotation = glm::rotate(glm::mat4(1.0f), glm::radians(_Transform->GetRotation().x), glm::vec3(1.0f, 0.0f, 0.0f));
	rotation = glm::rotate(rotation, glm::radians(_Transform->GetRotation().y), glm::vec3(0.0f, 1.0f, 0.0f));
	rotation = glm::rotate(rotation, glm::radians(_Transform->GetRotation().z), glm::vec3(0.0f, 0.0f, 1.0f));
	glm::mat4 scaling = glm::scale(glm::mat4(1.0f), _Transform->GetScale());
	ubo.Model = translation * rotation * scaling;

	//ubo.View = glm::lookAt(glm::vec3(2.0f, 2.0f, 2.0f), glm::vec3(0.0f, 0.0f, 0.0f), glm::vec3(0.0f, 0.0f, 1.0f));
	//ubo.Proj = glm::perspective(glm::radians(45.0f), vulkanSwapchain_->getExtent().width / (float)vulkanSwapchain_->getExtent().height, 0.1f, 10.0f);
	ubo.View = _Camera->GetView();
	ubo.InverseView = _Camera->GetInverseView();
	ubo.Projection = _Camera->GetProjection();
	ubo.Projection[1][1] *= -1;

	//std::cout << "Proj[1][1]=" << ubo.Projection[1][1] << " View[3][2]=" << ubo.View[3][2] << std::endl;
	//std::cout << "indices=" << m_Model->GetIndices().size()	<< " vertices=" << m_Model->GetVertices().size() << std::endl;

	memcpy(m_UniformBuffersMapped[_ImageIndex], &ubo, sizeof(ubo));
}
