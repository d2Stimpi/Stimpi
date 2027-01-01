#include "stpch.h"
#include "Stimpi/Asset/AssetManagerEditor.h"

#include "Stimpi/Core/Core.h"
#include "Stimpi/Asset/AssetImporter.h"
#include "Stimpi/Asset/AssetBuilder.h"
#include "Stimpi/Core/ProjectManager.h"
#include "Stimpi/Graphics/ShaderRegistry.h"
//temp
#include "Stimpi/Scene/Entity.h"
#include "Stimpi/Asset/Prefab.h"
#include "Stimpi/Utils/SystemUtils.h"

#include <yaml-cpp/yaml.h>

namespace Stimpi
{
	static bool HasSameContent(const std::filesystem::path& first, const std::filesystem::path& second)
	{
		if (std::filesystem::file_size(first) != std::filesystem::file_size(second))
			return false;

		std::ifstream firstFile(first, std::ios::binary);
		std::ifstream secondFile(second, std::ios::binary);
		return firstFile && secondFile &&
			std::equal(std::istreambuf_iterator<char>(firstFile), std::istreambuf_iterator<char>(), std::istreambuf_iterator<char>(secondFile));
	}

	std::shared_ptr<Asset> AssetManagerEditor::GetAsset(AssetHandle handle)
	{
		std::shared_ptr<Asset> asset;

		if (!IsAssetHandleValid(handle))
		{
			ST_CORE_WARN("Invalid asset handle used: {}", handle);
			return nullptr;
		}
		
		if (IsAssetLoaded(handle))
		{
			asset = m_LoadedAssets.at(handle);
		}
		else
		{
			// Load asset or check if loading is finished (for async version)
			auto& metadata = GetAssetMetadata(handle);
			asset = AssetImporter::ImportAsset(handle, metadata);
			if (!asset)
			{
				ST_CORE_ERROR("Failed to import asset: {}", metadata.m_FilePath.string());
			}
			else
			{
				metadata.m_LastWriteTime = FileSystem::LastWriteTime(ProjectManager::GetActiveProject()->GetAssetsDir() / metadata.m_FilePath);
				m_LoadedAssets[handle] = asset;

				asset->m_Handle = handle;
			}
		}

		return asset;
	}

	bool AssetManagerEditor::IsAssetHandleValid(AssetHandle handle)
	{
		return handle != INVALID_ASSET_HANDLE && (m_AssetRegistry.find(handle) != m_AssetRegistry.end());
	}

	bool AssetManagerEditor::IsAssetLoaded(AssetHandle handle)
	{
		return m_LoadedAssets.find(handle) != m_LoadedAssets.end();
	}

	Stimpi::AssetMetadata& AssetManagerEditor::GetAssetMetadata(AssetHandle handle)
	{
		static AssetMetadata s_NullMetadata;
		auto it = m_AssetRegistry.find(handle);
		if (it == m_AssetRegistry.end())
			return s_NullMetadata;

		return it->second;
	}

	Stimpi::AssetHandle AssetManagerEditor::GetAssetHandle(const FilePath& filePath)
	{
		auto registryPath = ToRegistryPath(filePath);
		auto it = m_AssetLookup.find(registryPath.empty() ? filePath.string() : registryPath.string());
		if (it == m_AssetLookup.end())
			return INVALID_ASSET_HANDLE;

		return it->second;
	}

	Stimpi::AssetHandle AssetManagerEditor::GetAssetHandle(const AssetMetadata& metadata)
	{
		return GetAssetHandle(metadata.m_FilePath);
	}

	bool AssetManagerEditor::WasAssetUpdated(AssetHandle handle)
	{
		static FileTimeType s_ZeroTime;
		AssetMetadata& metadata = GetAssetMetadata(handle);
		// Check if valid asset type - note: LastWriteTime is taken only when the asset is loaded for the first time and on each asset reload
		if (metadata.m_Type != AssetType::NONE && IsAssetLoaded(handle))
		{
			return metadata.m_LastWriteTime != FileSystem::LastWriteTime(ProjectManager::GetActiveProject()->GetAssetsDir() / metadata.m_FilePath);
		}

		return false;
	}

	bool AssetManagerEditor::ReloadAsset(AssetHandle handle)
	{
		if (!IsAssetHandleValid(handle))
			return false;

		if (IsAssetLoaded(handle))
		{
			auto& metadata = GetAssetMetadata(handle);
			auto newAsset = AssetImporter::ImportAsset(handle, metadata);
			if (!newAsset)
			{
				ST_CORE_ERROR("Failed to import asset (Reload): {}", metadata.m_FilePath.string());
			}
			else
			{
				metadata.m_LastWriteTime = FileSystem::LastWriteTime(ProjectManager::GetActiveProject()->GetAssetsDir() / metadata.m_FilePath);
				m_LoadedAssets[handle] = newAsset;
				newAsset->m_Handle = handle;

				for (auto& handler : m_AssetReloadHandlers)
				{
					handler->OnAssetReload(newAsset->m_Handle);
				}
			}
		}

		return false;
	}

	AssetHandle AssetManagerEditor::RegisterAsset(const AssetMetadata& metadata)
	{
		auto registryPath = ToRegistryPath(metadata.m_FilePath);
		if (registryPath.empty())
		{
			ST_CORE_ERROR("Can't register {}, it is not in the assets folder", metadata.m_FilePath.string());
			return INVALID_ASSET_HANDLE;
		}

		if (AssetHandle registered = GetAssetHandle(FilePath(registryPath)))
			return registered;

		AssetHandle handle; // generate handle
		AssetMetadata registryMetadata = metadata;
		registryMetadata.m_FilePath = registryPath;
		m_AssetRegistry[handle] = registryMetadata;
		m_AssetLookup[registryPath.string()] = handle;

		OnAssetRegistered(handle, registryMetadata);

		return handle;
	}

	AssetHandle AssetManagerEditor::ImportTexture(const std::filesystem::path& filePath)
	{
		if (!ToRegistryPath(filePath).empty())
			return RegisterAsset({ AssetType::TEXTURE, filePath });

		// TODO: let the user choose how a file is imported, with an Editor setting for the default behaviour
		try
		{
			auto texturesDir = m_AssetsDir / "textures";
			std::filesystem::create_directories(texturesDir);

			// Never replace another texture with the same name
			auto target = texturesDir / filePath.filename();
			for (int i = 1; std::filesystem::exists(target) && !HasSameContent(filePath, target); i++)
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

			return RegisterAsset({ AssetType::TEXTURE, target });
		}
		catch (const std::exception& e)
		{
			ST_CORE_ERROR("Failed to copy a texture to the assets folder: {}", e.what());
			return INVALID_ASSET_HANDLE;
		}
	}

	std::filesystem::path AssetManagerEditor::ToRegistryPath(const std::filesystem::path& filePath) const
	{
		if (filePath.is_relative())
			return std::filesystem::path(filePath).make_preferred();

		std::error_code error;
		auto relativePath = std::filesystem::relative(filePath, m_AssetsDir, error);
		if (error || relativePath.empty() || relativePath.is_absolute() || *relativePath.begin() == "..")
			return {};

		return relativePath;
	}

	bool AssetManagerEditor::IsAssetRegistered(const FilePath& filePath)
	{
		return GetAssetHandle(filePath) != INVALID_ASSET_HANDLE;
	}

	bool AssetManagerEditor::SerializeAssetRegistry(const AssetRegistry& registry, const FilePath& filePath)
	{
		YAML::Emitter out;

		out << YAML::Block;
		out << YAML::BeginMap;
		{
			out << YAML::Key << "AssetRegistry" << YAML::Value;
			out << YAML::BeginMap;
			{
				for (auto& item : registry)
				{
					out << YAML::Key << "Asset" << YAML::Value;
					out << YAML::BeginMap;
					{
						out << YAML::Key << "Handle" << YAML::Value << item.first;
						AssetMetadata metadata = item.second;
						out << YAML::Key << "Metadata" << YAML::Value;
						out << YAML::BeginMap;
						{
							out << YAML::Key << "AssetType" << YAML::Value << AssetTypeToString(metadata.m_Type);
							out << YAML::Key << "FilePath" << YAML::Value << metadata.m_FilePath.string();
						}
						out << YAML::EndMap;
					}
					out << YAML::EndMap;
				}
			}
			out << YAML::EndMap;
		}
		out << YAML::EndMap;

		return FileSystem::WriteToFile(filePath, out.c_str());
	}

	bool AssetManagerEditor::DeserializeAssetRegistry(const FilePath& filePath)
	{
		if (!std::filesystem::exists(filePath.GetPath()))
		{
			ST_CORE_INFO("First time load project, no valid Asset Registry found");
			return true;
		}

		try
		{
			YAML::Node loadData = YAML::LoadFile(filePath.string());
			YAML::Node registry = loadData["AssetRegistry"];
			if (!registry)
			{
				ST_CORE_ERROR("{} is not an AssetRegistry file", filePath.string());
				return false;
			}

			for (YAML::const_iterator it = registry.begin(); it != registry.end(); it++)
			{
				YAML::Node assetNode = it->second;
				if (assetNode["Handle"] && assetNode["Metadata"])
				{
					AssetHandle handle = assetNode["Handle"].as<UUIDType>();
					YAML::Node metadataNode = assetNode["Metadata"];
					if (metadataNode["AssetType"] && metadataNode["FilePath"])
					{
						AssetMetadata metadata;
						metadata.m_Type = StringToAssetType(assetNode["Metadata"]["AssetType"].as<std::string>());
						// Older files can have absolute paths. One outside of the assets folder is kept as it is
						FilePath savedPath = assetNode["Metadata"]["FilePath"].as<std::string>();
						auto registryPath = ToRegistryPath(savedPath);
						metadata.m_FilePath = registryPath.empty() ? savedPath : FilePath(registryPath);
						m_AssetRegistry[handle] = metadata;
						m_AssetLookup[metadata.m_FilePath.string()] = handle;
					}
					else
					{
						if (!metadataNode["AssetType"]) ST_CORE_ERROR("DeserializeAssetRegistry: Metadata malformed - missing AssetType!");
						if (!metadataNode["FilePath"]) ST_CORE_ERROR("DeserializeAssetRegistry: Metadata malformed - missing FilePath!");
					}
				}
				else
				{
					if (!assetNode["Handle"]) ST_CORE_ERROR("DeserializeAssetRegistry: invalid asset Handle!");
					if (!assetNode["Metadata"]) ST_CORE_ERROR("DeserializeAssetRegistry: invalid asset Metadata!");
				}
			}
		}
		catch (const YAML::Exception& e)
		{
			ST_CORE_ERROR("Failed to read AssetRegistry {}: {}", filePath.string(), e.what());
			return false;
		}

		return true;
	}

	size_t AssetManagerEditor::GetLoadedAssetsCount()
	{
		return m_LoadedAssets.size();
	}

	AssetHandle AssetManagerEditor::CreateAsset(AssetMetadata& metadata)
	{
		auto asset = AssetBuilder::CreateAsset(metadata);
		if (asset)
		{
			AssetHandle assetHandle = RegisterAsset(metadata);
			if (assetHandle == INVALID_ASSET_HANDLE)
				return INVALID_ASSET_HANDLE;

			asset->m_Handle = assetHandle;
			m_LoadedAssets[assetHandle] = asset;
			return assetHandle;
		}

		return INVALID_ASSET_HANDLE;
	}

	void AssetManagerEditor::RegisterAssetReloadHandler(AssetReloadHandler* handler)
	{
		if (handler)
		{
			auto found = std::find(m_AssetReloadHandlers.begin(), m_AssetReloadHandlers.end(), handler);
			if (found == m_AssetReloadHandlers.end())
			{
				m_AssetReloadHandlers.push_back(handler);
			}
		}
	}

	void AssetManagerEditor::UnregisterAssetReloadHandler(AssetReloadHandler* handler)
	{
		if (handler)
		{
			m_AssetReloadHandlers.erase(std::remove(m_AssetReloadHandlers.begin(), m_AssetReloadHandlers.end(), handler), m_AssetReloadHandlers.end());
		}
	}

	void AssetManagerEditor::OnAssetRegistered(AssetHandle handle, AssetMetadata metadata)
	{
		if (metadata.m_Type == AssetType::SHADER)
		{
			ShaderRegistry::RegisterShader(handle);
		}
	}

}