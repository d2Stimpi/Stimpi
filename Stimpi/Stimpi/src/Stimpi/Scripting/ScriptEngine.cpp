#include "stpch.h"
#include "Stimpi/Scripting/ScriptEngine.h"

#include "Stimpi/Log.h"
#include "Stimpi/Core/Event.h"
#include "Stimpi/Core/Time.h"
#include "Stimpi/Debug/Statistics.h"
#include "Stimpi/Utils/SystemUtils.h"
#include "Stimpi/Utils/FileWatcher.h"

#include "Stimpi/Scene/ResourceManager.h"
#include "Stimpi/Scene/Component.h"

#include "Stimpi/Scripting/GCHandle.h"
#include "Stimpi/Scripting/MonoUtils.h"
#include "Stimpi/Scripting/SceneScripts.h"
#include "Stimpi/Scripting/ScriptGlue.h"
#include "Stimpi/Scripting/ScriptGlueTypes.h"

#include "mono/jit/jit.h"
#include "mono/metadata/appdomain.h"
#include "mono/metadata/assembly.h"
#include "mono/metadata/attrdefs.h"
#include "mono/metadata/mono-gc.h"
#include "mono/metadata/mono-config.h"
#include "mono/metadata/class.h"
#include "mono/metadata/image.h"
#include "mono/metadata/loader.h"
#include "mono/metadata/metadata.h"
#include "mono/metadata/object.h"
#include "mono/metadata/reflection.h"
#include "mono/utils/mono-error.h"
#include "mono/utils/mono-publib.h"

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
	/**
	 * Data represents one "VisualScript" asset
	 * - only one Entity class is expected
	 */
	struct AssetAssembly
	{
		MonoAssembly* m_Assembly = nullptr;
		MonoImage* m_AssemblyImage = nullptr;

		std::string m_ScriptClassName;
		std::shared_ptr<ScriptClass> m_EntityClass;
	};

	struct ScriptEngineData
	{
		MonoDomain* m_RootDomain = nullptr;
		MonoDomain* m_AppDomain = nullptr;

		MonoAssembly* m_CoreAssembly = nullptr;
		MonoImage* m_CoreAssemblyImage = nullptr;

		MonoAssembly* m_ClientAssembly = nullptr;
		MonoImage* m_ClientAssemblyImage = nullptr;

		ScriptClass m_EntityClass; // Used for the Entity class;
		std::vector<std::string> m_ScriptClassNames;
		std::unordered_map<std::string, std::shared_ptr<ScriptClass>> m_EntityClasses;

		// Custom Non-Entity classes
		std::vector<std::string> m_ClassNames;
		std::unordered_map<std::string, std::shared_ptr<ScriptClass>> m_Classes;

		// "VisualScripting" asset scripts
		std::unordered_map<std::string, std::shared_ptr<AssetAssembly>> m_AssetAssemblies;

		// Added with AddScriptAssembly, by path
		std::map<std::filesystem::path, MonoAssembly*> m_AddedAssemblies;

		// Script paths
		std::filesystem::path m_CoreScirptPath;
		std::filesystem::path m_ClientScirptPath;
		std::filesystem::path m_AssetsScriptPath;

		FileWatchListener m_OnScriptUpdated;
		FileWatchListener m_OnAssetScriptsUpdated;	// Track script assets (generated from VisualScripting)
		bool m_DeferreAsemblyReload = false;	// Reload assembly if script change was detected and scene was running

		// CustomAttributes.cs class instance
		std::shared_ptr<ScriptInstance> m_AttributeLookup;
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
		LoadScripts();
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
		// Scenes can outlive Mono
		for (SceneScripts* sceneScripts : s_SceneScripts)
			sceneScripts->SaveAndDestroyInstances();
		s_Data->m_AttributeLookup.reset();

		ShutdownMono();

#if ST_SCRIPT_HOT_RELOAD
		FileWatcher::RemoveWatcher(s_Data->m_CoreScirptPath);
		FileWatcher::RemoveWatcher(s_Data->m_ClientScirptPath);
		FileWatcher::RemoveWatcher(s_Data->m_AssetsScriptPath);
#endif

		delete s_Data;
		s_Data = nullptr;
	}

	void ScriptEngine::LoadScripts()
	{
		LoadAssembly();

		// Nothing works without the core assembly, scripts stay unavailable until the next successful reload
		if (s_Data->m_CoreAssembly == nullptr)
		{
			ST_CORE_ERROR("[ScriptEngine] Failed to load {}, scripting is not available", s_CoreScriptName);
			return;
		}

		// Classes used by the engine itself, ex: to read field attributes
		LoadInternalClasses();
		s_Data->m_EntityClass = ScriptClass("Stimpi", "Entity", s_Data->m_CoreAssembly);
		ScriptGlue::RegisterComponents();

		MonoUtils::PrintAssemblyTypes(s_Data->m_CoreAssembly);
		LoadClassesFromAssembly(s_Data->m_CoreAssembly);

		if (s_Data->m_ClientAssembly)
		{
			MonoUtils::PrintAssemblyTypes(s_Data->m_ClientAssembly);
			LoadClassesFromAssembly(s_Data->m_ClientAssembly);
		}
		else
		{
			ST_CORE_ERROR("[ScriptEngine] Failed to load {}, its scripts are not available", s_ClientScriptName);
		}

		LoadAssetAssemblies();
		for (auto& item : s_Data->m_AddedAssemblies)
			LoadAddedAssembly(item.first);
	}

	bool ScriptEngine::AddScriptAssembly(const std::filesystem::path& path)
	{
		return LoadAddedAssembly(path);
	}

	bool ScriptEngine::LoadAddedAssembly(const std::filesystem::path& path)
	{
		MonoAssembly* assembly = s_Data->m_CoreAssembly ? LoadMonoAssembly(path.string()) : nullptr;
		s_Data->m_AddedAssemblies[path] = assembly;
		if (assembly == nullptr)
		{
			ST_CORE_ERROR("[ScriptEngine] Failed to load {}, its scripts are not available", path.string());
			return false;
		}

		LoadClassesFromAssembly(assembly);
		return true;
	}

	MonoAssembly* ScriptEngine::GetScriptAssembly(const std::filesystem::path& path)
	{
		auto it = s_Data->m_AddedAssemblies.find(path);
		return it != s_Data->m_AddedAssemblies.end() ? it->second : nullptr;
	}

	void ScriptEngine::LoadAssembly()
	{
		// Create an App Domain
#if ST_SCRIPT_HOT_RELOAD
		s_Data->m_AppDomain = mono_domain_create_appdomain("StimpiScriptRuntime", nullptr);
		mono_domain_set(s_Data->m_AppDomain, true);
#else
		s_Data->m_AppDomain = s_Data->m_RootDomain;
		ST_CORE_INFO("[ScriptEngine] This version of build does not support Hot Reload feature!");
#endif 
		s_Data->m_CoreAssembly = LoadMonoAssembly(GetCoreScriptPath().string());
		s_Data->m_CoreAssemblyImage = s_Data->m_CoreAssembly ? mono_assembly_get_image(s_Data->m_CoreAssembly) : nullptr;
		// Load Client Assembly
		s_Data->m_ClientAssembly = LoadMonoAssembly(GetClientScriptPath().string());
		s_Data->m_ClientAssemblyImage = s_Data->m_ClientAssembly ? mono_assembly_get_image(s_Data->m_ClientAssembly) : nullptr;
	}


	void ScriptEngine::LoadAssetAssemblies()
	{
		if (!std::filesystem::exists(s_Data->m_AssetsScriptPath))
			return;

		for (auto& directoryEntry : std::filesystem::directory_iterator(s_Data->m_AssetsScriptPath))
		{
			const auto& path = directoryEntry.path();
			if (path.extension() != ".dll")
				continue;

			auto relativePath = std::filesystem::relative(path, ResourceManager::GetAssetsPath());
			std::string filenameStr = relativePath.filename().string();
			auto assetAssembly = std::make_shared<AssetAssembly>();

			ST_CORE_INFO("Loading Asset script - {}", filenameStr);
			assetAssembly->m_Assembly = LoadMonoAssembly(path.string());
			if (assetAssembly->m_Assembly)
			{
				assetAssembly->m_AssemblyImage = mono_assembly_get_image(assetAssembly->m_Assembly);

				LoadClassesFromAssetAssembly(assetAssembly.get());
				s_Data->m_AssetAssemblies[filenameStr] = assetAssembly;
			}
			else
			{
				ST_CORE_ERROR("[ScriptEngine] Failed to load assembly {}, skipping.", filenameStr);
			}
		}
	}

	void ScriptEngine::UnloadAssembly()
	{
#if ST_SCRIPT_HOT_RELOAD
		if (s_Data->m_AppDomain != nullptr)
		{
			// These hold objects and classes of the domain
			s_Data->m_AttributeLookup.reset();
			s_Data->m_EntityClass = ScriptClass();

			mono_domain_set(s_Data->m_RootDomain, true);
			//mono_domain_unload(s_Data->m_AppDomain);

			mono_gc_collect(mono_gc_max_generation());
			mono_domain_finalize(s_Data->m_AppDomain, 2000);
			mono_gc_collect(mono_gc_max_generation());

			MonoException* exc = nullptr;
			mono_domain_try_unload(s_Data->m_AppDomain, (MonoObject**)&exc);

			if (exc) {
				ST_CORE_ERROR("Exception thrown when unloading domain");
			}

			// Clear internal data. TODO: handle multiple DLLs
			s_Data->m_AssetAssemblies.clear();
			s_Data->m_ScriptClassNames.clear();
			s_Data->m_EntityClasses.clear();
			s_Data->m_ClassNames.clear();
			s_Data->m_Classes.clear();
		}
#else
		ST_CORE_WARN("[ScriptEngine] UnloadAssembly is not implemented in this build version");
#endif
	}

	void ScriptEngine::ReloadAssembly()
	{
#if ST_SCRIPT_HOT_RELOAD
		for (SceneScripts* sceneScripts : s_SceneScripts)
			sceneScripts->SaveAndDestroyInstances();

		UnloadAssembly();
		LoadScripts();

		for (SceneScripts* sceneScripts : s_SceneScripts)
			sceneScripts->RecreateInstances();
#else
		ST_CORE_WARN("[ScriptEngine] ReloadAssembly is not implemented in this build version");
#endif
	}

	void ScriptEngine::ReloadAssetAssembly(const std::filesystem::path& assetPath)
	{
		auto relativePath = std::filesystem::relative(assetPath, ResourceManager::GetAssetsPath());
		std::string filenameStr = relativePath.filename().string();

		// It is loaded together with the core assembly later
		if (s_Data->m_CoreAssembly == nullptr)
			return;

		// Keep the current version if the new one can't be loaded, ex: it is still being written
		MonoAssembly* assembly = LoadMonoAssembly(assetPath.string());
		if (assembly == nullptr)
		{
			ST_CORE_ERROR("[ScriptEngine] Failed to load assembly {}, skipping.", filenameStr);
			return;
		}

		auto& assetAssembly = s_Data->m_AssetAssemblies[filenameStr];
		if (!assetAssembly) {
			assetAssembly = std::make_shared<AssetAssembly>();
		}
		assetAssembly->m_Assembly = assembly;
		assetAssembly->m_AssemblyImage = mono_assembly_get_image(assembly);

		LoadClassesFromAssetAssembly(assetAssembly.get());
	}

	void ScriptEngine::LoadClassesFromAssembly(MonoAssembly* assembly)
	{
		MonoImage* image = mono_assembly_get_image(assembly);
		const MonoTableInfo* typeDefinitionsTable = mono_image_get_table_info(image, MONO_TABLE_TYPEDEF);
		int32_t numTypes = mono_table_info_get_rows(typeDefinitionsTable);
		MonoClass* entityClass = GetClassInAssembly(s_Data->m_CoreAssembly, "Stimpi", "Entity"); //TODO: move this

		for (int32_t i = 0; i < numTypes; i++)
		{
			uint32_t cols[MONO_TYPEDEF_SIZE];
			mono_metadata_decode_row(typeDefinitionsTable, i, cols, MONO_TYPEDEF_SIZE);

			const char* nameSpace = mono_metadata_string_heap(image, cols[MONO_TYPEDEF_NAMESPACE]);
			const char* name = mono_metadata_string_heap(image, cols[MONO_TYPEDEF_NAME]);
			std::string fullName;
			if (strlen(nameSpace) == 0)
				fullName = name;
			else
				fullName = fmt::format("{}.{}", nameSpace, name);

			MonoClass* monoClass = GetClassInAssembly(assembly, nameSpace, name);
			if (entityClass == monoClass)
				continue;

			if (monoClass)
			{
				bool isEntity = mono_class_is_subclass_of(monoClass, entityClass, false);
				if (isEntity)
				{
					s_Data->m_ScriptClassNames.push_back(fullName);
					s_Data->m_EntityClasses[fullName] = std::make_shared<ScriptClass>(nameSpace, name, assembly);
				}
			}
		}
	}

	// TODO: rework this as it is more specialized for only loading single class
	void ScriptEngine::LoadClassesFromAssetAssembly(AssetAssembly* assetAssembly)
	{
		MonoImage* image = mono_assembly_get_image(assetAssembly->m_Assembly);
		const MonoTableInfo* typeDefinitionsTable = mono_image_get_table_info(image, MONO_TABLE_TYPEDEF);
		int32_t numTypes = mono_table_info_get_rows(typeDefinitionsTable);
		MonoClass* entityClass = GetClassInAssembly(s_Data->m_CoreAssembly, "Stimpi", "Entity"); //TODO: move this

		for (int32_t i = 0; i < numTypes; i++)
		{
			uint32_t cols[MONO_TYPEDEF_SIZE];
			mono_metadata_decode_row(typeDefinitionsTable, i, cols, MONO_TYPEDEF_SIZE);

			const char* nameSpace = mono_metadata_string_heap(image, cols[MONO_TYPEDEF_NAMESPACE]);
			const char* name = mono_metadata_string_heap(image, cols[MONO_TYPEDEF_NAME]);
			std::string fullName;
			if (strlen(nameSpace) == 0)
				fullName = name;
			else
				fullName = fmt::format("{}.{}", nameSpace, name);

			MonoClass* monoClass = GetClassInAssembly(assetAssembly->m_Assembly, nameSpace, name);
			if (entityClass == monoClass)
				continue;

			if (monoClass)
			{
				bool isEntity = mono_class_is_subclass_of(monoClass, entityClass, false);
				if (isEntity)
				{
					if (HasScriptClass(fullName))
					{
						ST_CORE_INFO("Class {} already exists in Scripts collection", fullName);
					}
					else
					{
						s_Data->m_ScriptClassNames.push_back(fullName);
					}
					assetAssembly->m_ScriptClassName = fullName;
					assetAssembly->m_EntityClass = std::make_shared<ScriptClass>(nameSpace, name, assetAssembly->m_Assembly);
					s_Data->m_EntityClasses[fullName] = assetAssembly->m_EntityClass;
				}
			}
		}
	}

	void ScriptEngine::LoadCustomClassesFromAssembly(MonoAssembly* assembly, const ClassLoadingDetails& classDetails)
	{
		if (assembly == nullptr)
			return;

		MonoImage* image = mono_assembly_get_image(assembly);
		const MonoTableInfo* typeDefinitionsTable = mono_image_get_table_info(image, MONO_TABLE_TYPEDEF);
		int32_t numTypes = mono_table_info_get_rows(typeDefinitionsTable);

		for (int32_t i = 0; i < numTypes; i++)
		{
			uint32_t cols[MONO_TYPEDEF_SIZE];
			mono_metadata_decode_row(typeDefinitionsTable, i, cols, MONO_TYPEDEF_SIZE);

			const char* nameSpace = mono_metadata_string_heap(image, cols[MONO_TYPEDEF_NAMESPACE]);
			const char* name = mono_metadata_string_heap(image, cols[MONO_TYPEDEF_NAME]);
			std::string fullName;
			if (strlen(nameSpace) == 0)
				fullName = name;
			else
				fullName = fmt::format("{}.{}", nameSpace, name);

			MonoClass* monoClass = GetClassInAssembly(assembly, nameSpace, name);
			if (monoClass)
			{
				for (auto& loadClass : classDetails)
				{
					if ((loadClass.m_NamespaceName == nameSpace) && (loadClass.m_ClassName == name))
					{
						if (s_Data->m_Classes.find(fullName) == s_Data->m_Classes.end())
						{
							s_Data->m_ClassNames.push_back(fullName);
							s_Data->m_Classes[fullName] = std::make_shared<ScriptClass>(nameSpace, name, assembly);
						}
					}
				}
			}
		}
	}

	void ScriptEngine::LoadInternalClasses()
	{
		ScriptEngine::LoadCustomClassesFromCoreAssembly({{ s_CoreNamespace, s_AttributeLookup }});
		auto scriptClass = ScriptEngine::GetClassByClassIdentifier({ s_CoreNamespace, s_AttributeLookup });
		s_Data->m_AttributeLookup = std::make_shared<ScriptInstance>(scriptClass);
	}

	void ScriptEngine::LoadCustomClassesFromCoreAssembly(const ClassLoadingDetails& classDetails)
	{
		LoadCustomClassesFromAssembly(s_Data->m_CoreAssembly, classDetails);
	}


	void ScriptEngine::LoadCustomClassesFromClientAssembly(const ClassLoadingDetails& classDetails)
	{
		LoadCustomClassesFromAssembly(s_Data->m_ClientAssembly, classDetails);
	}

	bool ScriptEngine::HasScriptClass(const std::string& className)
	{
		return s_Data->m_EntityClasses.find(className) != s_Data->m_EntityClasses.end();
	}

	std::shared_ptr<ScriptClass> ScriptEngine::GetScriptClassByName(const std::string& className)
	{
		if (s_Data->m_EntityClasses.find(className) != s_Data->m_EntityClasses.end())
		{
			return s_Data->m_EntityClasses.find(className)->second;
		}
		else
		{
			return nullptr;
		}
	}


	std::shared_ptr<Stimpi::ScriptClass> ScriptEngine::GetClassByName(const std::string& className)
	{
		if (s_Data->m_Classes.find(className) != s_Data->m_Classes.end())
		{
			return s_Data->m_Classes.find(className)->second;
		}
		else
		{
			return nullptr;
		}
	}

	std::shared_ptr<ScriptClass> ScriptEngine::GetClassByClassIdentifier(const ClassIdentifier& identifier)
	{
		std::string fullName = fmt::format("{}.{}", identifier.m_NamespaceName, identifier.m_ClassName);
		return GetClassByName(fullName);
	}

	std::unordered_map<std::string, std::shared_ptr<Stimpi::ScriptClass>> ScriptEngine::GetEntityClasses()
	{
		return s_Data->m_EntityClasses;
	}

	std::shared_ptr<Stimpi::ScriptClass> ScriptEngine::GetScriptClassFromCoreAssembly(const std::string& className)
	{
		return std::make_shared<ScriptClass>("Stimpi", className, s_Data->m_CoreAssembly);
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
		s_Data->m_AppDomain = nullptr;
		s_Data->m_RootDomain = nullptr;
	}

	MonoAssembly* ScriptEngine::LoadMonoAssembly(const std::string& assemblyPath)
	{
#ifdef ST_PLATFORM_WEB
		// The script DLLs are part of the .NET app (see StimpiWeb.csproj). Loading them from bytes would create
		// a second copy of their types, and aborts the runtime in AOT builds
		std::string assemblyName = std::filesystem::path(assemblyPath).stem().string();
		MonoImageOpenStatus loadStatus = MONO_IMAGE_OK;
		MonoAssemblyName* monoName = mono_assembly_name_new(assemblyName.c_str());
		MonoAssembly* loadedAssembly = mono_assembly_load(monoName, nullptr, &loadStatus);
		mono_assembly_name_free(monoName);

		if (loadedAssembly == nullptr)
			ST_CORE_ERROR("Failed to load script assembly {}, is it referenced in StimpiWeb.csproj?", assemblyName);

		return loadedAssembly;
#else
		uint32_t fileSize = 0;
		std::unique_ptr<char[]> fileData(FileSystem::ReadBytes(assemblyPath, &fileSize));
		if (fileData == nullptr)
			return nullptr;

		// NOTE: We can't use this image for anything other than loading the assembly because this image doesn't have a reference to the assembly
		MonoImageOpenStatus status;
		MonoImage* image = mono_image_open_from_data_full(fileData.get(), fileSize, 1, &status, 0);

		if (image == nullptr || status != MONO_IMAGE_OK)
		{
			const char* errorMessage = mono_image_strerror(status);
			ST_CORE_ERROR("Failed to load script assembly {}: {}", assemblyPath, errorMessage);
			return nullptr;
		}

		MonoAssembly* assembly = mono_assembly_load_from_full(image, assemblyPath.c_str(), &status, 0);
		mono_image_close(image);

		return assembly;
#endif
	}	

	MonoClass* ScriptEngine::GetClassInAssembly(MonoAssembly* assembly, const char* namespaceName, const char* className)
	{
		MonoImage* image = mono_assembly_get_image(assembly);
		MonoClass* klass = mono_class_from_name(image, namespaceName, className);

		if (klass == nullptr)
		{
			ST_CORE_WARN("GetClassInAssembly error loading class {}.{}", namespaceName, className);
			return nullptr;
		}

		return klass;
	}

	std::filesystem::path ScriptEngine::GetCoreScriptPath()
	{
		return ResourceManager::GetScriptsPath() / s_CoreScriptName;
	}

	std::filesystem::path ScriptEngine::GetClientScriptPath()
	{
		return ResourceManager::GetScriptsPath() / s_ClientScriptName;
	}

	ScriptClass& ScriptEngine::GetEntityBaseClass()
	{
		return s_Data->m_EntityClass;
	}

	std::shared_ptr<ScriptInstance> ScriptEngine::GetAttributeLookup()
	{
		return s_Data->m_AttributeLookup;
	}

	MonoImage* ScriptEngine::GetCoreAssemblyImage()
	{
		return s_Data->m_CoreAssemblyImage;
	}

	MonoDomain* ScriptEngine::GetAppDomain()
	{
		return s_Data->m_AppDomain;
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

	std::shared_ptr<ScriptInstance> ScriptEngine::CreateScriptInstance(const std::string& className)
	{
		auto scriptClass = GetScriptClassByName(className);
		if (scriptClass == nullptr)
			return nullptr;

		return std::make_shared<ScriptInstance>(scriptClass);
	}

	std::string ScriptEngine::GetFieldName(MonoClassField* field)
	{
		return mono_field_get_name(field);
	}

	std::vector<std::string>& ScriptEngine::GetScriptClassNames()
	{
		return s_Data->m_ScriptClassNames;
	}


	MonoReflectionType* ScriptEngine::GetMonoReflectionTypeByName(std::string typeName)
	{
		MonoType* monoType = mono_reflection_type_from_name(typeName.data(), ScriptEngine::GetCoreAssemblyImage());
		if (monoType == nullptr)
			monoType = mono_reflection_type_from_name(typeName.data(), s_Data->m_ClientAssemblyImage);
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
