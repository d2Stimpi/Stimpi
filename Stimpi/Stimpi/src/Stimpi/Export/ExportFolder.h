#pragma once

#include "Stimpi/Core/Core.h"

#include <filesystem>
#include <vector>

namespace Stimpi
{
	/**
	 * The folder that a game is exported to. export_manifest.yaml in it lists the files of the last export,
	 * so the next one can delete them, and nothing else.
	 *
	 * All functions throw a std::exception on failure. File paths are relative to the folder.
	 */
	class ST_API ExportFolder
	{
	public:
		// Only reads. Fails if the folder has files, but not from an export
		explicit ExportFolder(const std::filesystem::path& dir);

		const std::filesystem::path& GetDir() const { return m_Dir; }

		// Deletes the files of the last export, and writes the list of the new ones. They have to be written after it,
		// then the next export also cleans up if this one fails halfway.
		// Nothing is changed if one of the files exists, and is not from the last export
		void Prepare(const std::vector<std::filesystem::path>& files);

	private:
		void ReadList();
		void DeleteFiles();
		void WriteList(const std::vector<std::filesystem::path>& files) const;

		void CheckIsInside(const std::filesystem::path& file) const;
		std::filesystem::path GetListPath() const { return m_Dir / "export_manifest.yaml"; }

	private:
		std::filesystem::path m_Dir;	// absolute
		std::vector<std::filesystem::path> m_Files;	// of the last export
	};
}
