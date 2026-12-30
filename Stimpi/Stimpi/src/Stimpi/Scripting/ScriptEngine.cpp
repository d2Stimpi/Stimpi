#include "stpch.h"
#include "Stimpi/Scripting/ScriptEngine.h"

#include "Stimpi/Log.h"
#include "Stimpi/Core/Event.h"
#include "Stimpi/Core/Time.h"
#include "Stimpi/Debug/Statistics.h"
#include "Stimpi/Utils/SystemUtils.h"
#include "Stimpi/Utils/FileWatcher.h"

#include "Stimpi/Scene/ResourceManager.h"
#include "Stimpi/Scene/SceneManager.h"
#include "Stimpi/Scene/Component.h"

#include "Stimpi/Scripting/MonoUtils.h"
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

		// Scene data - Class Instances per entity
		std::shared_ptr<Scene> m_Scene;
		std::unordered_map<uint32_t, std::shared_ptr<ScriptInstance>> m_EntityInstances;
		std::vector<uint32_t> m_EntitiesToRemove;

		// Ordered set of Entity Instances
		// TODO: properly organize Instances by ScriptOrder value
		// - temp workaround: Only types that define attribute ScriptOrder will end up in priority set
		std::unordered_map<uint32_t, std::shared_ptr<ScriptInstance>> m_UnorderedEntityInstances;
		std::vector<std::shared_ptr<ScriptInstance>> m_PriorityEntityInstances;

		// Custom Non-Entity classes
		std::vector<std::string> m_ClassNames;
		std::unordered_map<std::string, std::shared_ptr<ScriptClass>> m_Classes;

		// "VisualScripting" asset scripts
		std::unordered_map<std::string, std::shared_ptr<AssetAssembly>> m_AssetAssemblies;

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
	static std::string s_CoreScriptName = "Stimpi-ScriptCore.dll";

	static std::string s_ClientScriptName = "Sandbox-Script.dll";


	void ScriptEngine::Init()
	{
		s_Data = new ScriptEngineData;
		s_Data->m_Scene = SceneManager::Instance()->GetActiveSceneRef();

		OnSceneChangedListener onScneeChanged = [&]() {
			// TODO: This cant be here because the scene is already deserialized at this point
			// and some script instances are created.
			s_Data->m_Scene = SceneManager::Instance()->GetActiveSceneRef();
		};

		OnScenePreloadListener onScenePreload = [&](std::shared_ptr<Scene> scene) {
			// TODO: use scene ptr when handling multiple scene implementation
			ScriptEngine::ClearScriptInstances();	// For current one-scene implementation
		};

		SceneManager::Instance()->RegisterOnSceneChangeListener(onScneeChanged);
		SceneManager::Instance()->RegisterOnScenePreCreateListener(onScenePreload);

		// Note: full absolute path required for file watcher
		s_Data->m_CoreScirptPath = std::filesystem::absolute(ResourceManager::GetScriptsPath()) / s_CoreScriptName;
		s_Data->m_ClientScirptPath = std::filesystem::absolute(ResourceManager::GetScriptsPath()) / s_ClientScriptName;
		s_Data->m_AssetsScriptPath = std::filesystem::absolute(ResourceManager::GetAssetsPath()) / "scripts";

		// Reserve space
		s_Data->m_PriorityEntityInstances.reserve(64);

		InitMono();
		LoadAssembly();

		LoadAssetAssemblies();

		MonoUtils::PrintAssemblyTypes(s_Data->m_CoreAssembly);
		MonoUtils::PrintAssemblyTypes(s_Data->m_ClientAssembly);
		LoadClassesFromAssembly(s_Data->m_CoreAssembly);
		LoadClassesFromAssembly(s_Data->m_ClientAssembly);

		/**
		 * Load classes that are used internally for retrieving data from C#,
		 * such as field Attributes.
		 */
		LoadInternalClasses();

		s_Data->m_EntityClass = ScriptClass("Stimpi", "Entity", s_Data->m_CoreAssembly);

		ScriptGlue::RegisterFucntions();
		ScriptGlue::RegisterComponents();
		ScriptSeriaizer::RegisterSirializableTypes();

		// Register Hot reload watcher
		s_Data->m_OnScriptUpdated = [](SystemShellEvent* event)
		{
			ST_CORE_INFO("ScriptEngine - sh event {}", (int)event->GetType());
			if (s_Data->m_Scene->GetRuntimeState() == RuntimeState::STOPPED)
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
		ShutdownMono();

#if ST_SCRIPT_HOT_RELOAD
		FileWatcher::RemoveWatcher(s_Data->m_CoreScirptPath);
		FileWatcher::RemoveWatcher(s_Data->m_ClientScirptPath);
		FileWatcher::RemoveWatcher(s_Data->m_AssetsScriptPath);
#endif

		delete s_Data;
		s_Data = nullptr;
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
		s_Data->m_CoreAssemblyImage = mono_assembly_get_image(s_Data->m_CoreAssembly);
		// Load Client Assembly
		s_Data->m_ClientAssembly = LoadMonoAssembly(GetClientScriptPath().string());
		s_Data->m_ClientAssemblyImage = mono_assembly_get_image(s_Data->m_ClientAssembly);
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
		// TODO: manage all .dll files in a folder
		MakeInstanceDataSnapshot();

		UnloadAssembly();
		LoadAssembly();

		MonoUtils::PrintAssemblyTypes(s_Data->m_CoreAssembly);
		MonoUtils::PrintAssemblyTypes(s_Data->m_ClientAssembly);
		LoadClassesFromAssembly(s_Data->m_CoreAssembly);
		LoadClassesFromAssembly(s_Data->m_ClientAssembly);

		LoadInternalClasses();
		LoadAssetAssemblies();

		// Recreate base Entity ScpritClass because CoreAssembly changed
		s_Data->m_EntityClass = ScriptClass("Stimpi", "Entity", s_Data->m_CoreAssembly);

		ScriptGlue::RegisterFucntions();
		ScriptGlue::RegisterComponents();

		CreateScriptInstances();
#else
		ST_CORE_WARN("[ScriptEngine] ReloadAssembly is not implemented in this build version");
#endif
	}

	void ScriptEngine::ReloadAssetAssembly(const std::filesystem::path& assetPath)
	{
		auto relativePath = std::filesystem::relative(assetPath, ResourceManager::GetAssetsPath());
		std::string filenameStr = relativePath.filename().string();
		auto& assetAssembly = s_Data->m_AssetAssemblies[filenameStr];
		
		if (!assetAssembly) {
			assetAssembly = std::make_shared<AssetAssembly>();
		}
		assetAssembly->m_Assembly = LoadMonoAssembly(assetPath.string());
		assetAssembly->m_AssemblyImage = mono_assembly_get_image(assetAssembly->m_Assembly);

		LoadClassesFromAssetAssembly(assetAssembly.get());
	}

	void ScriptEngine::MakeInstanceDataSnapshot()
	{
		//TODO: visit all scenes and save data
		if (s_Data->m_Scene)
		{
			for (auto& entity : s_Data->m_Scene->m_Entities)
			{
				if (entity.HasComponent<ScriptComponent>())
				{
					auto& scriptComponent = entity.GetComponent<ScriptComponent>();
					scriptComponent.MakeFieldDataSnapshot();
				}
			}
		}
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
		char* fileData = FileSystem::ReadBytes(assemblyPath, &fileSize);

		// NOTE: We can't use this image for anything other than loading the assembly because this image doesn't have a reference to the assembly
		MonoImageOpenStatus status;
		MonoImage* image = mono_image_open_from_data_full(fileData, fileSize, 1, &status, 0);

		if (status != MONO_IMAGE_OK)
		{
			const char* errorMessage = mono_image_strerror(status);
			ST_CORE_ERROR("LoadCSharpAssembly error: {}", errorMessage);
			return nullptr;
		}

		MonoAssembly* assembly = mono_assembly_load_from_full(image, assemblyPath.c_str(), &status, 0);
		mono_image_close(image);

		// Don't forget to free the file data
		delete[] fileData;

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

	MonoObject* ScriptEngine::InstantiateClass(MonoClass* monoClass)
	{
		MonoObject* instance = mono_object_new(s_Data->m_AppDomain, monoClass);
		if (instance == nullptr)
			ST_CORE_ERROR("[ScriptClass] Error instantiating class instance");

		ScopedGCHandle handle(instance);
		// Call parameterless constructor
		mono_runtime_object_init(instance);

		return instance;
	}

	std::filesystem::path ScriptEngine::GetCoreScriptPath()
	{
		return ResourceManager::GetScriptsPath() / s_CoreScriptName;
	}

	std::filesystem::path ScriptEngine::GetClientScriptPath()
	{
		return ResourceManager::GetScriptsPath() / s_ClientScriptName;
	}

	/**
	 * Remove all script instances marked for removal after Update step
	 * NOTE: C# destroy entity marks entities for deferred removal,
	 *	  so we can safely assume all Instances are in Unordered list
	 */
	void ScriptEngine::CleanUpRemovedInstances()
	{
		if (!s_Data->m_EntitiesToRemove.empty())
		{
			for (auto entity : s_Data->m_EntitiesToRemove)
			{
				s_Data->m_UnorderedEntityInstances.erase(entity);
				s_Data->m_Scene->RemoveEntity((entt::entity)entity);
			}
		}

		s_Data->m_EntitiesToRemove.clear();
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

	/*
	*  Called when reloading assembly
	*/
	void ScriptEngine::CreateScriptInstances()
	{
		s_Data->m_EntityInstances.clear();

		auto& entities = s_Data->m_Scene->m_Entities;
		for (Entity entity : entities)
		{
			if (entity.HasComponent<ScriptComponent>())
			{
				auto& scriptComponent = entity.GetComponent<ScriptComponent>();
				auto scriptInstance = CreateScriptInstance(scriptComponent.m_ScriptName, entity);
				scriptComponent.m_ScriptInstance = scriptInstance;
				// Reload and populate script instance field data
				scriptComponent.RestoreFiledData();
			}
		}
	}

	void ScriptEngine::ClearScriptInstances()
	{
		s_Data->m_EntityInstances.clear();
	}

	void ScriptEngine::OnScenePlay()
	{
		// Perform ordering before any other Script invocations
		InstanceUpdateOrderSorting();

		for (auto& element : s_Data->m_EntityInstances)
		{
			auto& instance = element.second;
			instance->InvokeOnCreate();
		}
	}

	void ScriptEngine::OnSceneUpdate(Timestep ts)
	{
		Clock::Begin();

		// New, somewhat ordered invocation
		for (auto& instance : s_Data->m_PriorityEntityInstances)
		{
			instance->InvokeOnUpdate(ts);
		}
		for (auto& element : s_Data->m_UnorderedEntityInstances)
		{
			auto& instance = element.second;
			instance->InvokeOnUpdate(ts);
		}

		CleanUpRemovedInstances();

		Statistics::SetScriptingTime(Clock::Stop());
	}

	void ScriptEngine::OnSceneStop()
	{
		s_Data->m_EntityInstances.clear();
		if (s_Data->m_DeferreAsemblyReload)
		{
			// TODO: avoid reloading assembly
			ReloadAssembly();
			s_Data->m_DeferreAsemblyReload = false;
		}

		// Clear other Instance collections
		s_Data->m_UnorderedEntityInstances.clear();
		s_Data->m_PriorityEntityInstances.clear();
	}


	void ScriptEngine::InstanceUpdateOrderSorting()
	{
		// TODO: FIXME: Configurable ordering by cy Class types
		for (auto& item : s_Data->m_EntityInstances)
		{
			auto entity = item.first;
			auto& instance = item.second;
			uint32_t order;
			if (instance->GetScriptOrderAttributeValue(&order))
			{
				ST_CORE_INFO("Instace of {} with ScriptOrder {}", instance->GetScriptClass()->GetFullName(), order);
				s_Data->m_PriorityEntityInstances.emplace_back(instance);
			}
			else
			{
				s_Data->m_UnorderedEntityInstances[entity] = instance;
			}
		}
	}

	std::shared_ptr<ScriptInstance> ScriptEngine::OnScriptComponentAdd(const std::string& className, Entity entity)
	{
		// Remove previously used entry on the same entity
		OnScriptComponentRemove(entity);

		auto classInstance = CreateScriptInstance(className, entity);

		return classInstance;
	}

	void ScriptEngine::OnScriptComponentRemove(Entity entity)
	{
		if (s_Data->m_EntityInstances.find(entity) != s_Data->m_EntityInstances.end())
		{
			s_Data->m_EntityInstances.erase(entity);
		}

		// Check Instances created form C# scripts in runtime
		if (s_Data->m_UnorderedEntityInstances.find(entity) != s_Data->m_UnorderedEntityInstances.end())
		{
			s_Data->m_UnorderedEntityInstances.erase(entity);
		}
	}

	std::shared_ptr<ScriptInstance> ScriptEngine::CreateScriptInstance(const std::string& className, Entity entity)
	{
		auto scriptClass = GetScriptClassByName(className);
		if (scriptClass == nullptr)
		{
			ST_CORE_ERROR("CreateScriptInstance failed, invalid className: {}", className);
			return nullptr;
		}

		auto classInstance = std::make_shared<ScriptInstance>(scriptClass, entity);
		if (s_Data->m_Scene)
		{
			// When Scene is STOPPED we are using main m_EntityInstances collection set
			if (s_Data->m_Scene->GetRuntimeState() == RuntimeState::STOPPED)
			{
				if (classInstance)
					s_Data->m_EntityInstances[entity] = classInstance;
			}

			// When in running mode, invoke onCreate on the new instance
			// Temp: Also add instances to m_UnorderedEntityInstances set
			if (s_Data->m_Scene->GetRuntimeState() != RuntimeState::STOPPED)
			{
				if (classInstance)
					s_Data->m_UnorderedEntityInstances[entity] = classInstance;

				classInstance->InvokeOnCreate();
			}
		}
		else
		{
			// We are here when the Scene is under deserialization (loaded)
			if (classInstance)
				s_Data->m_EntityInstances[entity] = classInstance;
		}

		return classInstance;
	}


	std::shared_ptr<ScriptInstance> ScriptEngine::CreateScriptInstance(const std::string& className)
	{
		auto scriptClass = GetScriptClassByName(className);
		if (scriptClass == nullptr)
			return nullptr;

		return std::make_shared<ScriptInstance>(scriptClass);
	}

	std::shared_ptr<Stimpi::ScriptInstance> ScriptEngine::GetScriptInstance(Entity entity)
	{
		if (s_Data->m_EntityInstances.find(entity) != s_Data->m_EntityInstances.end())
		{
			return s_Data->m_EntityInstances.at(entity);
		}
		else
		{
			if (s_Data->m_UnorderedEntityInstances.find(entity) != s_Data->m_UnorderedEntityInstances.end())
			{
				return s_Data->m_UnorderedEntityInstances.at(entity);
			}
		}
		return nullptr;
	}

	MonoObject* ScriptEngine::GetManagedInstance(uint32_t entityID)
	{
		if (s_Data->m_EntityInstances.find(entityID) != s_Data->m_EntityInstances.end())
		{
			auto& instance = s_Data->m_EntityInstances.at(entityID);
			return instance->GetMonoInstance();
		}
		else
		{
			if (s_Data->m_UnorderedEntityInstances.find(entityID) != s_Data->m_UnorderedEntityInstances.end())
			{
				auto& instance = s_Data->m_UnorderedEntityInstances.at(entityID);
				return instance->GetMonoInstance();
			}
		}
		return nullptr;
	}

	// Only called when Scene is not in STOPPED state (from C#)
	void ScriptEngine::RemoveEntityScriptInstance(uint32_t entityID)
	{
		if (s_Data->m_UnorderedEntityInstances.find(entityID) != s_Data->m_UnorderedEntityInstances.end())
		{
			s_Data->m_EntitiesToRemove.push_back(entityID);
		}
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
		if (monoString == nullptr)
			return "";

		char* cStr = mono_string_to_utf8(monoString);
		std::string str = cStr;
		mono_free(cStr);
		return str;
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
		return MonoUtils::GetGCHandleCount();
	}
}
