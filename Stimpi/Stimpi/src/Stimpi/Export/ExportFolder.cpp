#include "stpch.h"
#include "Stimpi/Export/ExportFolder.h"

#include "Stimpi/Utils/SystemUtils.h"

#include <yaml-cpp/yaml.h>

#include <set>

namespace Stimpi
{
	// Windows ignores the case
	static std::string ToKey(const std::filesystem::path& path)
	{
		std::string key = path.lexically_normal().generic_u8string();
		std::transform(key.begin(), key.end(), key.begin(), [](char c) { return c >= 'A' && c <= 'Z' ? (char)(c - 'A' + 'a') : c; });
		return key;
	}

	static bool IsFile(const std::filesystem::path& path)
	{
		auto type = std::filesystem::symlink_status(path).type();
		return type == std::filesystem::file_type::regular || type == std::filesystem::file_type::symlink;
	}

	ExportFolder::ExportFolder(const std::filesystem::path& dir)
	{
		if (dir.empty())
			throw std::runtime_error("No output folder is set");

		m_Dir = std::filesystem::absolute(dir).lexically_normal();
		if (!std::filesystem::exists(m_Dir))
			return;
		if (!std::filesystem::is_directory(m_Dir))
			throw std::runtime_error(fmt::format("The output folder is a file: {}", m_Dir.u8string()));

		if (std::filesystem::exists(GetListPath()))
			ReadList();
		else if (!std::filesystem::is_empty(m_Dir))
			throw std::runtime_error(fmt::format("The output folder has files that are not from an export: {}", m_Dir.u8string()));
	}

	void ExportFolder::Prepare(const std::vector<std::filesystem::path>& files)
	{
		std::set<std::string> previousFiles;
		for (auto& file : m_Files)
			previousFiles.insert(ToKey(file));

		for (auto& file : files)
		{
			CheckIsInside(file);
			if (previousFiles.count(ToKey(file)) == 0 && std::filesystem::exists(std::filesystem::symlink_status(m_Dir / file)))
				throw std::runtime_error(fmt::format("The output folder has a file that is not from an export: {}", file.u8string()));
		}

		DeleteFiles();
		WriteList(files);
		m_Files = files;
	}

	void ExportFolder::ReadList()
	{
		std::ifstream stream(GetListPath());
		YAML::Node files;
		try
		{
			files = YAML::Load(stream)["ExportManifest"]["Files"];
		}
		catch (const YAML::Exception&)
		{
		}
		if (!stream || !files || !files.IsSequence())
			throw std::runtime_error(fmt::format("The list of exported files can't be read: {}", GetListPath().u8string()));

		for (auto file : files)
		{
			auto path = std::filesystem::u8path(file.as<std::string>());
			CheckIsInside(path);
			m_Files.push_back(path);
		}
	}

	void ExportFolder::DeleteFiles()
	{
		// Deeper folders first
		auto isLonger = [](const std::filesystem::path& a, const std::filesystem::path& b) { return a.native().size() != b.native().size() ? a.native().size() > b.native().size() : a < b; };
		std::set<std::filesystem::path, decltype(isLonger)> dirs(isLonger);

		for (auto& file : m_Files)
		{
			if (IsFile(m_Dir / file))
				std::filesystem::remove(m_Dir / file);
			for (auto dir = file.parent_path(); !dir.empty(); dir = dir.parent_path())
				dirs.insert(dir);
		}

		for (auto& dir : dirs)
		{
			std::error_code error;	// It can have other files
			if (std::filesystem::is_empty(m_Dir / dir, error) && !error)
				std::filesystem::remove(m_Dir / dir, error);
		}
	}

	void ExportFolder::WriteList(const std::vector<std::filesystem::path>& files) const
	{
		YAML::Emitter out;
		out << YAML::BeginMap;
		{
			out << YAML::Key << "ExportManifest" << YAML::Value << YAML::BeginMap;
			{
				out << YAML::Key << "Files" << YAML::Value << YAML::BeginSeq;
				for (auto& file : files)
					out << file.generic_u8string();
				out << YAML::EndSeq;
			}
			out << YAML::EndMap;
		}
		out << YAML::EndMap;

		if (!FileSystem::WriteToFile(GetListPath(), out.c_str()))
			throw std::runtime_error(fmt::format("Failed to write {}", GetListPath().u8string()));
	}

	void ExportFolder::CheckIsInside(const std::filesystem::path& file) const
	{
		bool isInside = !file.empty() && !file.has_root_path() && std::find(file.begin(), file.end(), "..") == file.end();
		if (isInside)
		{
			// A folder in it can be a link to another one
			auto dir = std::filesystem::weakly_canonical((m_Dir / file).parent_path());
			auto relativePath = dir.lexically_relative(std::filesystem::weakly_canonical(m_Dir));
			isInside = !relativePath.empty() && *relativePath.begin() != "..";
		}
		if (!isInside)
			throw std::runtime_error(fmt::format("The path is not inside of the output folder: {}", file.u8string()));
	}
}
