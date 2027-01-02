#pragma once

#include "Stimpi/Asset/AssetManagerBase.h"
#include "Stimpi/Core/ProjectManager.h"

namespace Stimpi
{
	class AssetManager
	{
	public:
		template<typename T>
		static std::shared_ptr<T> GetAsset(AssetHandle handle)
		{
			std::shared_ptr<Asset> asset = ProjectManager::GetActiveProject()->GetAssetManager()->GetAsset(handle);
			return std::static_pointer_cast<T>(asset);
		}

		static AssetHandle GetAssetHandle(const AssetMetadata& metadata);

		// The one of the active project
		static std::shared_ptr<AssetManagerEditor> GetEditorAssetManager()
		{
			return ProjectManager::GetActiveProject()->GetEditorAssetManager();
		}
	};
}