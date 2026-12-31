#include "stpch.h"
#include "Stimpi/Asset/AssetManager.h"

#include "Stimpi/Core/ProjectManager.h"

namespace Stimpi
{

	Stimpi::AssetHandle AssetManager::GetAssetHandle(const AssetMetadata& metadata)
	{
		return ProjectManager::GetActiveProject()->GetAssetManager()->GetAssetHandle(metadata);
	}

}