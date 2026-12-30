#pragma once

#include "Stimpi/Core/Core.h"
#include "Stimpi/Core/Timestep.h"
#include "Stimpi/Scene/Entity.h"
#include "Stimpi/Scripting/MonoTypes.h"
#include "Stimpi/Scripting/ScriptClass.h"
#include "Stimpi/Scripting/ScriptInstance.h"
#include "Stimpi/Scripting/ScriptObject.h"

namespace Stimpi
{
	struct ClassIdentifier
	{
		std::string m_NamespaceName;
		std::string m_ClassName;

		ClassIdentifier(const std::string& namespaceName, const std::string& className)
			: m_NamespaceName(namespaceName), m_ClassName(className)
		{}
	};

	struct ClassLoadingDetails
	{
		std::vector<ClassIdentifier> m_ClassIdentifiers;

		ClassLoadingDetails(std::initializer_list<ClassIdentifier> list)
		{
			for (auto& item : list)
			{
				m_ClassIdentifiers.push_back(item);
			}
		}

		std::vector<ClassIdentifier>::iterator begin() { return m_ClassIdentifiers.begin(); }
		std::vector<ClassIdentifier>::iterator end() { return m_ClassIdentifiers.end(); }

		const std::vector<ClassIdentifier>::const_iterator begin() const { return m_ClassIdentifiers.begin(); }
		const std::vector<ClassIdentifier>::const_iterator end() const { return m_ClassIdentifiers.end(); }
	};

	struct AssetAssembly;

	class ST_API ScriptEngine
	{
	public:
		static void Init();
		static void Shutdown();

		static void LoadScripts();	// All script assemblies and their classes, in a new app domain
		static void LoadAssembly();
		static void LoadAssetAssemblies();
		static void UnloadAssembly();
		static void LoadClassesFromAssembly(MonoAssembly* assembly);
		static void LoadClassesFromAssetAssembly(AssetAssembly* assetAssembly);

		static void LoadCustomClassesFromCoreAssembly(const ClassLoadingDetails& classDetails);
		static void LoadCustomClassesFromClientAssembly(const ClassLoadingDetails& classDetails);

		static void ReloadAssembly();
		static void ReloadAssetAssembly(const std::filesystem::path& assetPath);
		static void MakeInstanceDataSnapshot();

		static bool HasScriptClass(const std::string& className);	// Not used
		static std::shared_ptr<ScriptClass> GetScriptClassByName(const std::string& className);
		static std::shared_ptr<ScriptClass> GetClassByName(const std::string& className);
		static std::shared_ptr<ScriptClass> GetClassByClassIdentifier(const ClassIdentifier& identifier);
		static std::unordered_map<std::string, std::shared_ptr<ScriptClass>> GetEntityClasses();	// Not used

		static std::shared_ptr<ScriptClass> GetScriptClassFromCoreAssembly(const std::string& className);

		static ScriptClass& GetEntityBaseClass();	// C# Stimpi.Entity
		static std::shared_ptr<ScriptInstance> GetAttributeLookup();

		static MonoImage* GetCoreAssemblyImage();
		static MonoDomain* GetAppDomain();

		static void CreateScriptInstances();
		static void ClearScriptInstances();
		// Scene state updates
		static void OnScenePlay();
		static void OnSceneUpdate(Timestep ts);
		static void OnSceneStop();

		// Sorting instances for custom Update() execution order
		static void InstanceUpdateOrderSorting();

		// Script component
		static std::shared_ptr<ScriptInstance> OnScriptComponentAdd(const std::string& className, Entity entity);
		static void OnScriptComponentRemove(Entity entity);

		// Instance functions
		static std::shared_ptr<ScriptInstance> CreateScriptInstance(const std::string& className, Entity entity);
		static std::shared_ptr<ScriptInstance> CreateScriptInstance(const std::string& className);
		static std::shared_ptr<ScriptInstance> GetScriptInstance(Entity entity);
		static MonoObject* GetManagedInstance(uint32_t entityID);
		static void RemoveEntityScriptInstance(uint32_t entityID);

		// Field functions
		static std::string GetFieldName(MonoClassField* field);	// Not used

		// UI Stuff
		static std::vector<std::string>& GetScriptClassNames();

		// Mono wrappers
		static MonoReflectionType* GetMonoReflectionTypeByName(std::string typeName);
		static MonoReflectionType* GetMonoReflectionType(MonoType* type);
		static MonoString* CreateMonoString(const std::string& str);
		static std::string GetStringFromMonoString(MonoString* monoString);
		// Returns nullptr if the file is missing or not a valid assembly
		static MonoAssembly* LoadMonoAssembly(const std::string& assemblyPath);
		// Name includes the namespace and class, for example "Stimpi.InternalCalls::Entity_Remove"
		static void AddInternalCall(const std::string& name, const void* function);

		// Debugging
		static uint64_t GetGCUsedSize();
		static uint64_t GetGCHeapSize();
		static void ForceGCCollect();
		static uint32_t GetGCHandleCount();

	private:
		static void InitMono();
		static void ShutdownMono();

		static void LoadCustomClassesFromAssembly(MonoAssembly* assembly, const ClassLoadingDetails& classDetails);
		static void LoadInternalClasses();

		static MonoClass* GetClassInAssembly(MonoAssembly* assembly, const char* namespaceName, const char* className);

		static std::filesystem::path GetCoreScriptPath();
		static std::filesystem::path GetClientScriptPath();

		static void CleanUpRemovedInstances();

		friend ScriptClass;
	};
}
