#pragma once

#include "Stimpi/Core/Core.h"
#include "Stimpi/Core/Project.h"
#include "Stimpi/Export/ExportManifest.h"

#include <filesystem>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace YAML
{
	class Node;
}

namespace Stimpi
{
	/**
	 * Finds every asset that is used by the root assets and the scripts, directly or through other assets.
	 *
	 * Asset files are searched for handles and paths of registered assets, without loading them. This way it
	 * doesn't have to know the components. It can find an asset that isn't needed, which only makes the game larger.
	 */
	class ST_API AssetDependencyCollector
	{
	public:
		explicit AssetDependencyCollector(const Project& project);

		// Absolute, or relative to the assets folder. Returns false if there is no such asset in the registry
		bool AddRoot(const std::filesystem::path& assetPath, const std::string& referencedBy);
		// Adds the assets that are named in the code, ex: AddAnimation("animations\\walk.anim")
		void AddScript(const std::filesystem::path& assemblyPath);

		void Collect(ExportManifest& manifest);

	private:
		struct PendingAsset
		{
			AssetHandle m_Handle;
			std::string m_ReferencedBy;
		};

		void Add(AssetHandle handle, const std::string& referencedBy);
		// Returns false if it isn't the path of a registered asset
		bool AddByPath(const std::filesystem::path& path, const std::string& referencedBy);

		void CollectPending(ExportManifest& manifest);
		void CollectAsset(const PendingAsset& asset, ExportManifest& manifest);
		void ScanScript(const std::filesystem::path& assemblyPath, ExportManifest& manifest);
		void ScanYamlFile(const std::filesystem::path& filePath, const std::string& name, ExportManifest& manifest);
		void ScanYaml(const YAML::Node& node, const std::string& key, const std::string& name, int depth, ExportManifest& manifest);
		void ScanValue(const std::string& value, const std::string& key, const std::string& name, ExportManifest& manifest);

		// Relative to the assets folder if it is inside of it, without "..", otherwise absolute
		std::filesystem::path Normalize(const std::filesystem::path& path) const;
		static std::string ToKey(const std::filesystem::path& path);

	private:
		const AssetRegistry& m_Registry;
		std::filesystem::path m_AssetsDir;
		std::filesystem::path m_GraphsDir;
		// More than one handle can have the same path, and shaders in different folders the same name
		std::unordered_multimap<std::string, AssetHandle> m_HandlesByPath;
		std::unordered_multimap<std::string, AssetHandle> m_ShadersByName;

		std::vector<std::filesystem::path> m_Scripts;
		std::vector<PendingAsset> m_Pending;
		std::unordered_set<AssetHandle> m_Visited;	// each asset is scanned once, also stops cycles
	};
}
