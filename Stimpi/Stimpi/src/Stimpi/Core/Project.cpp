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
		std::shared_ptr<Project> project(new Project());
		project->m_FilePath = std::filesystem::absolute(projectFilePath).lexically_normal();

		if (!ProjectSerializer::Deserialize(projectFilePath, project->m_Config))
			return nullptr;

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

	bool Project::Save()
	{
		if (!ProjectSerializer::Serialize(m_FilePath, m_Config))
			return false;

		// Saving AssetRegistry only makes sense in Editor mode
		if (Runtime::GetRuntimeMode() == RuntimeMode::EDITOR)
			return GetEditorAssetManager()->SerializeAssetRegistry(GetAssetRegistryPath());

		return true;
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
