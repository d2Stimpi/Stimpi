#include "stpch.h"
#include "Stimpi/Scripting/ScriptRuntime.h"

#include "Stimpi/Log.h"
#include "Stimpi/Core/Event.h"
#include "Stimpi/Scene/ResourceManager.h"
#include "Stimpi/Scripting/SceneScripts.h"
#include "Stimpi/Scripting/ScriptDomain.h"
#include "Stimpi/Scripting/ScriptGlue.h"
#include "Stimpi/Scripting/ScriptSerializer.h"
#include "Stimpi/Utils/FileWatcher.h"

#include "mono/jit/jit.h"
#include "mono/metadata/appdomain.h"
#include "mono/metadata/assembly.h"

#define MONO_LIB_PATH	"../mono/lib/mono/4.5"

namespace Stimpi
{
	static ScriptRuntime* s_Runtime = nullptr;

	// A DLL is written in several steps, and each one is reported. Wait until there are no more changes
	static constexpr std::chrono::milliseconds s_FileChangeDelay{ 200 };
	// A file can still be locked after the last change, ex: by a virus scanner. That is not reported when it ends
	static constexpr int s_MaxFailedReloads = 5;

	static constexpr const char* s_CoreAssemblyName = "Stimpi-ScriptCore.dll";
	static constexpr const char* s_ClientAssemblyName = "Sandbox-Script.dll";

	// Absolute, and the same for each spelling of a path, because assemblies are looked up by path
	static std::filesystem::path NormalizePath(const std::filesystem::path& path)
	{
		std::error_code error;
		auto normalized = std::filesystem::weakly_canonical(std::filesystem::absolute(path), error);
		return error ? path : normalized;
	}

	ScriptRuntime::ScriptRuntime()
	{
		ST_CORE_ASSERT_MSG(s_Runtime != nullptr, "There can only be one ScriptRuntime");
		s_Runtime = this;

		m_CorePath = NormalizePath(ResourceManager::GetScriptsPath() / s_CoreAssemblyName);
		m_ClientPath = NormalizePath(ResourceManager::GetScriptsPath() / s_ClientAssemblyName);
		m_AssetScriptsPath = NormalizePath(ResourceManager::GetAssetsPath() / "scripts");

		StartMono();
		ScriptGlue::RegisterFunctions();	// Once, Mono keeps them for every app domain
		ScriptSerializer::RegisterSerializableTypes();
		BuildCatalog();
		AddFileWatchers();
	}

	ScriptRuntime::~ScriptRuntime()
	{
		RemoveFileWatchers();

		// Their C# objects can't be used or released once Mono is stopped
		for (SceneScripts* sceneScripts : m_SceneScripts)
		{
			if (sceneScripts->GetDomain())
				ST_CORE_WARN("[ScriptRuntime] A scene with scripts still exists, they are unloaded");
			sceneScripts->Unload();
		}

		m_ToolDomain.reset();
		StopMono();
		s_Runtime = nullptr;
	}

	ScriptRuntime& ScriptRuntime::Get()
	{
		ST_CORE_ASSERT_MSG(s_Runtime == nullptr, "There is no ScriptRuntime");
		return *s_Runtime;
	}

	bool ScriptRuntime::Exists()
	{
		return s_Runtime != nullptr;
	}

	void ScriptRuntime::StartMono()
	{
#ifdef ST_PLATFORM_WEB
		// .NET has already started Mono, and it can only be started once
		m_RootDomain = mono_get_root_domain();
#else
		mono_set_assemblies_path(MONO_LIB_PATH);
		m_RootDomain = mono_jit_init("StimpiJitRuntime");
#endif
		ST_CORE_ASSERT_MSG(m_RootDomain == nullptr, "Invalid Mono JIT Domain");
	}

	void ScriptRuntime::StopMono()
	{
#ifndef ST_PLATFORM_WEB	// On the web Mono belongs to .NET
		mono_jit_cleanup(m_RootDomain);
#endif
		m_RootDomain = nullptr;
	}

	void ScriptRuntime::AddFileWatchers()
	{
#if ST_SCRIPT_HOT_RELOAD
		FileWatchListener listener = [this](SystemShellEvent* event)
		{
			ST_CORE_INFO("[ScriptRuntime] Script file event {} - {}", (int)event->GetType(), event->GetFilePath());
			OnScriptFileChanged(event->GetFilePath());
			if (event->GetType() == SystemShellEventType::SH_RENAMED)
				OnScriptFileChanged(event->GetNewFilePath());
		};

		// They need absolute paths
		for (auto& path : { m_CorePath, m_ClientPath, m_AssetScriptsPath })
			FileWatcher::AddWatcher(path, listener);
#endif
	}

	void ScriptRuntime::RemoveFileWatchers()
	{
#if ST_SCRIPT_HOT_RELOAD
		for (auto& path : { m_CorePath, m_ClientPath, m_AssetScriptsPath })
			FileWatcher::RemoveWatcher(path);
#endif
	}

	bool ScriptRuntime::BuildCatalog()
	{
		return m_Catalog.Build(m_CorePath, m_ClientPath, GetOtherAssemblies());
	}

	std::vector<std::filesystem::path> ScriptRuntime::GetOtherAssemblies() const
	{
		std::vector<std::filesystem::path> paths;
		if (std::filesystem::exists(m_AssetScriptsPath))
		{
			for (auto& directoryEntry : std::filesystem::directory_iterator(m_AssetScriptsPath))
			{
				if (directoryEntry.path().extension() == ".dll")
					paths.push_back(NormalizePath(directoryEntry.path()));
			}
		}
		paths.insert(paths.end(), m_AddedAssemblies.begin(), m_AddedAssemblies.end());
		return paths;
	}

	std::shared_ptr<ScriptDomain> ScriptRuntime::LoadDomain()
	{
		auto domain = std::make_shared<ScriptDomain>(m_Catalog);
		if (!domain->LoadCore(m_CorePath, m_ClientPath))
			ST_CORE_ERROR("[ScriptRuntime] Failed to load {}, scripting is not available", s_CoreAssemblyName);
		return domain;
	}

	std::shared_ptr<ScriptDomain> ScriptRuntime::CreateDomain()
	{
#if ST_SCRIPT_HOT_RELOAD
		return LoadDomain();
#else
		return GetToolDomain();
#endif
	}

	std::shared_ptr<ScriptDomain> ScriptRuntime::GetToolDomain()
	{
		if (m_ToolDomain == nullptr)
			m_ToolDomain = LoadDomain();
		return m_ToolDomain;
	}

	bool ScriptRuntime::ReloadAssembly()
	{
#if ST_SCRIPT_HOT_RELOAD
		if (IsAnyScenePlaying())
		{
			m_ReloadPending = true;
			return true;
		}

		if (!BuildCatalog())
		{
			ST_CORE_ERROR("[ScriptRuntime] Failed to read the core or client scripts, the previous version is kept");
			m_FullReloadFailed = true;
			return false;
		}

		// Everything was read just now. A file that is still being written is reported again
		m_FullReloadFailed = false;
		m_FailedReloads = 0;
		m_ChangedFiles.clear();

		m_ToolDomain.reset();
		for (SceneScripts* sceneScripts : m_SceneScripts)
			sceneScripts->Reload();

		// The scripts of a file that couldn't be read are missing now, ex: because it is locked
		for (auto& path : GetOtherAssemblies())
		{
			if (!m_Catalog.HasAssembly(path))
				RetryReload(path);
		}
		return true;
#else
		ST_CORE_WARN("[ScriptRuntime] ReloadAssembly is not implemented in this build version");
		return false;
#endif
	}

	bool ScriptRuntime::ReloadAssetAssembly(const std::filesystem::path& assetPath)
	{
#if ST_SCRIPT_HOT_RELOAD
		if (assetPath.extension() != ".dll")
			return true;

		auto path = NormalizePath(assetPath);
		if (IsAnyScenePlaying())
		{
			bool loaded = true;
			for (SceneScripts* sceneScripts : m_SceneScripts)
			{
				// If loading it failed, there is nothing to unload and entities are waiting for their script
				auto& domain = sceneScripts->GetDomain();
				if (domain && domain->RetryAssembly(path))
				{
					sceneScripts->CreateMissingInstances();
					loaded = loaded && !domain->FailedToLoad(path);
				}
			}
			m_ReloadPending = true;
			return loaded;
		}

		bool updated = std::filesystem::exists(path) ? m_Catalog.Update(path) : m_Catalog.Remove(path);
		if (!updated)
		{
			// Ex: it, core or client is still being written. The version that is already loaded stays in use
			ST_CORE_ERROR("[ScriptRuntime] Failed to reload {}, the previous version is kept", path.string());
			return false;
		}
		m_ChangedFiles.erase(path);

		if (m_ToolDomain && m_ToolDomain->UsesAssembly(path))
			m_ToolDomain.reset();

		for (SceneScripts* sceneScripts : m_SceneScripts)
		{
			auto& domain = sceneScripts->GetDomain();
			if (domain && (domain->UsesAssembly(path) || !domain->MatchesCatalog()))
				sceneScripts->Reload();
			else
				sceneScripts->CreateMissingInstances();	// Entities could be waiting for one of its classes
		}
		return true;
#else
		ST_CORE_WARN("[ScriptRuntime] ReloadAssetAssembly is not implemented in this build version");
		return false;
#endif
	}

	bool ScriptRuntime::AddScriptAssembly(const std::filesystem::path& path)
	{
		m_AddedAssemblies.push_back(NormalizePath(path));
		return m_Catalog.Update(m_AddedAssemblies.back());
	}

	void ScriptRuntime::AddSceneScripts(SceneScripts* sceneScripts)
	{
		if (std::find(m_SceneScripts.begin(), m_SceneScripts.end(), sceneScripts) == m_SceneScripts.end())
			m_SceneScripts.push_back(sceneScripts);
	}

	void ScriptRuntime::RemoveSceneScripts(SceneScripts* sceneScripts)
	{
		m_SceneScripts.erase(std::remove(m_SceneScripts.begin(), m_SceneScripts.end(), sceneScripts), m_SceneScripts.end());
	}

	bool ScriptRuntime::IsAnyScenePlaying() const
	{
		return std::any_of(m_SceneScripts.begin(), m_SceneScripts.end(), [](SceneScripts* scripts) { return scripts->IsPlaying(); });
	}

	void ScriptRuntime::OnScriptFileChanged(const std::filesystem::path& path)
	{
		m_ChangedFiles.insert(NormalizePath(path));
		if (m_FullReloadFailed)
			m_ChangedFiles.insert(m_CorePath);
		m_LastFileChange = std::chrono::steady_clock::now();
		m_FailedReloads = 0;
	}

	void ScriptRuntime::RetryReload(const std::filesystem::path& path)
	{
		if (m_FailedReloads < s_MaxFailedReloads)
		{
			m_ChangedFiles.insert(path);
			m_LastFileChange = std::chrono::steady_clock::now();
		}
	}

	void ScriptRuntime::Update()
	{
		if (!m_ChangedFiles.empty() && std::chrono::steady_clock::now() - m_LastFileChange >= s_FileChangeDelay)
			ReloadChangedFiles();

		if (m_ReloadPending && !IsAnyScenePlaying())
		{
			m_ReloadPending = false;
			if (!ReloadAssembly())
			{
				m_FailedReloads++;
				RetryReload(m_CorePath);
			}
		}
	}

	void ScriptRuntime::ReloadChangedFiles()
	{
		auto files = std::move(m_ChangedFiles);
		m_ChangedFiles.clear();

		// A full reload includes the asset assemblies, but failed ones can already be loaded while it waits
		if (files.count(m_CorePath) || files.count(m_ClientPath))
			m_ReloadPending = true;
		if (m_ReloadPending && !IsAnyScenePlaying())
			return;

		std::vector<std::filesystem::path> failed;
		for (auto& path : files)
		{
			if (path != m_CorePath && path != m_ClientPath && !ReloadAssetAssembly(path))
				failed.push_back(path);
		}

		if (!failed.empty())
			m_FailedReloads++;
		for (auto& path : failed)
			RetryReload(path);
	}
}
