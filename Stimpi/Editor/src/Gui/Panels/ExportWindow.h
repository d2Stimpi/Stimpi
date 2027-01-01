#pragma once

#include "Stimpi/Export/ProjectExporter.h"

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace Stimpi
{
	/**
	 * Project > Export. Shows what an export contains before it is written.
	 *
	 * The settings of the game are saved in the project file, the output folder and the configuration in editor.ini
	 */
	class ExportWindow
	{
	public:
		void OnImGuiRender();

		static void ShowWindow(bool show);
		static bool IsVisible();

	private:
		void LoadOptions();
		// Finds the files again, and what is not saved
		void Update();
		void StartExport();
		void Export();

		void GameSettings();
		void AlwaysIncludedAssets();
		void OutputSettings();
		void Messages();
		void FileList();
		void Buttons();
		void ChangedFilesPopup();

	private:
		static bool s_Show;

		std::shared_ptr<Project> m_Project;		// the one that the options are from
		ExportOptions m_Options;

		bool m_ShowAssetPopup = false;
		std::vector<std::string> m_AssetPaths;	// in the popup

		bool m_NeedsUpdate = true;
		ExportManifest m_Manifest;
		std::vector<uint64_t> m_FileSizes;		// of m_Manifest.m_Files
		uint64_t m_TotalSize = 0;
		bool m_HasUnsavedScene = false;
		bool m_HasUnsavedSettings = false;

		// Of the last export, empty if there was none since the window was opened or something was changed
		std::string m_Result;
		bool m_IsExported = false;
	};
}
