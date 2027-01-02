#include "stpch.h"
#include "Stimpi/Export/ExportFolder.h"

#include "Stimpi/Export/PathKey.h"
#include "Stimpi/Utils/SystemUtils.h"

#include <yaml-cpp/yaml.h>

#include <set>

namespace Stimpi
{
	static bool IsFile(const std::filesystem::path& path)
	{
		auto type = std::filesystem::symlink_status(path).type();
		return type == std::filesystem::file_type::regular || type == std::filesystem::file_type::symlink;
	}

	static bool Exists(const std::filesystem::path& path)
	{
		// A link to a missing file exists too
		return std::filesystem::exists(std::filesystem::symlink_status(path));
	}

	// FNV-1a, 64 bit
	static std::string GetChecksum(const std::filesystem::path& path)
	{
		std::ifstream stream(path, std::ios::binary);
		if (!stream)
			throw std::runtime_error(fmt::format("Failed to read {}", path.u8string()));

		uint64_t hash = 0xcbf29ce484222325;
		std::vector<char> buffer(1 << 16);
		while (stream.read(buffer.data(), buffer.size()) || stream.gcount() > 0)
		{
			const char* data = buffer.data();
			for (std::streamsize i = 0, count = stream.gcount(); i < count; i++)
				hash = (hash ^ (uint8_t)data[i]) * 0x100000001b3;
		}
		return fmt::format("{:016x}", hash);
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

		if (Exists(GetListPath()))
			ReadList();
		else if (!std::filesystem::is_empty(m_Dir))
			throw std::runtime_error(fmt::format("The output folder has files that are not from an export. Choose another one, or delete it: {}", m_Dir.u8string()));
	}

	std::vector<std::filesystem::path> ExportFolder::GetChangedFiles() const
	{
		std::vector<std::filesystem::path> files;
		for (auto& file : m_Files)
		{
			if (file.m_IsChanged)
				files.push_back(file.m_Path);
		}
		return files;
	}

	void ExportFolder::KeepFile(const std::filesystem::path& file)
	{
		m_KeptFiles.insert(GetPathKey(FindChangedFile(file).m_Path));
	}

	void ExportFolder::ReplaceFile(const std::filesystem::path& file)
	{
		FindChangedFile(file).m_IsReplaced = true;
	}

	bool ExportFolder::IsKept(const std::filesystem::path& file) const
	{
		return m_KeptFiles.count(GetPathKey(file)) != 0;
	}

	void ExportFolder::RemoveFilesFromList()
	{
		m_Files.erase(std::remove_if(m_Files.begin(), m_Files.end(), [&](const ListedFile& file) { return !IsKept(file.m_Path); }), m_Files.end());
	}

	ExportFolder::ListedFile& ExportFolder::FindChangedFile(const std::filesystem::path& file)
	{
		std::string key = GetPathKey(file);
		for (auto& listedFile : m_Files)
		{
			if (listedFile.m_IsChanged && GetPathKey(listedFile.m_Path) == key)
				return listedFile;
		}
		throw std::runtime_error(fmt::format("{} was not changed after the last export", file.u8string()));
	}

	void ExportFolder::Prepare(const std::vector<std::filesystem::path>& files)
	{
		for (auto& file : m_Files)
		{
			if (file.m_IsChanged && !IsKept(file.m_Path) && !file.m_IsReplaced)
				throw std::runtime_error(fmt::format("{} was changed after the last export", (m_Dir / file.m_Path).u8string()));
		}

		CheckNewFiles(files);
		DeleteFiles();

		// The old checksum of a file that is kept stays in the list, so it is still known that it was changed
		RemoveFilesFromList();
		for (auto& file : files)
		{
			if (!IsKept(file))
				m_Files.push_back({ file, "" });
		}
		m_WrittenFiles.clear();
		WriteList();
	}

	std::filesystem::path ExportFolder::AddFile(const std::filesystem::path& file)
	{
		m_WrittenFiles.push_back(file);
		auto path = m_Dir / file;
		std::filesystem::create_directories(path.parent_path());
		return path;
	}

	void ExportFolder::Finish()
	{
		RemoveFilesFromList();
		for (auto& file : m_WrittenFiles)
		{
			if (IsFile(m_Dir / file))
				m_Files.push_back({ file, GetChecksum(m_Dir / file) });
		}
		WriteList();
	}

	void ExportFolder::CheckNewFiles(const std::vector<std::filesystem::path>& files) const
	{
		std::set<std::string> previousFiles;
		for (auto& file : m_Files)
			previousFiles.insert(GetPathKey(file.m_Path));

		std::set<std::string> newFiles;
		for (auto& file : files)
		{
			CheckIsInside(file);
			if (!newFiles.insert(GetPathKey(file)).second)
				throw std::runtime_error(fmt::format("Two files would be exported to {}", file.u8string()));

			// The file, and each folder that it is in
			for (auto path = file; !path.empty(); path = path.parent_path())
			{
				auto target = m_Dir / path;
				bool isDeleted = previousFiles.count(GetPathKey(path)) != 0 && IsFile(target) && (path == file || !IsKept(path));
				bool isUsable = path != file && std::filesystem::is_directory(target);
				if (Exists(target) && !isDeleted && !isUsable)
					throw std::runtime_error(fmt::format("The output folder has something that is not from an export, where the game needs its own file: {}", path.u8string()));
			}
		}
	}

	void ExportFolder::ReadList()
	{
		std::string error = fmt::format("The list of exported files can't be read: {}", GetListPath().u8string());
		try
		{
			std::ifstream stream(GetListPath());
			YAML::Node files = YAML::Load(stream)["ExportManifest"]["Files"];
			if (!stream || !files || !files.IsSequence())
				throw std::runtime_error(error);

			for (auto file : files)
			{
				// Lists without checksums have only the path
				bool hasChecksum = file.IsMap();
				std::string path = (hasChecksum ? file["Path"] : file).as<std::string>();
				m_Files.push_back({ std::filesystem::u8path(path), hasChecksum && file["Checksum"] ? file["Checksum"].as<std::string>() : "" });
			}
		}
		catch (const YAML::Exception&)
		{
			throw std::runtime_error(error);
		}

		for (auto& file : m_Files)
		{
			CheckIsInside(file.m_Path);
			auto path = m_Dir / file.m_Path;
			if (!file.m_Checksum.empty() && IsFile(path) && GetChecksum(path) != file.m_Checksum)
				file.m_IsChanged = true;
		}
	}

	void ExportFolder::DeleteFiles()
	{
		// The exe and the DLLs next to it first. If the game is running, they can't be deleted, and nothing is lost
		std::stable_partition(m_Files.begin(), m_Files.end(), [](const ListedFile& file) { return !file.m_Path.has_parent_path(); });
		std::stable_partition(m_Files.begin(), m_Files.end(), [](const ListedFile& file) { return GetPathKey(file.m_Path.extension()) == ".exe"; });

		// Deeper folders first
		auto isLonger = [](const std::filesystem::path& a, const std::filesystem::path& b) { return a.native().size() != b.native().size() ? a.native().size() > b.native().size() : a < b; };
		std::set<std::filesystem::path, decltype(isLonger)> dirs(isLonger);

		for (auto& file : m_Files)
		{
			if (IsKept(file.m_Path))
				continue;

			auto path = m_Dir / file.m_Path;
			std::error_code error;
			if (IsFile(path) && !std::filesystem::remove(path, error))
				throw std::runtime_error(fmt::format("Failed to delete {}. Is the game still running?", path.u8string()));

			for (auto dir = file.m_Path.parent_path(); !dir.empty(); dir = dir.parent_path())
				dirs.insert(dir);
		}

		for (auto& dir : dirs)
		{
			std::error_code error;	// It can have other files
			if (std::filesystem::is_empty(m_Dir / dir, error) && !error)
				std::filesystem::remove(m_Dir / dir, error);
		}
	}

	void ExportFolder::WriteList() const
	{
		YAML::Emitter out;
		out << YAML::BeginMap;
		{
			out << YAML::Key << "ExportManifest" << YAML::Value << YAML::BeginMap;
			{
				out << YAML::Key << "Files" << YAML::Value << YAML::BeginSeq;
				for (auto& file : m_Files)
				{
					out << YAML::BeginMap;
					out << YAML::Key << "Path" << YAML::Value << file.m_Path.generic_u8string();
					if (!file.m_Checksum.empty())
						out << YAML::Key << "Checksum" << YAML::Value << file.m_Checksum;
					out << YAML::EndMap;
				}
				out << YAML::EndSeq;
			}
			out << YAML::EndMap;
		}
		out << YAML::EndMap;

		// The old list is kept if this fails, ex: because the disk is full
		auto newListPath = GetListPath();
		newListPath += ".tmp";
		std::filesystem::remove(newListPath);
		if (!FileSystem::WriteToFile(newListPath, out.c_str()))
			throw std::runtime_error(fmt::format("Failed to write {}", newListPath.u8string()));
		std::filesystem::rename(newListPath, GetListPath());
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
		if (GetPathKey(file) == GetPathKey(GetListPath().filename()))
			throw std::runtime_error(fmt::format("{} can't be an exported file", file.u8string()));
	}
}
