#include "stpch.h"
#include "Stimpi/Asset/TextureImporter.h"

#include "Stimpi/Log.h"
#include "Stimpi/Asset/AssetManagerEditor.h"
#include "Stimpi/Utils/SystemUtils.h"
#include "Stimpi/Utils/ThreadPool.h"
#include "Stimpi/Core/ProjectManager.h"

#define STB_IMAGE_IMPLEMENTATION
#include <stb_image.h>

namespace Stimpi
{
	std::shared_ptr<Asset> TextureImporter::ImportTexture(AssetHandle handle, const AssetMetadata& metadata)
	{
		FilePath assetPath = ProjectManager::GetActiveProject()->GetAssetsDir() / metadata.m_FilePath.string();
		return std::static_pointer_cast<Asset>(LoadTexture(assetPath));
	}

	std::shared_ptr<Stimpi::Texture> TextureImporter::LoadTexture(const FilePath& filePath)
	{
		// 1. Read image data -> TextureSpecification
		TextureSpecification spec;

		unsigned char* data = nullptr;
		stbi_set_flip_vertically_on_load(true); // TODO: Move somewhere on init

		data = stbi_load(filePath.string().c_str(), (int*)&spec.m_Width, (int*)&spec.m_Height, (int*)&spec.m_NumChannels, 0);
		if (!data)
		{
			ST_CORE_ERROR("Failed to load texture: {0}", filePath.string());
			return nullptr;
		}

		// 2. Generate Texture
		std::shared_ptr<Texture> texture = Texture::CreateTexture(spec);
		texture->SetData(data);

		// 3. Clear temp data
		stbi_image_free(data);

		return texture;
	}

	AssetHandle TextureImporter::ImportTextureFile(AssetManagerEditor& assetManager, const std::filesystem::path& filePath)
	{
		if (assetManager.IsInAssetsDir(filePath))
			return assetManager.RegisterAsset({ AssetType::TEXTURE, filePath });

		// TODO: let the user choose how a file is imported, with an Editor setting for the default behaviour
		try
		{
			auto texturesDir = assetManager.GetAssetsDir() / "textures";
			std::filesystem::create_directories(texturesDir);

			// Never replace another texture with the same name
			auto target = texturesDir / filePath.filename();
			for (int i = 1; std::filesystem::exists(target) && !FileSystem::HasSameContent(filePath, target); i++)
				target = texturesDir / (filePath.stem().string() + "_" + std::to_string(i) + filePath.extension().string());

			if (std::filesystem::exists(target))
			{
				ST_CORE_INFO("Texture {} is already in the project: {}", filePath.string(), target.string());
			}
			else
			{
				std::filesystem::copy_file(filePath, target);
				ST_CORE_INFO("Texture {} is not in the assets folder, copied it to {}", filePath.string(), target.string());
			}

			return assetManager.RegisterAsset({ AssetType::TEXTURE, target });
		}
		catch (const std::exception& e)
		{
			ST_CORE_ERROR("Failed to copy a texture to the assets folder: {}", e.what());
			return INVALID_ASSET_HANDLE;
		}
	}

}