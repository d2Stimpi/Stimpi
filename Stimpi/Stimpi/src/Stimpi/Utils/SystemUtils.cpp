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

	std::string System::ExecuteCmd(const std::string& cmd)
	{
		std::system(cmd.c_str());
		return "";
	}
}