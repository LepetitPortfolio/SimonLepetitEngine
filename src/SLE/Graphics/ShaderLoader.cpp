#include "ShaderLoader.h"

#include "spirv_reflect.h"

#include "../Common/FileReader.h"
#include "../Core/GlobalFunctionLibrary.h"
#include "../System/AssetDataManager.h"
#include "../System/AssetDataManagerBase.h"

#include <unordered_map>
#include <algorithm>
#include <stdexcept>

Shader* ShaderLoader::LoadVertexFragmentShader(std::string _ShaderName, const char* _VertexShaderFilename, const char* _FragmentShaderFilename, size_t _VertexSize)
{
	std::vector<VkDescriptorSetLayoutBinding> bindings;
	ShaderCodeSettings vertexShaderSettings{};
	ShaderCodeSettings fragmentShaderSettings{};

	vertexShaderSettings.ShaderCode = FileReader::ReadBinaryFile(_VertexShaderFilename);
	fragmentShaderSettings.ShaderCode = FileReader::ReadBinaryFile(_FragmentShaderFilename);

	ReflectShaderBindings(ShaderType::VERTEX_SHADER, vertexShaderSettings.ShaderCode, &bindings);
	ReflectShaderBindings(ShaderType::FRAGMENT_SHADER, fragmentShaderSettings.ShaderCode, &bindings);

	ShaderSettings shaderSettings{};
	shaderSettings.ShaderName = _ShaderName;
	shaderSettings.Bindings = bindings;

	shaderSettings.RenderPass = GlobalFunctionLibrary::GetVulkanPlatform()->GetVulkanRenderer()->GetRenderPass();

	shaderSettings.PipelineShaderInfo.push_back(CreateShaderProgram(ShaderType::VERTEX_SHADER, vertexShaderSettings.ShaderCode, vertexShaderSettings.ShaderModule));
	shaderSettings.PipelineShaderInfo.push_back(CreateShaderProgram(ShaderType::FRAGMENT_SHADER, fragmentShaderSettings.ShaderCode, fragmentShaderSettings.ShaderModule));

	shaderSettings.ShaderCodeInfos[VK_SHADER_STAGE_VERTEX_BIT] = vertexShaderSettings;
	shaderSettings.ShaderCodeInfos[VK_SHADER_STAGE_FRAGMENT_BIT] = fragmentShaderSettings;

	shaderSettings.ShaderStageFlags = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT;

	switch (_VertexSize)
	{
		case sizeof(EmptyVertex) :
		{
			shaderSettings.VertexInputBindingDescriptions = EmptyVertex::GetBindingDescription();
			shaderSettings.VertexInputAttributeDescriptions = EmptyVertex::GetAttributeDescriptions();
			break;
		}
		case sizeof(BasicVertex) :
		{
			shaderSettings.VertexInputBindingDescriptions = BasicVertex::GetBindingDescription();
			shaderSettings.VertexInputAttributeDescriptions = BasicVertex::GetAttributeDescriptions();
			break;
		}
		case sizeof(ColoredVertex) :
		{
			shaderSettings.VertexInputBindingDescriptions = ColoredVertex::GetBindingDescription();
			shaderSettings.VertexInputAttributeDescriptions = ColoredVertex::GetAttributeDescriptions();
			break;
		}
		case sizeof(StandardVertex) :
		{
			shaderSettings.VertexInputBindingDescriptions = StandardVertex::GetBindingDescription();
			shaderSettings.VertexInputAttributeDescriptions = StandardVertex::GetAttributeDescriptions();
			break;
		}
		case sizeof(Vertex) :
		{
			shaderSettings.VertexInputBindingDescriptions = Vertex::GetBindingDescription();
			shaderSettings.VertexInputAttributeDescriptions = Vertex::GetAttributeDescriptions();
			break;
		}
		default:
			Err() << "Mesh: Type de vertex non supporté par le pipeline !" << std::endl;
			shaderSettings.VertexInputBindingDescriptions = EmptyVertex::GetBindingDescription();
			shaderSettings.VertexInputAttributeDescriptions = EmptyVertex::GetAttributeDescriptions();
			break;
	}

	shaderSettings.VertexSize = _VertexSize;

	Shader* shader = new Shader(shaderSettings);

	//	vkDestroyShaderModule(GlobalFunctionLibrary::GetVulkanDevice(), vertShaderModule, nullptr);
	//	vkDestroyShaderModule(GlobalFunctionLibrary::GetVulkanDevice(), fragShaderModule, nullptr);

	return shader;
}


void ShaderLoader::ReflectShaderBindings(ShaderType _ShaderType, const std::vector<char>& _ShaderCode, std::vector<VkDescriptorSetLayoutBinding>* _Bindings)
{
	SpvReflectShaderModule module;
	SpvReflectResult result = spvReflectCreateShaderModule(_ShaderCode.size(), reinterpret_cast<const uint32_t*>(_ShaderCode.data()), &module);

	if (result != SPV_REFLECT_RESULT_SUCCESS)
	{
		throw std::runtime_error("Impossible de charger le module SPIR-V pour la réflexion.");
	}


	// Parcourir chaque descriptor set
	for (uint32_t setIndex = 0; setIndex < module.descriptor_set_count; ++setIndex)
	{
		SpvReflectDescriptorSet& descriptorSet = module.descriptor_sets[setIndex];

		// Parcourir chaque binding dans le set
		for (uint32_t bindingIndex = 0; bindingIndex < descriptorSet.binding_count; ++bindingIndex)
		{
			SpvReflectDescriptorBinding& binding = *descriptorSet.bindings[bindingIndex];

			VkDescriptorSetLayoutBinding layoutBinding{};

			layoutBinding.binding = binding.binding;
			layoutBinding.descriptorType = static_cast<VkDescriptorType>(binding.descriptor_type);
			layoutBinding.descriptorCount = binding.count;
			layoutBinding.stageFlags = static_cast<VkShaderStageFlagBits>(_ShaderType);


			auto existing = std::find_if(_Bindings->begin(), _Bindings->end(), [&](const VkDescriptorSetLayoutBinding& candidate)
			{
				return candidate.binding == layoutBinding.binding;
			});
			if (existing == _Bindings->end())
			{
				_Bindings->push_back(layoutBinding);
			}
			else
			{
				if (existing->descriptorType != layoutBinding.descriptorType || existing->descriptorCount != layoutBinding.descriptorCount)
				{
					spvReflectDestroyShaderModule(&module);
					throw std::runtime_error("incompatible shader descriptor declarations for the same binding");
				}
				existing->stageFlags |= layoutBinding.stageFlags;
			}
		}
	}

	spvReflectDestroyShaderModule(&module);
}

VkPipelineShaderStageCreateInfo ShaderLoader::CreateShaderProgram(ShaderType _ShaderType, std::vector<char>& _ShaderCode, VkShaderModule& _OutShaderModule)
{
	_OutShaderModule = CreateShaderModule(_ShaderCode);

	VkPipelineShaderStageCreateInfo shaderStageCreateInfo{};
	shaderStageCreateInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
	shaderStageCreateInfo.stage = static_cast<VkShaderStageFlagBits>(_ShaderType);
	shaderStageCreateInfo.module = _OutShaderModule;
	shaderStageCreateInfo.pName = "main";
	return shaderStageCreateInfo;
}

VkShaderModule ShaderLoader::CreateShaderModule(const std::vector<char>& _ShaderCode)
{
	VkShaderModule shaderModule;
	VkShaderModuleCreateInfo shaderModuleCreateInfo{};
	shaderModuleCreateInfo.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
	shaderModuleCreateInfo.codeSize = _ShaderCode.size();
	shaderModuleCreateInfo.pCode = reinterpret_cast<const uint32_t*>(_ShaderCode.data());

	if (vkCreateShaderModule(GlobalFunctionLibrary::GetVulkanDevice()->GetLogicalDevice(), &shaderModuleCreateInfo, nullptr, &shaderModule) != VK_SUCCESS)
	{
		throw std::runtime_error("failed to create shader module!");
	}

	return shaderModule;
}
