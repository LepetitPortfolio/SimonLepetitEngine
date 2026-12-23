#include "FileReader.h"
#include <filesystem>
#include <stdexcept>

String FileReader::m_RootFolder;

std::vector<char> FileReader::ReadBinaryFile(const std::string& _Filename)
{
	std::ifstream file(_Filename, std::ios::ate | std::ios::binary);

	if (!file.is_open())
	{
		throw std::runtime_error("Failed to open file: " + _Filename);
	}

	const std::streampos end = file.tellg();
	if (end < 0)
	{
		throw std::runtime_error("Failed to determine file size: " + _Filename);
	}
	const auto fileSize = static_cast<std::size_t>(end);
	std::vector<char> buffer(fileSize);
	file.seekg(0);
	file.read(buffer.data(), static_cast<std::streamsize>(fileSize));
	if (!file)
	{
		throw std::runtime_error("Failed to read file: " + _Filename);
	}
	file.close();

	return buffer;
}

String FileReader::GetRootFolder()
{
	if (m_RootFolder.IsEmpty())
	{
		m_RootFolder = String(ENGINE_DIR);
	}

	return m_RootFolder;
}
