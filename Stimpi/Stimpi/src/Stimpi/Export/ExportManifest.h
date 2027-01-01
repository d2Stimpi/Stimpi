#pragma once

#include "Stimpi/Core/Core.h"
#include "Stimpi/Asset/AssetManagerEditor.h"

#include <filesystem>
#include <string>
#include <vector>

namespace Stimpi
{
	enum class ExportFileType { Binary, Asset, EngineResource, Script, Mono };

	struct ExportFile
	{
		ExportFileType m_Type = ExportFileType::Asset;
		std::filesystem::path m_Source;			// absolute
		std::filesystem::path m_Destination;	// relative to the output dir
		std::string m_ReferencedBy;				// the first asset or script DLL that uses it, empty for files that every game has
	};

	// Everything that an exported game needs
	struct ST_API ExportManifest
	{
		std::vector<ExportFile> m_Files;
		AssetRegistry m_Registry;				// only the exported assets, all paths are relative to the assets folder
		std::vector<std::string> m_Warnings;	// the export can continue
		std::vector<std::string> m_Errors;		// the export can't continue

		// Each destination and each message is only added once
		void AddFile(const ExportFile& file);
		void AddWarning(const std::string& message);
		void AddError(const std::string& message);
	};
}
