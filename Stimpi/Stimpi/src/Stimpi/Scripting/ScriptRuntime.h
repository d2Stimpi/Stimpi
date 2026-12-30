#pragma once

#include "Stimpi/Core/Core.h"
#include "Stimpi/Scripting/MonoTypes.h"
#include "Stimpi/Scripting/ScriptCatalog.h"

#include <chrono>
#include <filesystem>
#include <memory>
#include <set>
#include <vector>

namespace Stimpi
{
	class SceneScripts;
	class ScriptDomain;

	/**
	 * Runs Mono, knows which script assemblies there are, and reloads them when they change. Everything that is
	 * loaded from the assemblies belongs to a ScriptDomain, and so to a scene.
	 * Owned by Application. Mono can only be started once, so there can only be one in the lifetime of the process.
	 */
	class ST_API ScriptRuntime
	{
	public:
		ScriptRuntime();
		// All scenes should be destroyed before
		~ScriptRuntime();

		ScriptRuntime(const ScriptRuntime&) = delete;
		ScriptRuntime& operator=(const ScriptRuntime&) = delete;

		// Scenes are created in many places, this is how they find it
		static ScriptRuntime& Get();
		static bool Exists();

		const ScriptCatalog& GetCatalog() const { return m_Catalog; }
		// Adds an assembly with Entity scripts that is not part of the project. It is loaded again on each reload
		bool AddScriptAssembly(const std::filesystem::path& path);

		// A new domain for a scene, see SceneScripts
		std::shared_ptr<ScriptDomain> CreateDomain();
		// For scripts that don't belong to a scene, ex: editor tools. Use it with a ScriptScope
		std::shared_ptr<ScriptDomain> GetToolDomain();

		// Call once per frame, and when a scene stops. Reloads the scripts if their files changed
		void Update();

		// Loads the scripts of all scenes again. Keeps the loaded ones if the core or client DLL can't be read
		// Waits while a scene is playing. Returns false if reading them failed
		bool ReloadAssembly();
		// Call when a DLL in the assets was changed, added or removed. Reloads only the scenes that use it
		bool ReloadAssetAssembly(const std::filesystem::path& assetPath);
		// Called by the file watcher. Update reloads the file when it hasn't changed for a moment
		void OnScriptFileChanged(const std::filesystem::path& path);

		// Called by SceneScripts, to reload the scripts of all scenes. Adding it again does nothing
		void AddSceneScripts(SceneScripts* sceneScripts);
		void RemoveSceneScripts(SceneScripts* sceneScripts);

	private:
		void StartMono();
		void StopMono();
		void AddFileWatchers();
		void RemoveFileWatchers();

		bool BuildCatalog();
		std::vector<std::filesystem::path> GetOtherAssemblies() const;	// Those in the assets, and the added ones
		std::shared_ptr<ScriptDomain> LoadDomain();
		bool IsAnyScenePlaying() const;
		void ReloadChangedFiles();
		void RetryReload(const std::filesystem::path& path);	// Gives up after a few failed reloads

	private:
		MonoDomain* m_RootDomain = nullptr;

		// Absolute paths
		std::filesystem::path m_CorePath;
		std::filesystem::path m_ClientPath;
		std::filesystem::path m_AssetScriptsPath;
		std::vector<std::filesystem::path> m_AddedAssemblies;	// Added with AddScriptAssembly

		ScriptCatalog m_Catalog;
		std::vector<SceneScripts*> m_SceneScripts;	// Scripts of all scenes, not owned
		std::shared_ptr<ScriptDomain> m_ToolDomain;	// Without hot reload support, scenes use it as well

		// Files that changed since the last reload, see OnScriptFileChanged
		std::set<std::filesystem::path> m_ChangedFiles;
		std::chrono::steady_clock::time_point m_LastFileChange;
		int m_FailedReloads = 0;	// Since the last file change
		bool m_ReloadPending = false;	// Full reload, waits until no scene is playing
		bool m_FullReloadFailed = false;	// The next change of any file has to reload everything
	};
}
