#include "stpch.h"
#include "Stimpi/Scripting/ScriptEngine.h"

#include "Stimpi/Log.h"
#include "Stimpi/Core/Event.h"
#include "Stimpi/Utils/FileWatcher.h"

#include "Stimpi/Scene/ResourceManager.h"
#include "Stimpi/Scene/Component.h"

#include "Stimpi/Scripting/GCHandle.h"
#include "Stimpi/Scripting/MonoUtils.h"
#include "Stimpi/Scripting/SceneScripts.h"
#include "Stimpi/Scripting/ScriptDomain.h"
#include "Stimpi/Scripting/ScriptGlue.h"
#include "Stimpi/Scripting/ScriptSerializer.h"

#include "mono/jit/jit.h"
#include "mono/metadata/appdomain.h"
#include "mono/metadata/assembly.h"
#include "mono/metadata/loader.h"
#include "mono/metadata/mono-gc.h"
#include "mono/metadata/object.h"
#include "mono/metadata/reflection.h"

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

		// Shared by all scenes, replaced when the scripts are reloaded
		std::shared_ptr<ScriptDomain> m_Domain;

		// Added with AddScriptAssembly
		std::vector<std::filesystem::path> m_AddedAssemblies;

		// Script paths
		std::filesystem::path m_CoreScirptPath;
		std::filesystem::path m_ClientScirptPath;
		std::filesystem::path m_AssetsScriptPath;

		FileWatchListener m_OnScriptUpdated;
		FileWatchListener m_OnAssetScriptsUpdated;	// Track script assets (generated from VisualScripting)
		bool m_DeferreAsemblyReload = false;	// Reload assembly if script change was detected and scene was running
	};

	static ScriptEngineData* s_Data;

	// Scripts of all existing scenes, they add and remove themselves. Not in s_Data, scenes can outlive it
	static std::vector<SceneScripts*> s_SceneScripts;

	static std::string s_CoreScriptName = "Stimpi-ScriptCore.dll";

	static std::string s_ClientScriptName = "Sandbox-Script.dll";


	void ScriptEngine::Init()
	{
		s_Data = new ScriptEngineData;

		// Note: full absolute path required for file watcher
		s_Data->m_CoreScirptPath = std::filesystem::absolute(ResourceManager::GetScriptsPath()) / s_CoreScriptName;
		s_Data->m_ClientScirptPath = std::filesystem::absolute(ResourceManager::GetScriptsPath()) / s_ClientScriptName;
		s_Data->m_AssetsScriptPath = std::filesystem::absolute(ResourceManager::GetAssetsPath()) / "scripts";

		InitMono();
		ScriptGlue::RegisterFucntions();	// Once, Mono keeps them for every app domain
		LoadDomain();
		ScriptSeriaizer::RegisterSirializableTypes();

		// Register Hot reload watcher
		s_Data->m_OnScriptUpdated = [](SystemShellEvent* event)
		{
			ST_CORE_INFO("ScriptEngine - sh event {}", (int)event->GetType());
			if (!IsAnyScenePlaying())
			{
				// TODO: check double event trigger on copy/paste?
				// Missing script fields init after reload of dlls (when scene is loaded, fields are populated)
				if (event->GetType() == SystemShellEventType::SH_UPDATED)
				{
					ReloadAssembly();
				}
			}
			else
			{
				s_Data->m_DeferreAsemblyReload = true;
			}
		};

		s_Data->m_OnAssetScriptsUpdated = [](SystemShellEvent * event)
		{
			if (event->GetType() == SystemShellEventType::SH_UPDATED)
			{
				ST_CORE_INFO("ScriptEngine: SH_UPDATED - {}", event->GetFilePath());
				ReloadAssetAssembly(event->GetFilePath());
			}

			if (event->GetType() == SystemShellEventType::SH_CREATED)
			{
				ST_CORE_INFO("ScriptEngine: SH_CREATED - {}", event->GetFilePath());
				ReloadAssetAssembly(event->GetFilePath());
			}

			if (event->GetType() == SystemShellEventType::SH_RENAMED)
			{
				ST_CORE_INFO("ScriptEngine: event SH_RENAMED - {} -> {}", event->GetFilePath(), event->GetNewFilePath());
			}

			if (event->GetType() == SystemShellEventType::SH_DELETED)
			{
				ST_CORE_INFO("ScriptEngine: event SH_DELETED - {}", event->GetFilePath());
			}
		};

#if ST_SCRIPT_HOT_RELOAD
		FileWatcher::AddWatcher(s_Data->m_CoreScirptPath, s_Data->m_OnScriptUpdated);
		FileWatcher::AddWatcher(s_Data->m_ClientScirptPath, s_Data->m_OnScriptUpdated);
		FileWatcher::AddWatcher(s_Data->m_AssetsScriptPath, s_Data->m_OnAssetScriptsUpdated);
#endif
	}

	void ScriptEngine::Shutdown()
	{
#if ST_SCRIPT_HOT_RELOAD
		FileWatcher::RemoveWatcher(s_Data->m_CoreScirptPath);
		FileWatcher::RemoveWatcher(s_Data->m_ClientScirptPath);
		FileWatcher::RemoveWatcher(s_Data->m_AssetsScriptPath);
#endif

		UnloadDomain();
		ShutdownMono();

		delete s_Data;
		s_Data = nullptr;
	}

	void ScriptEngine::LoadDomain()
	{
		s_Data->m_Domain = std::make_shared<ScriptDomain>();
		if (!s_Data->m_Domain->LoadCore(s_Data->m_CoreScirptPath, s_Data->m_ClientScirptPath))
		{
			ST_CORE_ERROR("[ScriptEngine] Failed to load {}, scripting is not available", s_CoreScriptName);
			return;
		}

		if (std::filesystem::exists(s_Data->m_AssetsScriptPath))
		{
			for (auto& directoryEntry : std::filesystem::directory_iterator(s_Data->m_AssetsScriptPath))
			{
				if (directoryEntry.path().extension() == ".dll")
					s_Data->m_Domain->LoadScriptAssembly(directoryEntry.path());
			}
		}

		for (auto& path : s_Data->m_AddedAssemblies)
			s_Data->m_Domain->LoadScriptAssembly(path);
	}

	void ScriptEngine::UnloadDomain()
	{
		// Also releases the domain in each scene. Scenes can exist longer than Mono
		for (SceneScripts* sceneScripts : s_SceneScripts)
			sceneScripts->SaveAndDestroyInstances();

		if (s_Data->m_Domain.use_count() > 1)
			ST_CORE_ERROR("[ScriptEngine] The script domain is still in use, it is not unloaded");
		s_Data->m_Domain.reset();
	}

	void ScriptEngine::ReloadAssembly()
	{
#if ST_SCRIPT_HOT_RELOAD
		UnloadDomain();
		LoadDomain();

		for (SceneScripts* sceneScripts : s_SceneScripts)
			sceneScripts->RecreateInstances();
#else
		ST_CORE_WARN("[ScriptEngine] ReloadAssembly is not implemented in this build version");
#endif
	}

	void ScriptEngine::ReloadAssetAssembly(const std::filesystem::path& assetPath)
	{
		// If it can't be loaded, ex: it is still being written, the classes that are already loaded are kept
		s_Data->m_Domain->LoadScriptAssembly(assetPath);
	}

	bool ScriptEngine::AddScriptAssembly(const std::filesystem::path& path)
	{
		s_Data->m_AddedAssemblies.push_back(path);
		return s_Data->m_Domain->LoadScriptAssembly(path) != nullptr;
	}

	MonoAssembly* ScriptEngine::GetScriptAssembly(const std::filesystem::path& path)
	{
		return s_Data->m_Domain->GetAssembly(path);
	}

	std::shared_ptr<ScriptDomain> ScriptEngine::GetDomain()
	{
		return s_Data ? s_Data->m_Domain : nullptr;
	}

	std::shared_ptr<ScriptClass> ScriptEngine::GetScriptClassByName(const std::string& className)
	{
		return s_Data->m_Domain->FindEntityClass(className);
	}

	std::shared_ptr<ScriptClass> ScriptEngine::GetClass(const std::string& namespaceName, const std::string& className)
	{
		return s_Data->m_Domain->FindClass(namespaceName, className);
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
		return s_Data->m_Domain->GetEntityBaseClass();
	}

	ScriptInstance* ScriptEngine::GetAttributeLookup()
	{
		return s_Data->m_Domain->GetAttributeLookup();
	}

	MonoImage* ScriptEngine::GetCoreAssemblyImage()
	{
		return s_Data->m_Domain->GetCoreImage();
	}

	MonoDomain* ScriptEngine::GetAppDomain()
	{
		return s_Data->m_Domain->GetMonoDomain();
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

	void ScriptEngine::OnSceneStop()
	{
		if (s_Data->m_DeferreAsemblyReload && !IsAnyScenePlaying())
		{
			s_Data->m_DeferreAsemblyReload = false;
			ReloadAssembly();
		}
	}

	std::vector<std::string>& ScriptEngine::GetScriptClassNames()
	{
		return s_Data->m_Domain->GetEntityClassNames();
	}


	MonoReflectionType* ScriptEngine::GetMonoReflectionTypeByName(std::string typeName)
	{
		MonoType* monoType = nullptr;
		for (MonoImage* image : { s_Data->m_Domain->GetCoreImage(), s_Data->m_Domain->GetClientImage() })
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
}
