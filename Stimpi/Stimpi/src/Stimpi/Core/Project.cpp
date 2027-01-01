#include "stpch.h"
#include "Stimpi/Core/Project.h"

#include "Stimpi/Log.h"
#include "Stimpi/Core/ProjectSerializer.h"

#define EDITOR_OVERRIDE_FALLBACK

namespace Stimpi
{
	Project::Project()
	{
#ifndef EDITOR_OVERRIDE_FALLBACK
		if (Runtime::GetRuntimeMode() == RuntimeMode::EDITOR)
			m_AssetManager = std::make_shared<AssetManagerEditor>();
		else // RuntimeMode::APPLICATION
			m_AssetManager = std::make_shared<AssetManagerRuntime>();
#else
		// TODO: Temporary override to fallback to AssetManagerEditor until AssetManagerRuntime is implemented
		ST_CORE_WARN("Regardless of GetRuntimeMode() - always use AssetManagerEditor!");
		m_AssetManager = std::make_shared<AssetManagerEditor>();
#endif
	}

	std::shared_ptr<Project> Project::Load(const std::filesystem::path& projectFilePath)
	{
		try
		{
			std::shared_ptr<Project> project(new Project());
			project->m_FilePath = std::filesystem::absolute(projectFilePath).lexically_normal();

			if (!ProjectSerializer::Deserialize(projectFilePath, project->m_Config))
				return nullptr;

			project->GetEditorAssetManager()->SetAssetsDir(project->GetAssetsDir());
			if (!std::filesystem::exists(project->GetAssetsDir()))
			{
				ST_CORE_ERROR("Invalid project {}, assets folder not found: {}", projectFilePath.string(), project->GetAssetsDir().string());
				return nullptr;
			}

#ifndef EDITOR_OVERRIDE_FALLBACK
			// Loading AssetRegistry only makes sense in Editor mode
			if (Runtime::GetRuntimeMode() == RuntimeMode::EDITOR)
#endif
			{
				if (!project->GetEditorAssetManager()->DeserializeAssetRegistry(project->GetAssetRegistryPath()))
					return nullptr;
			}

			return project;
		}
		catch (const std::exception& e)
		{
			// Ex: no access to a folder, or a path that can't be converted to a string
			ST_CORE_ERROR("Failed to load project: {}", e.what());
			return nullptr;
		}
	}

	bool Project::Save()
	{
		bool saved = ProjectSerializer::Serialize(m_FilePath, m_Config);

		// Saving AssetRegistry only makes sense in Editor mode.
		// Also saved if the project file couldn't be, or the scenes would use handles that are lost
		if (Runtime::GetRuntimeMode() == RuntimeMode::EDITOR)
			saved = GetEditorAssetManager()->SerializeAssetRegistry(GetAssetRegistryPath()) && saved;

		return saved;
	}

	std::filesystem::path Project::GetResourcesSubdir(const Subdir& subdir) const
	{
		switch (subdir)
		{
		case Subdir::VisualScripting:	return GetResourcesDir() / "vs";
		case Subdir::Icons:				return GetResourcesDir() / "icons";
		case Subdir::Misc:				return GetResourcesDir() / "misc";
		case Subdir::Shaders:			return GetResourcesDir() / "shaders";
		}

		return GetResourcesDir();
	}

	void Project::UpdateDefaultSortingLayerIndex()
	{
		std::string defaultName = GetDefaultSortingLayerName();

		for (auto& layer : m_Config.m_SortingLayers)
		{
			if (layer->m_Name == defaultName)
			{
				m_Config.m_DefaultLayerIndex = layer->m_LayerIndex;
				break;
			}
		}
	}

	std::filesystem::path Project::GetAssetRegistryPath() const
	{
		return GetResourcesDir() / (m_Config.m_Name + "_Registry.d2ar");
	}

	std::string Project::GetGraphsRegistryPath() const
	{
		return (GetResourcesDir() / (m_Config.m_Name + "_GraphsRegistry.d2ar")).string();
	}

}
