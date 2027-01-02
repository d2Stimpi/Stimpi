#pragma once

#include "Stimpi/Core/Core.h"
#include "Stimpi/Utils/FilePath.h"

namespace Stimpi
{
	using FileTimeType = std::filesystem::file_time_type;

	class ST_API FileSystem
	{
	public:
		static char* ReadBytes(const FilePath& filePath, uint32_t* outSize);
		static FileTimeType LastWriteTime(const FilePath& filePath);
		// Replaces the content of the file, and creates its folder if needed. Logs an error and returns false on failure
		static bool WriteToFile(const FilePath& filePath, const std::string& content);
		// Compares the files byte by byte. Throws std::filesystem::filesystem_error if the size of one can't be read, ex: it is missing
		static bool HasSameContent(const std::filesystem::path& first, const std::filesystem::path& second);
	};

	class ST_API System
	{
	public:
		static std::string ExecuteCmd(const std::string& cmd);
	};
}