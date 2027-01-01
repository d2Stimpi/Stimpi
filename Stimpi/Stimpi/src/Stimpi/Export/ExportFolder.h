#pragma once

#include "Stimpi/Core/Core.h"

#include <filesystem>
#include <string>
#include <vector>

namespace Stimpi
{
	/**
	 * The folder that a game is exported to. export_manifest.yaml in it lists the files of the last export,
	 * so the next one can delete them, and nothing else.
	 *
	 * Order of an export: Prepare, AddFile for each file before it is written, then Finish, also if writing failed.
	 * All functions throw a std::exception on failure. File paths are relative to the folder.
	 */
	class ST_API ExportFolder
	{
	public:
		// Only reads. Fails if the folder has files that are not from an export, or that were changed after it
		explicit ExportFolder(const std::filesystem::path& dir);

		const std::filesystem::path& GetDir() const { return m_Dir; }

		// Deletes the files of the last export, and lists the new ones, so the next export cleans up if the application is closed.
		// Nothing is changed if a new file would replace one that is not from the last export
		void Prepare(const std::vector<std::filesystem::path>& files);
		// Creates the folder of the file, and returns its absolute path
		std::filesystem::path AddFile(const std::filesystem::path& file);
		// Lists the files that were really written, with their checksums
		void Finish();

	private:
		struct ListedFile
		{
			std::filesystem::path m_Path;
			std::string m_Checksum;		// empty if the export was not finished
		};

		void ReadList();
		void CheckNewFiles(const std::vector<std::filesystem::path>& files) const;
		void DeleteFiles();
		void WriteList() const;

		void CheckIsInside(const std::filesystem::path& file) const;
		std::filesystem::path GetListPath() const { return m_Dir / "export_manifest.yaml"; }

	private:
		std::filesystem::path m_Dir;	// absolute
		std::vector<ListedFile> m_Files;
		std::vector<std::filesystem::path> m_WrittenFiles;
	};
}
