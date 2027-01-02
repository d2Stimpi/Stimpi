#include "stpch.h"
#include "Stimpi/Utils/SystemUtils.h"

#include "Stimpi/Log.h"

#include <cstdlib>

namespace Stimpi
{
	char* FileSystem::ReadBytes(const FilePath& filePath, uint32_t* outSize)
	{
		std::ifstream stream(filePath.string(), std::ios::binary | std::ios::ate);

		if (!stream)
		{
			ST_CORE_ERROR("Failed to open {}", filePath.string());
			return nullptr;
		}

		std::streampos end = stream.tellg();
		stream.seekg(0, std::ios::beg);
		uint32_t size = end - stream.tellg();

		if (size == 0)
		{
			ST_CORE_ERROR("Failed to read {} - file is empty", filePath.string());
			return nullptr;
		}

		char* buffer = new char[size];
		stream.read((char*)buffer, size);
		stream.close();

		*outSize = size;
		return buffer;
	}

	Stimpi::FileTimeType FileSystem::LastWriteTime(const FilePath& filePath)
	{
		return std::filesystem::last_write_time(filePath.GetPath());
	}

	bool FileSystem::WriteToFile(const FilePath& filePath, const std::string& content)
	{
		// Ex: a new project doesn't have all folders yet. If it fails, so does writing the file
		std::error_code error;
		std::filesystem::create_directories(filePath.GetPath().parent_path(), error);

		std::ofstream stream(filePath.GetPath());
		stream << content << std::endl;
		stream.close();

		if (!stream)
		{
			ST_CORE_ERROR("Failed to write {}", filePath.string());
			return false;
		}

		return true;
	}

	bool FileSystem::HasSameContent(const std::filesystem::path& first, const std::filesystem::path& second)
	{
		if (std::filesystem::file_size(first) != std::filesystem::file_size(second))
			return false;

		std::ifstream firstFile(first, std::ios::binary);
		std::ifstream secondFile(second, std::ios::binary);
		return firstFile && secondFile &&
			std::equal(std::istreambuf_iterator<char>(firstFile), std::istreambuf_iterator<char>(), std::istreambuf_iterator<char>(secondFile));
	}

	std::string System::ExecuteCmd(const std::string& cmd)
	{
		std::system(cmd.c_str());
		return "";
	}
}