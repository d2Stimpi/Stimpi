#include "stpch.h"
#include "Stimpi/Scripting/ScriptEngine.h"

#include "Stimpi/Log.h"
#include "Stimpi/Core/Event.h"
#include "Stimpi/Utils/FileWatcher.h"

#include "Stimpi/Scene/ResourceManager.h"
#include "Stimpi/Scene/Component.h"

#include "Stimpi/Scripting/AppDomain.h"
#include "Stimpi/Scripting/GCHandle.h"
#include "Stimpi/Scripting/MonoUtils.h"
#include "Stimpi/Scripting/SceneScripts.h"
#include "Stimpi/Scripting/ScriptCatalog.h"
#include "Stimpi/Scripting/ScriptDomain.h"
#include "Stimpi/Scripting/ScriptGlue.h"
#include "Stimpi/Scripting/ScriptScope.h"
#include "Stimpi/Scripting/ScriptSerializer.h"

#include "mono/jit/jit.h"
#include "mono/metadata/appdomain.h"
#include "mono/metadata/assembly.h"
#include "mono/metadata/loader.h"
#include "mono/metadata/mono-gc.h"
#include "mono/metadata/object.h"
#include "mono/metadata/reflection.h"

#include <chrono>
#include <set>

/** TODO: fix issues:
 *  - Component adds a Script -> Script needs to be instantiated and so. Atm it won't be "active" before scene is reloaded
 *  - Editor crash when adding new script and attemtping to read Fields; Related to above issue.
 * 
 *  Features
 *  - Find a better way to handle Field & Property data, keeping a local value, type handling...
 */

#define MONO_LIB_PATH	"../mono/lib/mono/4.5"

namespace Stimpi
{
	struct ScriptEngineData
	{
		MonoDomain* m_RootDomain = nullptr;

		ScriptCatalog m_Catalog;

		// For scripts that don't belong to a scene. Without hot reload support, scenes use it as well
		std::shared_ptr<ScriptDomain> m_ToolDomain;

		// Added with AddScriptAssembly
		std::vector<std::filesystem::path> m_AddedAssemblies;

		// Script paths
		std::filesystem::path m_CoreScirptPath;
		std::filesystem::path m_ClientScirptPath;
		std::filesystem::path m_AssetsScriptPath;

		FileWatchListener m_OnScriptUpdated;

		// Files that changed since the last reload, see OnScriptFileChanged
		std::set<std::filesystem::path> m_ChangedFiles;
		std::chrono::steady_clock::time_point m_LastFileChange;
		int m_FailedReloads = 0;	// Since the last file change
		bool m_DeferreAsemblyReload = false;	// Reload assembly if script change was detected and scene was running
	};

	static ScriptEngineData* s_Data;

	// Scripts of all existing scenes, they add and remove themselves. Not in s_Data, scenes can outlive it
	static std::vector<SceneScripts*> s_SceneScripts;

	// A DLL is written in several steps, and each one is reported. Wait until there are no more changes
	static constexpr std::chrono::milliseconds s_FileChangeDelay{ 200 };
	// A file can still be locked after the last change, ex: by a virus scanner. That is not reported when it ends
	static constexpr int s_MaxFailedReloads = 5;

	static std::string s_CoreScriptName = "Stimpi-ScriptCore.dll";

	static std::string s_ClientScriptName = "Sandbox-Script.dll";


	// Absolute, and the same for each spelling of a path, because assemblies are looked up by path
	static std::filesystem::path NormalizePath(const std::filesystem::path& path)
	{
		std::error_code error;
		auto normalized = std::filesystem::weakly_canonical(std::filesystem::absolute(path), error);
		return error ? path : normalized;
	}

	static ScriptDomain* GetCurrentDomain()
	{
		ScriptDomain* domain = ScriptScope::GetDomain();
		ST_CORE_ASSERT_MSG(domain == nullptr, "Scripts are used without a ScriptScope");
		return domain;
	}

	void ScriptEngine::Init()
	{
		s_Data = new ScriptEngineData;

		// Note: full absolute path required for file watcher
		s_Data->m_CoreScirptPath = NormalizePath(ResourceManager::GetScriptsPath() / s_CoreScriptName);
		s_Data->m_ClientScirptPath = NormalizePath(ResourceManager::GetScriptsPath() / s_ClientScriptName);
		s_Data->m_AssetsScriptPath = NormalizePath(ResourceManager::GetAssetsPath() / "scripts");

		InitMono();
		ScriptGlue::RegisterFucntions();	// Once, Mono keeps them for every app domain
		BuildCatalog();
		ScriptSeriaizer::RegisterSirializableTypes();

		// Register Hot reload watcher
		s_Data->m_OnScriptUpdated = [](SystemShellEvent* event)
		{
			ST_CORE_INFO("[ScriptEngine] Script file event {} - {}", (int)event->GetType(), event->GetFilePath());
			OnScriptFileChanged(event->GetFilePath());
			if (event->GetType() == SystemShellEventType::SH_RENAMED)
				OnScriptFileChanged(event->GetNewFilePath());
		};

#if ST_SCRIPT_HOT_RELOAD
		FileWatcher::AddWatcher(s_Data->m_CoreScirptPath, s_Data->m_OnScriptUpdated);
		FileWatcher::AddWatcher(s_Data->m_ClientScirptPath, s_Data->m_OnScriptUpdated);
		FileWatcher::AddWatcher(s_Data->m_AssetsScriptPath, s_Data->m_OnScriptUpdated);
#endif
	}

	void ScriptEngine::Shutdown()
	{
#if ST_SCRIPT_HOT_RELOAD
		FileWatcher::RemoveWatcher(s_Data->m_CoreScirptPath);
		FileWatcher::RemoveWatcher(s_Data->m_ClientScirptPath);
		FileWatcher::RemoveWatcher(s_Data->m_AssetsScriptPath);
#endif

		// Scenes can exist longer than Mono
		for (SceneScripts* sceneScripts : s_SceneScripts)
			sceneScripts->Unload();
		s_Data->m_ToolDomain.reset();
		ShutdownMono();

		delete s_Data;
		s_Data = nullptr;
	}

	bool ScriptEngine::BuildCatalog()
	{
		std::vector<std::filesystem::path> paths;
		if (std::filesystem::exists(s_Data->m_AssetsScriptPath))
		{
			for (auto& directoryEntry : std::filesystem::directory_iterator(s_Data->m_AssetsScriptPath))
			{
				if (directoryEntry.path().extension() == ".dll")
					paths.push_back(NormalizePath(directoryEntry.path()));
			}
		}
		paths.insert(paths.end(), s_Data->m_AddedAssemblies.begin(), s_Data->m_AddedAssemblies.end());

		return s_Data->m_Catalog.Build(s_Data->m_CoreScirptPath, s_Data->m_ClientScirptPath, paths);
	}

	static std::shared_ptr<ScriptDomain> LoadNewDomain()
	{
		auto domain = std::make_shared<ScriptDomain>(s_Data->m_Catalog);
		if (!domain->LoadCore(s_Data->m_CoreScirptPath, s_Data->m_ClientScirptPath))
			ST_CORE_ERROR("[ScriptEngine] Failed to load {}, scripting is not available", s_CoreScriptName);
		return domain;
	}

	std::shared_ptr<ScriptDomain> ScriptEngine::CreateDomain()
	{
		if (s_Data == nullptr)
			return nullptr;

#if ST_SCRIPT_HOT_RELOAD
		return LoadNewDomain();
#else
		return GetToolDomain();
#endif
	}

	std::shared_ptr<ScriptDomain> ScriptEngine::GetToolDomain()
	{
		if (s_Data->m_ToolDomain == nullptr)
			s_Data->m_ToolDomain = LoadNewDomain();
		return s_Data->m_ToolDomain;
	}

	bool ScriptEngine::ReloadAssembly()
	{
#if ST_SCRIPT_HOT_RELOAD
		if (IsAnyScenePlaying())
		{
			s_Data->m_DeferreAsemblyReload = true;
			return true;
		}

		if (!BuildCatalog())
		{
			ST_CORE_ERROR("[ScriptEngine] Failed to read the core or client scripts, the previous version is kept");
			return false;
		}

		s_Data->m_ToolDomain.reset();
		for (SceneScripts* sceneScripts : s_SceneScripts)
			sceneScripts->Reload();
		return true;
#else
		ST_CORE_WARN("[ScriptEngine] ReloadAssembly is not implemented in this build version");
		return false;
#endif
	}

	bool ScriptEngine::ReloadAssetAssembly(const std::filesystem::path& assetPath)
	{
#if ST_SCRIPT_HOT_RELOAD
		if (assetPath.extension() != ".dll")
			return true;

		auto path = NormalizePath(assetPath);
		if (IsAnyScenePlaying())
		{
			for (SceneScripts* sceneScripts : s_SceneScripts)
			{
				// If loading it failed, there is nothing to unload and entities are waiting for their script
				auto& domain = sceneScripts->GetDomain();
				if (domain && domain->RetryAssembly(path))
					sceneScripts->CreateMissingInstances();
			}
			s_Data->m_DeferreAsemblyReload = true;
			return true;
		}

		bool updated = std::filesystem::exists(path) ? s_Data->m_Catalog.Update(path) : s_Data->m_Catalog.Remove(path);
		if (!updated)
		{
			// Ex: it, core or client is still being written. The version that is already loaded stays in use
			ST_CORE_ERROR("[ScriptEngine] Failed to reload {}, the previous version is kept", path.string());
			return false;
		}

		if (s_Data->m_ToolDomain && s_Data->m_ToolDomain->UsesAssembly(path))
			s_Data->m_ToolDomain.reset();

		for (SceneScripts* sceneScripts : s_SceneScripts)
		{
			auto& domain = sceneScripts->GetDomain();
			if (domain && (domain->UsesAssembly(path) || !domain->MatchesCatalog()))
				sceneScripts->Reload();
			else
				sceneScripts->CreateMissingInstances();	// Entities could be waiting for one of its classes
		}
		return true;
#else
		ST_CORE_WARN("[ScriptEngine] ReloadAssetAssembly is not implemented in this build version");
		return false;
#endif
	}

	bool ScriptEngine::AddScriptAssembly(const std::filesystem::path& path)
	{
		s_Data->m_AddedAssemblies.push_back(NormalizePath(path));
		return s_Data->m_Catalog.Update(s_Data->m_AddedAssemblies.back());
	}

	MonoAssembly* ScriptEngine::GetScriptAssembly(const std::filesystem::path& path)
	{
		return GetCurrentDomain()->GetAssembly(NormalizePath(path));
	}

	bool ScriptEngine::HasScriptClass(const std::string& className)
	{
		return s_Data->m_Catalog.FindAssembly(className) != nullptr;
	}

	std::shared_ptr<ScriptClass> ScriptEngine::GetClass(const std::string& namespaceName, const std::string& className)
	{
		return GetCurrentDomain()->FindClass(namespaceName, className);
	}

	void ScriptEngine::InitMono()
	{
#ifdef ST_PLATFORM_WEB
		// .NET has already started Mono, and it can only be started once
		MonoDomain* rootDomain = mono_get_root_domain();
#else
		mono_set_assemblies_path(MONO_LIB_PATH);

		MonoDomain* rootDomain = mono_jit_init("StimpiJitRuntime");
#endif
		ST_CORE_ASSERT_MSG(rootDomain == nullptr, "Invalid Mono JIT Domain");

		// Store the root domain pointer
		s_Data->m_RootDomain = rootDomain;
	}

	void ScriptEngine::ShutdownMono()
	{
#ifndef ST_PLATFORM_WEB	// On the web Mono belongs to .NET
		mono_jit_cleanup(s_Data->m_RootDomain);
#endif
		s_Data->m_RootDomain = nullptr;
	}

	ScriptClass& ScriptEngine::GetEntityBaseClass()
	{
		return GetCurrentDomain()->GetEntityBaseClass();
	}

	ScriptInstance* ScriptEngine::GetAttributeLookup()
	{
		return GetCurrentDomain()->GetAttributeLookup();
	}

	MonoImage* ScriptEngine::GetCoreAssemblyImage()
	{
		return GetCurrentDomain()->GetCoreImage();
	}

	MonoDomain* ScriptEngine::GetAppDomain()
	{
		return GetCurrentDomain()->GetMonoDomain();
	}

	void ScriptEngine::AddSceneScripts(SceneScripts* sceneScripts)
	{
		s_SceneScripts.push_back(sceneScripts);
	}

	void ScriptEngine::RemoveSceneScripts(SceneScripts* sceneScripts)
	{
		s_SceneScripts.erase(std::remove(s_SceneScripts.begin(), s_SceneScripts.end(), sceneScripts), s_SceneScripts.end());
	}

	bool ScriptEngine::IsAnyScenePlaying()
	{
		return std::any_of(s_SceneScripts.begin(), s_SceneScripts.end(), [](SceneScripts* scripts) { return scripts->IsPlaying(); });
	}

	void ScriptEngine::OnScriptFileChanged(const std::filesystem::path& path)
	{
		s_Data->m_ChangedFiles.insert(NormalizePath(path));
		s_Data->m_LastFileChange = std::chrono::steady_clock::now();
		s_Data->m_FailedReloads = 0;
	}

	void ScriptEngine::RetryReload(const std::filesystem::path& path)
	{
		if (s_Data->m_FailedReloads < s_MaxFailedReloads)
		{
			s_Data->m_ChangedFiles.insert(path);
			s_Data->m_LastFileChange = std::chrono::steady_clock::now();
		}
	}

	void ScriptEngine::ApplyPendingReload()
	{
		if (s_Data == nullptr)
			return;

		if (!s_Data->m_ChangedFiles.empty() && std::chrono::steady_clock::now() - s_Data->m_LastFileChange >= s_FileChangeDelay)
		{
			auto files = std::move(s_Data->m_ChangedFiles);
			s_Data->m_ChangedFiles.clear();

			// A full reload includes the asset assemblies
			if (files.count(s_Data->m_CoreScirptPath) || files.count(s_Data->m_ClientScirptPath))
				s_Data->m_DeferreAsemblyReload = true;

			if (!s_Data->m_DeferreAsemblyReload || IsAnyScenePlaying())
			{
				std::vector<std::filesystem::path> failed;
				for (auto& path : files)
				{
					if (path != s_Data->m_CoreScirptPath && path != s_Data->m_ClientScirptPath && !ReloadAssetAssembly(path))
						failed.push_back(path);
				}

				if (!failed.empty())
					s_Data->m_FailedReloads++;
				for (auto& path : failed)
					RetryReload(path);
			}
		}

		if (s_Data->m_DeferreAsemblyReload && !IsAnyScenePlaying())
		{
			s_Data->m_DeferreAsemblyReload = false;
			if (!ReloadAssembly())
			{
				s_Data->m_FailedReloads++;
				RetryReload(s_Data->m_CoreScirptPath);
			}
		}
	}

	std::vector<std::string>& ScriptEngine::GetScriptClassNames()
	{
		return s_Data->m_Catalog.GetClassNames();
	}


	MonoReflectionType* ScriptEngine::GetMonoReflectionTypeByName(std::string typeName)
	{
		MonoType* monoType = nullptr;
		for (MonoImage* image : { GetCurrentDomain()->GetCoreImage(), GetCurrentDomain()->GetClientImage() })
		{
			if (monoType == nullptr && image)
				monoType = mono_reflection_type_from_name(typeName.data(), image);
		}
		if (monoType)
			return mono_type_get_object(ScriptEngine::GetAppDomain(), monoType);

		return nullptr;
	}

	MonoReflectionType* ScriptEngine::GetMonoReflectionType(MonoType* type)
	{
		if (type)
			return mono_type_get_object(ScriptEngine::GetAppDomain(), type);

		return nullptr;
	}

	MonoString* ScriptEngine::CreateMonoString(const std::string& str)
	{
		return mono_string_new(ScriptEngine::GetAppDomain(), str.c_str());
	}

	std::string ScriptEngine::GetStringFromMonoString(MonoString* monoString)
	{
		return MonoUtils::MonoStringToUTF8(monoString);
	}

	void ScriptEngine::AddInternalCall(const std::string& name, const void* function)
	{
		mono_add_internal_call(name.c_str(), function);
	}

	uint64_t ScriptEngine::GetGCUsedSize()
	{
		return mono_gc_get_used_size();
	}


	uint64_t ScriptEngine::GetGCHeapSize()
	{
		return mono_gc_get_heap_size();
	}

	void ScriptEngine::ForceGCCollect()
	{
		mono_gc_collect(mono_gc_max_generation());
	}

	uint32_t ScriptEngine::GetGCHandleCount()
	{
		return GCHandle::GetCount();
	}

	uint32_t ScriptEngine::GetAppDomainCount()
	{
		return AppDomain::GetCount();
	}
}
