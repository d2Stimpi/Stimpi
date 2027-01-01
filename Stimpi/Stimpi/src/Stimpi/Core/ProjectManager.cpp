#include "stpch.h"
#include "Stimpi/Core/ProjectManager.h"

#include "Stimpi/Log.h"
#include "Stimpi/Graphics/ShaderRegistry.h"
#include "Stimpi/VisualScripting/ExecTreeRegistry.h"

namespace Stimpi
{
	static std::shared_ptr<Project> s_ActiveProject;
	static std::vector<OnProjectChangedListener> s_OnProjectChangedListeners;

	bool ProjectManager::OpenProject(const std::filesystem::path& projectFilePath)
	{
		if (s_ActiveProject)
		{
			ST_CORE_ERROR("Can't open {}, another project is already open", projectFilePath.u8string());
			return false;
		}

		auto project = Project::Load(projectFilePath);
		if (!project)
		{
			ST_CORE_ERROR("Failed to open project {}", projectFilePath.u8string());
			return false;
		}

		ActivateProject(project);
		return true;
	}

	bool ProjectManager::OpenGame(const std::filesystem::path& gameDir)
	{
		if (s_ActiveProject)
		{
			ST_CORE_ERROR("Can't open the game in {}, a project is already open", gameDir.u8string());
			return false;
		}

		auto project = Project::LoadGame(gameDir);
		if (!project)
		{
			ST_CORE_ERROR("Failed to open the game in {}", gameDir.u8string());
			return false;
		}

		EnginePaths::Set(EnginePaths::ForGame(gameDir));
		ActivateProject(project);
		return true;
	}

	const std::shared_ptr<Project>& ProjectManager::GetActiveProject()
	{
		return s_ActiveProject;
	}

	void ProjectManager::RegisterOnProjectChangedListener(OnProjectChangedListener listener)
	{
		s_OnProjectChangedListeners.emplace_back(listener);
	}

	void ProjectManager::ActivateProject(std::shared_ptr<Project> project)
	{
		// First, the registries below use the active project
		s_ActiveProject = project;

		// TODO: only valid while Project always uses AssetManagerEditor, see EDITOR_OVERRIDE_FALLBACK
		for (auto& [handle, metadata] : project->GetEditorAssetManager()->GetAssetRegistry())
		{
			if (metadata.m_Type == AssetType::SHADER)
				ShaderRegistry::RegisterShader(handle);
		}

		// Load Project specific ExecTrees
		ExecTreeRegistry::LoadProjectExecTrees(project->GetPaths().m_GraphsDir);

		for (auto& listener : s_OnProjectChangedListeners)
			listener();
	}

}
