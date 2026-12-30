#pragma once

#include "Stimpi/Core/Core.h"
#include "Stimpi/Scene/Entity.h"
#include "Stimpi/Scripting/MonoTypes.h"
#include "Stimpi/Scripting/ScriptClass.h"
#include "Stimpi/Scripting/ScriptInstance.h"
#include "Stimpi/Scripting/ScriptObject.h"

#include <filesystem>

namespace Stimpi
{
	class SceneScripts;
	class ScriptDomain;

	class ST_API ScriptEngine
	{
	public:
		static void Init();
		static void Shutdown();

		// Replaces the domain with a new one, and recreates the script instances of all scenes
		static void ReloadAssembly();
		// Call when a DLL in the assets was changed, added or removed. The domain is only replaced if it uses the DLL
		static void ReloadAssetAssembly(const std::filesystem::path& assetPath);
		// Adds an assembly with Entity scripts that is not part of the project. It is loaded again on each reload
		static bool AddScriptAssembly(const std::filesystem::path& path);
		static MonoAssembly* GetScriptAssembly(const std::filesystem::path& path);	// Loads it if needed

		static std::shared_ptr<ScriptDomain> GetDomain();	// nullptr after Shutdown

		// The following functions use the current domain
		static std::shared_ptr<ScriptClass> GetScriptClassByName(const std::string& className);	// Entity classes, by full name
		static std::shared_ptr<ScriptClass> GetClass(const std::string& namespaceName, const std::string& className);	// Any core or client class
		static ScriptClass& GetEntityBaseClass();	// C# Stimpi.Entity
		static ScriptInstance* GetAttributeLookup();
		static MonoImage* GetCoreAssemblyImage();
		static MonoDomain* GetAppDomain();

		// Reloads the scripts if they changed while a scene was playing. Called when a scene stops, and each
		// frame, because a playing scene can also be closed without stopping it
		static void ApplyPendingReload();

		// Called by SceneScripts, instances of all scenes are created again on a reload
		static void AddSceneScripts(SceneScripts* sceneScripts);
		static void RemoveSceneScripts(SceneScripts* sceneScripts);

		// UI Stuff
		static std::vector<std::string>& GetScriptClassNames();

		// Mono wrappers
		static MonoReflectionType* GetMonoReflectionTypeByName(std::string typeName);
		static MonoReflectionType* GetMonoReflectionType(MonoType* type);
		static MonoString* CreateMonoString(const std::string& str);
		static std::string GetStringFromMonoString(MonoString* monoString);
		// Name includes the namespace and class, for example "Stimpi.InternalCalls::Entity_Remove"
		static void AddInternalCall(const std::string& name, const void* function);

		// Debugging
		static uint64_t GetGCUsedSize();
		static uint64_t GetGCHeapSize();
		static void ForceGCCollect();
		static uint32_t GetGCHandleCount();

	private:
		static bool IsAnyScenePlaying();

		static void InitMono();
		static void ShutdownMono();

		static void BuildCatalog();
		static void LoadDomain();
		static void UnloadDomain();
		static void ReplaceDomain();
	};
}
