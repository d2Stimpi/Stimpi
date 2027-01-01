#include "stpch.h"
#include "Stimpi/Export/AssetDependencyCollector.h"

#include "Stimpi/Export/ScriptStrings.h"

#include <yaml-cpp/yaml.h>

#include <charconv>

namespace Stimpi
{
	static constexpr int s_MaxYamlDepth = 64;

	static bool EndsWith(const std::string& text, const std::string& end)
	{
		return text.size() >= end.size() && text.compare(text.size() - end.size(), end.size(), end) == 0;
	}

	static bool IsOutside(const std::filesystem::path& path)
	{
		return path.empty() || path.has_root_path() || *path.begin() == "..";
	}

	// The engine looks for a path in the assets folder. In a game this folder is somewhere else, and always has the same name
	static bool IsFoundInGame(const std::filesystem::path& path)
	{
		auto assetsDir = ProjectPaths::ForGame({}).m_AssetsDir;
		return !IsOutside((assetsDir / path).lexically_normal().lexically_relative(assetsDir));
	}

	AssetDependencyCollector::AssetDependencyCollector(const Project& project)
		: m_Registry(project.GetEditorAssetManager()->GetAssetRegistry()),
		m_AssetsDir(project.GetAssetsDir().lexically_normal()),
		m_GraphsDir(project.GetPaths().m_GraphsDir)
	{
		for (auto& [handle, metadata] : m_Registry)
		{
			auto path = Normalize(metadata.m_FilePath.GetPath());
			m_HandlesByPath.emplace(ToKey(path), handle);
			if (metadata.m_Type == AssetType::SHADER)
				m_ShadersByName.emplace(ToKey(path.filename()), handle);
		}
	}

	bool AssetDependencyCollector::AddRoot(const std::filesystem::path& assetPath, const std::string& referencedBy)
	{
		return AddByPath(assetPath, referencedBy);
	}

	void AssetDependencyCollector::AddScript(const std::filesystem::path& assemblyPath)
	{
		m_Scripts.push_back(assemblyPath);
	}

	void AssetDependencyCollector::Collect(ExportManifest& manifest)
	{
		// The scenes first, they explain better why an asset is needed
		CollectPending(manifest);

		for (auto& script : m_Scripts)
			ScanScript(script, manifest);
		m_Scripts.clear();
		CollectPending(manifest);
	}

	void AssetDependencyCollector::Add(AssetHandle handle, const std::string& referencedBy)
	{
		if (m_Visited.insert(handle).second)
			m_Pending.push_back({ handle, referencedBy });
	}

	bool AssetDependencyCollector::AddByPath(const std::filesystem::path& path, const std::string& referencedBy)
	{
		auto [begin, end] = m_HandlesByPath.equal_range(ToKey(Normalize(path)));
		for (auto it = begin; it != end; it++)
			Add(it->second, referencedBy);
		return begin != end;
	}

	void AssetDependencyCollector::CollectPending(ExportManifest& manifest)
	{
		// Scanning an asset can add more
		for (size_t i = 0; i < m_Pending.size(); i++)
		{
			PendingAsset asset = m_Pending[i];
			CollectAsset(asset, manifest);
		}
		m_Pending.clear();
	}

	void AssetDependencyCollector::CollectAsset(const PendingAsset& asset, ExportManifest& manifest)
	{
		AssetMetadata metadata = m_Registry.at(asset.m_Handle);
		auto path = Normalize(metadata.m_FilePath.GetPath());
		std::string name = path.generic_u8string();

		if (IsOutside(path))
		{
			manifest.AddWarning(fmt::format("{} is used by {}, but it is not in the assets folder", name, asset.m_ReferencedBy));
			return;
		}

		auto source = m_AssetsDir / path;
		if (!std::filesystem::is_regular_file(source))
		{
			manifest.AddWarning(fmt::format("{} is used by {}, but the file doesn't exist", name, asset.m_ReferencedBy));
			return;
		}

		auto gamePaths = ProjectPaths::ForGame({});
		metadata.m_FilePath = path;
		manifest.m_Registry[asset.m_Handle] = metadata;
		manifest.AddFile({ ExportFileType::Asset, source, gamePaths.m_AssetsDir / path, asset.m_ReferencedBy });

		switch (metadata.m_Type)
		{
		case AssetType::SCENE:
		case AssetType::PREFAB:
		case AssetType::ANIMATION:
			ScanYamlFile(source, name, manifest);
			break;
		case AssetType::SHADER:
		{
			// Same name as in ShaderImporter::LoadShaderGraph
			std::string graphName = fmt::format("{}.egh", (UUIDType)asset.m_Handle);
			auto graph = m_GraphsDir / graphName;
			if (std::filesystem::is_regular_file(graph))
			{
				manifest.AddFile({ ExportFileType::Asset, graph, gamePaths.m_GraphsDir / graphName, name });
				ScanYamlFile(graph, graphName, manifest);
			}
			break;
		}
		default:
			break;
		}
	}

	void AssetDependencyCollector::ScanScript(const std::filesystem::path& assemblyPath, ExportManifest& manifest)
	{
		std::string name = assemblyPath.filename().u8string();
		auto strings = ReadScriptStrings(assemblyPath);
		if (!strings)
		{
			manifest.AddWarning(fmt::format("{} can't be searched for assets, it is not a script DLL", name));
			return;
		}

		for (auto& text : *strings)
		{
			try
			{
				std::filesystem::path path(text);
				// Scripts use shaders by file name, see AnimatedSpriteComponent::SetMaterial
				auto [begin, end] = m_ShadersByName.equal_range(ToKey(path));
				for (auto it = begin; it != end; it++)
					Add(it->second, name);

				// A file name alone is not a path: Play("walk.anim") uses an animation that was added before
				if (AddByPath(path, name))
				{
					if (!IsFoundInGame(path))
						manifest.AddWarning(fmt::format("{} uses a path that the game won't find: {}", name, path.generic_u8string()));
					continue;
				}

				AssetType type = AssetUtils::GetAssetType(path);
				bool isReference = type == AssetType::SHADER || (type != AssetType::NONE && path.has_parent_path());
				bool isUrl = text.find(u"://") != std::u16string::npos;
				if (begin == end && isReference && !isUrl)
					manifest.AddWarning(fmt::format("{} uses {}, which is not a registered asset", name, path.generic_u8string()));
			}
			catch (const std::exception&)
			{
				// Not a path, any text can be in a script
			}
		}
	}

	void AssetDependencyCollector::ScanYamlFile(const std::filesystem::path& filePath, const std::string& name, ExportManifest& manifest)
	{
		try
		{
			std::ifstream file(filePath);
			if (!file)
			{
				manifest.AddWarning(fmt::format("{} can't be read", name));
				return;
			}
			ScanYaml(YAML::Load(file), "", name, 0, manifest);
		}
		catch (const YAML::Exception& e)
		{
			manifest.AddWarning(fmt::format("{} can't be read: {}", name, e.what()));
		}
	}

	void AssetDependencyCollector::ScanYaml(const YAML::Node& node, const std::string& key, const std::string& name, int depth, ExportManifest& manifest)
	{
		// An alias can contain itself
		if (depth > s_MaxYamlDepth)
		{
			manifest.AddWarning(fmt::format("{} has too many levels, it was not searched completely", name));
			return;
		}

		if (node.IsMap())
		{
			for (auto it = node.begin(); it != node.end(); it++)
				ScanYaml(it->second, it->first.IsScalar() ? it->first.Scalar() : "", name, depth + 1, manifest);
		}
		else if (node.IsSequence())
		{
			for (auto it = node.begin(); it != node.end(); it++)
				ScanYaml(*it, key, name, depth + 1, manifest);
		}
		else if (node.IsScalar() && !node.Scalar().empty())
		{
			ScanValue(node.Scalar(), key, name, manifest);
		}
	}

	void AssetDependencyCollector::ScanValue(const std::string& value, const std::string& key, const std::string& name, ExportManifest& manifest)
	{
		UUIDType number = 0;
		const char* end = value.data() + value.size();
		auto [parsed, error] = std::from_chars(value.data(), end, number);
		if (error == std::errc() && parsed == end)
		{
			if (m_Registry.find(number) != m_Registry.end())
				Add(number, name);
			else if (number != INVALID_ASSET_HANDLE && (EndsWith(key, "Handle") || key == "Shader"))
				manifest.AddWarning(fmt::format("{} uses an asset that is not registered, {}: {}", name, key, number));
			return;
		}

		try
		{
			if (AddByPath(value, name))
			{
				if (!IsFoundInGame(value))
					manifest.AddWarning(fmt::format("{} uses a path that the game won't find, {}: {}", name, key, value));
			}
			// The entity of a prefab is named after its file
			else if (key != "Tag" && AssetUtils::GetAssetType(value) != AssetType::NONE)
				manifest.AddWarning(fmt::format("{} uses an asset that is not registered, {}: {}", name, key, value));
		}
		catch (const std::exception&)
		{
			// Not a path, ex: the name of an entity
		}
	}

	std::filesystem::path AssetDependencyCollector::Normalize(const std::filesystem::path& path) const
	{
		auto absolutePath = (m_AssetsDir / path).lexically_normal();
		auto relativePath = absolutePath.lexically_relative(m_AssetsDir);
		if (IsOutside(relativePath) && path.is_absolute())
		{
			// Ex: another case. This one reads from the disk
			std::error_code error;
			relativePath = std::filesystem::relative(path, m_AssetsDir, error);
		}
		return IsOutside(relativePath) ? absolutePath : relativePath;
	}

	std::string AssetDependencyCollector::ToKey(const std::filesystem::path& path)
	{
		// Windows ignores the case
		std::string key = path.generic_u8string();
		std::transform(key.begin(), key.end(), key.begin(), [](char c) { return c >= 'A' && c <= 'Z' ? (char)(c - 'A' + 'a') : c; });
		return key;
	}
}
