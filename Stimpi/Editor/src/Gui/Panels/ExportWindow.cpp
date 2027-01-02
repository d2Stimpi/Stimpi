#include "stpch.h"
#include "Gui/Panels/ExportWindow.h"

#include "EditorSettings.h"
#include "Gui/Components/SearchPopup.h"
#include "Gui/EditorUtils.h"

#include "Stimpi/Log.h"
#include "Stimpi/Core/ProjectManager.h"
#include "Stimpi/Core/Window.h"
#include "Stimpi/Scene/SceneManager.h"
#include "Stimpi/Utils/PlatformUtils.h"

#include "ImGui/src/imgui.h"

#include <SDL.h>

#include <set>

namespace Stimpi
{
	static constexpr const char* s_UnsavedScenePopup = "Unsaved scene##Export";
	static constexpr const char* s_ChangedFilesPopup = "Changed files##Export";
	static constexpr const char* s_AssetPopup = "AssetSearch##Export";

	static const ImVec4 s_ErrorColor = { 0.95f, 0.40f, 0.35f, 1.0f };
	static const ImVec4 s_WarningColor = { 0.95f, 0.75f, 0.30f, 1.0f };
	static const ImVec4 s_SuccessColor = { 0.45f, 0.85f, 0.45f, 1.0f };

	static constexpr ExportBuildConfig s_BuildConfigs[] = { ExportBuildConfig::Release, ExportBuildConfig::Debug, ExportBuildConfig::Dist };

	bool ExportWindow::s_Show = false;

	static const char* FileTypeToString(ExportFileType type)
	{
		switch (type)
		{
		case ExportFileType::Binary:			return "Binary";
		case ExportFileType::Asset:				return "Asset";
		case ExportFileType::EngineResource:	return "Engine";
		case ExportFileType::Script:			return "Script";
		case ExportFileType::Mono:				return "Mono";
		}
		return "";
	}

	static std::string SizeToString(uint64_t size)
	{
		if (size < 1024 * 1024)
			return fmt::format("{:.1f} KB", size / 1024.0);
		return fmt::format("{:.1f} MB", size / (1024.0 * 1024.0));
	}

	static bool IsBuilt(ExportBuildConfig config)
	{
		std::error_code error;
		return std::filesystem::exists(EnginePaths::Get().GetRuntimeDir(ProjectExporter::BuildConfigToString(config)) / "Runtime.exe", error);
	}

	// Empty if the text is not valid, ex: a changed editor.ini
	static std::filesystem::path ToPath(const std::string& text)
	{
		try
		{
			return std::filesystem::u8path(text);
		}
		catch (const std::exception&)
		{
			return {};
		}
	}

	// Returns true if the text was changed
	static bool InputText(const char* label, std::string& text)
	{
		char buffer[1024];
		strncpy(buffer, text.c_str(), sizeof(buffer) - 1);
		buffer[sizeof(buffer) - 1] = 0;

		bool isChanged = ImGui::InputText(label, buffer, sizeof(buffer));
		EditorUtils::SetActiveItemCaptureKeyboard(false);	// No undo of the scene while typing
		if (isChanged)
			text = buffer;
		return isChanged;
	}

	void ExportWindow::ShowWindow(bool show)
	{
		s_Show = show;
	}

	bool ExportWindow::IsVisible()
	{
		return s_Show;
	}

	void ExportWindow::OnImGuiRender()
	{
		if (!s_Show)
		{
			// The files can be different when it is opened again
			m_NeedsUpdate = true;
			m_Result.clear();
			return;
		}

		if (m_Project != ProjectManager::GetActiveProject())
			LoadOptions();

		ImGui::SetNextWindowSize({ 760.0f, 640.0f }, ImGuiCond_FirstUseEver);
		if (ImGui::Begin("Export##Project", &s_Show))
		{
			// Not while a text is edited, it takes a moment
			if (m_NeedsUpdate && !ImGui::IsAnyItemActive())
				Update();

			// The scene and the project can be changed or saved in other windows
			bool isFocused = ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows);
			if (isFocused && !m_IsFocused)
				UpdateUnsavedChanges();
			m_IsFocused = isFocused;

			GameSettings();
			AlwaysIncludedAssets();
			OutputSettings();
			Messages();
			FileList();
			Buttons();
			UnsavedScenePopup();
			ChangedFilesPopup();
		}
		ImGui::End();
	}

	void ExportWindow::LoadOptions()
	{
		m_Project = ProjectManager::GetActiveProject();
		m_NeedsUpdate = true;
		m_Result.clear();

		// The default is the folder that Runtime is started with in Visual Studio
		auto defaultDir = (m_Project->GetProjectDir() / "Build" / "Game").u8string();
		m_Options = {};
		m_Options.m_OutputDir = ToPath(EditorSettings::GetProjectValue(*m_Project, "ExportDir", defaultDir));

		WindowConfiguration window;
		const ConfigFile& gameConfig = m_Project->GetExportConfig().m_GameConfig;
		m_WindowSize[0] = gameConfig.GetInt("Window", "Width", window.m_WindowWidth);
		m_WindowSize[1] = gameConfig.GetInt("Window", "Height", window.m_WindowHeight);
		m_Fullscreen = gameConfig.GetBool("Window", "Fullscreen", window.m_Fullscreen);
		m_VSync = gameConfig.GetBool("Window", "VSync", window.m_VSync);

		// The last used one, or the first one that is built
		std::string lastConfig = EditorSettings::GetProjectValue(*m_Project, "ExportBuildConfig", "");
		auto isUsable = [&](ExportBuildConfig config) { return lastConfig.empty() ? IsBuilt(config) : ProjectExporter::BuildConfigToString(config) == lastConfig; };
		auto it = std::find_if(std::begin(s_BuildConfigs), std::end(s_BuildConfigs), isUsable);
		if (it != std::end(s_BuildConfigs))
			m_Options.m_BuildConfig = *it;
	}

	void ExportWindow::Update()
	{
		m_NeedsUpdate = false;
		m_Manifest = ProjectExporter(m_Project, m_Options).BuildManifest();

		m_FileSizes.clear();
		m_TotalSize = 0;
		for (auto& file : m_Manifest.m_Files)
		{
			std::error_code error;
			auto size = std::filesystem::file_size(file.m_Source, error);
			m_FileSizes.push_back(error ? 0 : size);
			m_TotalSize += m_FileSizes.back();
		}

		UpdateUnsavedChanges();
	}

	void ExportWindow::UpdateUnsavedChanges()
	{
		// The scene is exported from its file
		auto sceneManager = SceneManager::Instance();
		auto scenePath = sceneManager->GetActiveScenePath().GetPath();
		m_HasUnsavedScene = !scenePath.empty() && sceneManager->GetActiveScene()->GetRuntimeState() == RuntimeState::STOPPED &&
			std::any_of(m_Manifest.m_Files.begin(), m_Manifest.m_Files.end(), [&](const ExportFile& file)
				{
					std::error_code error;
					return file.m_Source.extension() == scenePath.extension() && std::filesystem::equivalent(file.m_Source, scenePath, error);
				}) &&
			sceneManager->HasUnsavedChanges();
		m_HasUnsavedSettings = m_Project->HasUnsavedSettings();
	}

	void ExportWindow::OnChange()
	{
		m_NeedsUpdate = true;
		m_Result.clear();
	}

	bool ExportWindow::SaveScene()
	{
		OnChange();
		auto sceneManager = SceneManager::Instance();
		bool isSaved = sceneManager->SaveScene(sceneManager->GetActiveScenePath().string());
		if (!isSaved)
		{
			m_IsExported = false;
			m_Result = "Failed to save the scene, see the log.";
		}
		return isSaved;
	}

	void ExportWindow::StartExport(bool checkScene)
	{
		// The files can have changed since the list was shown
		Update();
		m_Result.clear();
		if (!m_Manifest.m_Errors.empty())
			return;

		if (checkScene && m_HasUnsavedScene)
		{
			ImGui::OpenPopup(s_UnsavedScenePopup);
			return;
		}

		if (m_Manifest.m_ChangedFiles.empty())
		{
			Export();
			return;
		}

		for (auto& file : m_Manifest.m_ChangedFiles)
			file.m_Action = file.m_Path == "config.ini" ? ChangedFileAction::Keep : ChangedFileAction::Replace;
		ImGui::OpenPopup(s_ChangedFilesPopup);
	}

	void ExportWindow::Export()
	{
		ProjectExporter exporter(m_Project, m_Options);
		m_IsExported = exporter.Export(m_Manifest);
		m_Result = m_IsExported ? fmt::format("Exported to {}", m_Options.m_OutputDir.u8string()) : fmt::format("The export failed: {}", exporter.GetError());
	}

	void ExportWindow::GameSettings()
	{
		ImGui::SeparatorText("Game");

		ExportConfig& config = m_Project->GetExportConfig();
		ImGui::PushItemWidth(300.0f);
		InputText("Name of the game##Export", config.m_GameName);
		if (ImGui::IsItemDeactivatedAfterEdit())
			OnChange();
		ImGui::PopItemWidth();

		ImGui::SetNextItemWidth(300.0f);
		if (ImGui::InputInt2("Window size##Export", m_WindowSize))
		{
			for (int& size : m_WindowSize)
				size = std::max(size, 1);
			config.m_GameConfig.Set("Window", "Width", std::to_string(m_WindowSize[0]));
			config.m_GameConfig.Set("Window", "Height", std::to_string(m_WindowSize[1]));
		}
		EditorUtils::SetActiveItemCaptureKeyboard(false);
		if (ImGui::IsItemDeactivatedAfterEdit())
			OnChange();

		auto checkbox = [&](const char* label, const char* key, bool& value)
		{
			if (ImGui::Checkbox(label, &value))
			{
				config.m_GameConfig.Set("Window", key, value ? "true" : "false");
				OnChange();
			}
		};
		checkbox("Fullscreen##Export", "Fullscreen", m_Fullscreen);
		ImGui::SameLine();
		checkbox("VSync##Export", "VSync", m_VSync);
	}

	void ExportWindow::AlwaysIncludedAssets()
	{
		auto& assets = m_Project->GetExportConfig().m_AlwaysInclude;
		if (!ImGui::TreeNode("AlwaysInclude##Export", "Always included assets (%d)", (int)assets.size()))
			return;

		ImGui::TextDisabled("Only for assets that are not found, ex: if a script puts their name together");
		int removed = -1;
		for (int i = 0; i < (int)assets.size(); i++)
		{
			ImGui::PushID(i);
			if (ImGui::SmallButton("Remove"))
				removed = i;
			ImGui::PopID();
			ImGui::SameLine();
			ImGui::TextUnformatted(assets[i].GetPath().generic_u8string().c_str());
		}
		if (removed >= 0)
		{
			assets.erase(assets.begin() + removed);
			OnChange();
		}

		if (ImGui::Button("Add...##ExportAsset"))
		{
			SearchPopup::OpenPopup(s_AssetPopup);
			m_ShowAssetPopup = true;

			// The registry can have missing files, and a path more than once
			std::set<std::string> paths;
			for (auto& [handle, metadata] : m_Project->GetEditorAssetManager()->GetAssetRegistry())
			{
				std::error_code error;
				if (std::filesystem::is_regular_file(m_Project->GetAssetsDir() / metadata.m_FilePath.GetPath(), error))
					paths.insert(metadata.m_FilePath.GetPath().generic_u8string());
			}
			m_AssetPaths.assign(paths.begin(), paths.end());
		}
		// Not shown any more after the selection, which closes it
		if (m_ShowAssetPopup)
		{
			if (SearchPopup::OnImGuiRender(s_AssetPopup, m_AssetPaths, { 420.0f, 300.0f }))
			{
				FilePath selected(std::filesystem::u8path(SearchPopup::GetSelection()));
				if (std::none_of(assets.begin(), assets.end(), [&](const FilePath& asset) { return asset.GetPath() == selected.GetPath(); }))
					assets.push_back(selected);
				OnChange();
				m_ShowAssetPopup = false;
			}
		}
		ImGui::TreePop();
	}

	void ExportWindow::OutputSettings()
	{
		ImGui::SeparatorText("Output");

		auto saveDir = [&]()
		{
			// Not relative to the working directory of the Editor
			if (!m_Options.m_OutputDir.empty())
				m_Options.m_OutputDir = (m_Project->GetProjectDir() / m_Options.m_OutputDir).lexically_normal();
			EditorSettings::SetProjectValue(*m_Project, "ExportDir", m_Options.m_OutputDir.u8string());
			OnChange();
		};

		std::string dir = m_Options.m_OutputDir.u8string();
		ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x - 150.0f);
		if (InputText("##ExportDir", dir))
			m_Options.m_OutputDir = ToPath(dir);
		if (ImGui::IsItemDeactivatedAfterEdit())
			saveDir();
		ImGui::SameLine();
		if (ImGui::Button("...##ExportDir"))
		{
			std::string selected = FileDialogs::OpenFolder("Select a new or empty folder, or one with an earlier export");
			if (!selected.empty())
			{
				m_Options.m_OutputDir = ToPath(selected);
				saveDir();
			}
		}
		ImGui::SameLine();
		ImGui::TextUnformatted("Folder");

		auto getLabel = [](ExportBuildConfig config) { return ProjectExporter::BuildConfigToString(config) + (IsBuilt(config) ? "" : " (not built)"); };
		ImGui::SetNextItemWidth(200.0f);
		if (ImGui::BeginCombo("Configuration##Export", getLabel(m_Options.m_BuildConfig).c_str()))
		{
			for (auto config : s_BuildConfigs)
			{
				if (ImGui::Selectable(getLabel(config).c_str(), config == m_Options.m_BuildConfig))
				{
					m_Options.m_BuildConfig = config;
					EditorSettings::SetProjectValue(*m_Project, "ExportBuildConfig", ProjectExporter::BuildConfigToString(config));
					OnChange();
				}
			}
			ImGui::EndCombo();
		}
	}

	void ExportWindow::Messages()
	{
		ImGui::SeparatorText("Content");

		auto text = [](const ImVec4& color, const std::string& message)
		{
			ImGui::PushStyleColor(ImGuiCol_Text, color);
			ImGui::TextWrapped("%s", message.c_str());
			ImGui::PopStyleColor();
		};

		for (auto& message : m_Manifest.m_Errors)
			text(s_ErrorColor, message);

		if (m_HasUnsavedScene)
		{
			text(s_WarningColor, "The open scene is different from its file, which is the one that is exported.");
			// While it is played it isn't the scene that was edited
			ImGui::BeginDisabled(SceneManager::Instance()->GetActiveScene()->GetRuntimeState() != RuntimeState::STOPPED);
			if (ImGui::Button("Save scene##Export"))
				SaveScene();
			ImGui::EndDisabled();
		}
		for (auto& message : m_Manifest.m_Warnings)
			text(s_WarningColor, message);
		for (auto& file : m_Manifest.m_ChangedFiles)
			text(s_WarningColor, fmt::format("{} was changed after the last export", file.m_Path.generic_u8string()));
	}

	void ExportWindow::FileList()
	{
		ImGui::Text("%d files, %s", (int)m_Manifest.m_Files.size(), SizeToString(m_TotalSize).c_str());

		ImGuiTableFlags flags = ImGuiTableFlags_ScrollY | ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersOuter | ImGuiTableFlags_BordersInnerV | ImGuiTableFlags_Resizable;
		float height = ImGui::GetContentRegionAvail().y - 3.0f * ImGui::GetFrameHeightWithSpacing();
		if (!ImGui::BeginTable("##ExportFiles", 4, flags, { 0.0f, std::max(height, 120.0f) }))
			return;

		ImGui::TableSetupScrollFreeze(0, 1);
		ImGui::TableSetupColumn("File", ImGuiTableColumnFlags_WidthStretch, 3.0f);
		ImGui::TableSetupColumn("Type", ImGuiTableColumnFlags_WidthFixed, 55.0f);
		ImGui::TableSetupColumn("Size", ImGuiTableColumnFlags_WidthFixed, 70.0f);
		ImGui::TableSetupColumn("Used by", ImGuiTableColumnFlags_WidthStretch, 2.0f);
		ImGui::TableHeadersRow();

		ImGuiListClipper clipper;
		clipper.Begin((int)m_Manifest.m_Files.size());
		while (clipper.Step())
		{
			for (int i = clipper.DisplayStart; i < clipper.DisplayEnd; i++)
			{
				auto& file = m_Manifest.m_Files[i];
				ImGui::TableNextRow();
				ImGui::TableNextColumn();
				ImGui::TextUnformatted(file.m_Destination.generic_u8string().c_str());
				ImGui::TableNextColumn();
				ImGui::TextUnformatted(FileTypeToString(file.m_Type));
				ImGui::TableNextColumn();
				ImGui::TextUnformatted(SizeToString(m_FileSizes[i]).c_str());
				ImGui::TableNextColumn();
				ImGui::TextUnformatted(file.m_ReferencedBy.c_str());
			}
		}
		ImGui::EndTable();
	}

	void ExportWindow::Buttons()
	{
		bool isStopped = SceneManager::Instance()->GetActiveScene()->GetRuntimeState() == RuntimeState::STOPPED;
		ImGui::BeginDisabled(!isStopped || !m_Manifest.m_Errors.empty());
		if (ImGui::Button("Export##ExportButton", { 120.0f, 0.0f }))
			StartExport(true);
		ImGui::EndDisabled();

		ImGui::SameLine();
		if (ImGui::Button("Refresh##Export"))
			m_NeedsUpdate = true;

		ImGui::SameLine();
		ImGui::BeginDisabled(!m_HasUnsavedSettings);
		if (ImGui::Button("Save project##Export"))
		{
			OnChange();
			if (!m_Project->Save())
			{
				m_IsExported = false;
				m_Result = "Failed to save the project, see the log.";
			}
		}
		ImGui::EndDisabled();

		const char* hint = !isStopped ? "Stop the scene to export" : m_HasUnsavedSettings ? "The project has unsaved settings, they are exported too" : nullptr;
		if (hint)
		{
			ImGui::SameLine();
			ImGui::TextDisabled("%s", hint);
		}

		if (!m_Result.empty())
		{
			if (m_IsExported)
			{
				// Opens the folder in the Explorer
				if (ImGui::Button("Open folder##Export") && SDL_OpenURL(m_Options.m_OutputDir.u8string().c_str()) != 0)
					ST_ERROR("Failed to open the folder: {}", SDL_GetError());
				ImGui::SameLine();
			}
			ImGui::PushStyleColor(ImGuiCol_Text, m_IsExported ? s_SuccessColor : s_ErrorColor);
			ImGui::TextWrapped("%s", m_Result.c_str());
			ImGui::PopStyleColor();
		}
	}

	void ExportWindow::UnsavedScenePopup()
	{
		if (!ImGui::BeginPopupModal(s_UnsavedScenePopup, nullptr, ImGuiWindowFlags_AlwaysAutoResize))
			return;

		bool isConfirmed = false;
		ImGui::TextUnformatted("The open scene has unsaved changes, which are not exported.");
		ImGui::Spacing();
		if (ImGui::Button("Save and export##UnsavedScene"))
		{
			isConfirmed = SaveScene();
			ImGui::CloseCurrentPopup();
		}
		ImGui::SameLine();
		if (ImGui::Button("Export without them##UnsavedScene"))
		{
			isConfirmed = true;
			ImGui::CloseCurrentPopup();
		}
		ImGui::SameLine();
		if (ImGui::Button("Cancel##UnsavedScene"))
			ImGui::CloseCurrentPopup();
		ImGui::EndPopup();

		// Can open the next popup, so it has to be outside of this one
		if (isConfirmed)
			StartExport(false);
	}

	void ExportWindow::ChangedFilesPopup()
	{
		if (!ImGui::BeginPopupModal(s_ChangedFilesPopup, nullptr, ImGuiWindowFlags_AlwaysAutoResize))
			return;

		ImGui::TextUnformatted("These files were changed after the last export.");
		ImGui::Spacing();
		if (ImGui::BeginTable("##ExportChangedFiles", 2, ImGuiTableFlags_SizingFixedFit))
		{
			for (int i = 0; i < (int)m_Manifest.m_ChangedFiles.size(); i++)
			{
				auto& file = m_Manifest.m_ChangedFiles[i];
				ImGui::PushID(i);
				ImGui::TableNextRow();
				ImGui::TableNextColumn();
				ImGui::AlignTextToFramePadding();
				ImGui::TextUnformatted(file.m_Path.generic_u8string().c_str());
				ImGui::TableNextColumn();
				if (ImGui::RadioButton("Keep", file.m_Action == ChangedFileAction::Keep))
					file.m_Action = ChangedFileAction::Keep;
				ImGui::SameLine();
				if (ImGui::RadioButton("Replace", file.m_Action == ChangedFileAction::Replace))
					file.m_Action = ChangedFileAction::Replace;
				ImGui::PopID();
			}
			ImGui::EndTable();
		}
		ImGui::TextDisabled("Settings of this window don't reach a config.ini that is kept.");
		ImGui::Spacing();

		if (ImGui::Button("Export##ChangedFiles", { 120.0f, 0.0f }))
		{
			Export();
			m_NeedsUpdate = true;
			ImGui::CloseCurrentPopup();
		}
		ImGui::SameLine();
		if (ImGui::Button("Cancel##ChangedFiles", { 120.0f, 0.0f }))
			ImGui::CloseCurrentPopup();
		ImGui::EndPopup();
	}
}
