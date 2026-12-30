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

		// Loads the scripts of all scenes again. Keeps the loaded ones if the core or client DLL can't be read
		// Waits while a scene is playing. Returns false if reading them failed
		static bool ReloadAssembly();
		// Call when a DLL in the assets was changed, added or removed. Reloads only the scenes that use it
		static bool ReloadAssetAssembly(const std::filesystem::path& assetPath);
		// Adds an assembly with Entity scripts that is not part of the project. It is loaded again on each reload
		static bool AddScriptAssembly(const std::filesystem::path& path);
		static bool HasScriptClass(const std::string& className);	// Entity classes, by full name

		// A new domain for a scene, see SceneScripts. nullptr after Shutdown
		static std::shared_ptr<ScriptDomain> CreateDomain();
		// For scripts that don't belong to a scene, ex: editor tools. Use it with a ScriptScope
		static std::shared_ptr<ScriptDomain> GetToolDomain();

		// The following functions, and the Mono wrappers below, use the domain of the current ScriptScope
		static MonoAssembly* GetScriptAssembly(const std::filesystem::path& path);	// Loads it if needed
		static std::shared_ptr<ScriptClass> GetClass(const std::string& namespaceName, const std::string& className);	// Any core or client class
		static ScriptClass& GetEntityBaseClass();	// C# Stimpi.Entity
		static ScriptInstance* GetAttributeLookup();
		static MonoImage* GetCoreAssemblyImage();
		static MonoDomain* GetAppDomain();

		// Called by the file watcher. ApplyPendingReload reloads the file when it hasn't changed for a moment
		static void OnScriptFileChanged(const std::filesystem::path& path);
		// Reloads the scripts if they changed, also while a scene was playing. Called when a scene stops, and each
		// frame, because a playing scene can also be closed without stopping it
		static void ApplyPendingReload();

		// Called by SceneScripts, to reload the scripts of all scenes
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
		static uint32_t GetAppDomainCount();

	private:
		static bool IsAnyScenePlaying();

		static void InitMono();
		static void ShutdownMono();

		static bool BuildCatalog();
		static void RetryReload(const std::filesystem::path& path);	// Gives up after a few failed reloads
	};
}
