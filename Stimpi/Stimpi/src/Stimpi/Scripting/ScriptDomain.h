#pragma once

#include "Stimpi/Core/Core.h"
#include "Stimpi/Scene/Entity.h"
#include "Stimpi/Scripting/AppDomain.h"
#include "Stimpi/Scripting/MonoTypes.h"

#include <filesystem>
#include <map>
#include <memory>
#include <unordered_map>

namespace Stimpi
{
	class ScriptCatalog;
	class ScriptClass;
	class ScriptInstance;

	// Lets C# use a component by its type, ex: Entity.HasComponent<QuadComponent>()
	struct ComponentFunctions
	{
		bool (*m_Has)(Entity);
		void (*m_Add)(Entity);
		void (*m_Remove)(Entity);
	};
	using ComponentTypeMap = std::unordered_map<MonoType*, ComponentFunctions>;

	/**
	 * An app domain with the script assemblies, and everything that points into them. Assemblies other than core
	 * and client are loaded when one of their classes is used for the first time. Scripts are reloaded by
	 * destroying it and creating a new one. Each scene with scripts has its own, so that C# static variables start
	 * fresh in each scene. Without hot reload support (web, NoDomain) all scenes share one.
	 */
	class ST_API ScriptDomain
	{
	public:
		explicit ScriptDomain(const ScriptCatalog& catalog);
		~ScriptDomain();

		ScriptDomain(const ScriptDomain&) = delete;
		ScriptDomain& operator=(const ScriptDomain&) = delete;

		// Returns false if the core assembly is missing, there are no script classes then.
		bool LoadCore(const std::filesystem::path& corePath, const std::filesystem::path& clientPath);
		// Loads the assembly if it isn't loaded yet, the path has to be the same each time. Returns nullptr if it can't be loaded
		MonoAssembly* GetAssembly(const std::filesystem::path& path);
		// Also true if loading it failed
		bool UsesAssembly(const std::filesystem::path& path) const { return m_Assemblies.find(path) != m_Assemblies.end(); }
		bool FailedToLoad(const std::filesystem::path& path) const;
		// If loading it failed before, returns true and it is tried again on the next use
		bool RetryAssembly(const std::filesystem::path& path);
		// False if a class was loaded from another assembly than the one that is now in the catalog
		bool MatchesCatalog() const;

		// Class derived from Entity, by full name. Loads its assembly if needed
		std::shared_ptr<ScriptClass> FindEntityClass(const std::string& fullName);
		// Any class of the core or client assembly
		std::shared_ptr<ScriptClass> FindClass(const std::string& namespaceName, const std::string& className);

		ScriptClass& GetEntityBaseClass() { return *m_EntityBaseClass; }	// C# Stimpi.Entity
		ScriptInstance* GetAttributeLookup() { return m_AttributeLookup.get(); }	// Reads C# attributes
		const ComponentFunctions* FindComponent(MonoType* type) const;

		MonoDomain* GetMonoDomain() const { return m_AppDomain.Get(); }
		MonoImage* GetCoreImage() const;
		MonoImage* GetClientImage() const;

		// C# objects of this domain
		MonoReflectionType* GetReflectionType(MonoType* type) const;
		MonoReflectionType* FindReflectionType(std::string typeName) const;	// Of the core or client assembly
		MonoString* CreateString(const std::string& str) const;

	private:
		AppDomain m_AppDomain;	// First, to be unloaded after everything else is destroyed

		const ScriptCatalog& m_Catalog;
		MonoAssembly* m_CoreAssembly = nullptr;
		MonoAssembly* m_ClientAssembly = nullptr;
		std::map<std::filesystem::path, MonoAssembly*> m_Assemblies;

		std::shared_ptr<ScriptClass> m_EntityBaseClass;
		std::unordered_map<std::string, std::shared_ptr<ScriptClass>> m_EntityClasses;
		std::unordered_map<std::string, std::shared_ptr<ScriptClass>> m_OtherClasses;
		std::unique_ptr<ScriptInstance> m_AttributeLookup;
		ComponentTypeMap m_ComponentTypes;
	};
}
