#include "stpch.h"
#include "Stimpi/Utils/FilePath.h"

namespace Stimpi
{
	// Assets saved on Windows contain paths with '\', which only Windows treats as a separator
	static std::filesystem::path NormalizeSeparators(const std::filesystem::path& path)
	{
#ifdef _WIN32
		return path;
#else
		std::string str = path.string();
		std::replace(str.begin(), str.end(), '\\', '/');
		return str;
#endif
	}

	FilePath::FilePath(std::filesystem::path dir, std::string name)
	{
		m_FileDir = NormalizeSeparators(dir);
		m_FileName = name;
		m_FilePath = m_FileDir / NormalizeSeparators(name);
	}

	FilePath::FilePath(std::filesystem::path fullPath)
	{
		m_FilePath = NormalizeSeparators(fullPath);
		m_FileName = m_FilePath.filename().string();
		m_FileDir = m_FilePath.parent_path();
	}

	FilePath::FilePath(std::string fullPath)
		: FilePath(std::filesystem::path(fullPath))
	{
	}

	FilePath::FilePath(const char* fullPath)
		: FilePath(std::string(fullPath))
	{
	}

	// Return relative path to provided "basePath"
	std::filesystem::path FilePath::GetRelativePath(const std::filesystem::path& basePath)
	{
		return std::filesystem::relative(m_FilePath, basePath);
	}

}