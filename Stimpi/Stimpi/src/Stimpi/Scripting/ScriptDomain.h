#pragma once

#include "Stimpi/Core/Core.h"
#include "Stimpi/Scene/Entity.h"
#include "Stimpi/Scripting/AppDomain.h"
#include "Stimpi/Scripting/MonoTypes.h"

#include <filesystem>

namespace Stimpi
{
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
	 * An app domain with the script assemblies, and everything that points into them. Scripts are reloaded by
	 * destroying it and creating a new one. Shared by the scenes, each one keeps it alive while it has instances.
	 */
	class ScriptDomain
	{
	public:
		ScriptDomain();
		~ScriptDomain();

		ScriptDomain(const ScriptDomain&) = delete;
		ScriptDomain& operator=(const ScriptDomain&) = delete;

		// Not part of the constructor, because loading uses the current domain of ScriptEngine.
		// Returns false if the core assembly is missing, there are no script classes then.
		bool LoadCore(const std::filesystem::path& corePath, const std::filesystem::path& clientPath);
		// Adds the Entity classes of the assembly. Returns nullptr if it can't be loaded
		MonoAssembly* LoadScriptAssembly(const std::filesystem::path& path);
		MonoAssembly* GetAssembly(const std::filesystem::path& path) const;

		// Classes derived from Entity, by full name
		std::shared_ptr<ScriptClass> FindEntityClass(const std::string& fullName) const;
		std::vector<std::string>& GetEntityClassNames() { return m_EntityClassNames; }
		// Any class of the core or client assembly
		std::shared_ptr<ScriptClass> FindClass(const std::string& namespaceName, const std::string& className);

		ScriptClass& GetEntityBaseClass() { return *m_EntityBaseClass; }	// C# Stimpi.Entity
		ScriptInstance* GetAttributeLookup() { return m_AttributeLookup.get(); }	// Reads C# attributes
		const ComponentFunctions* FindComponent(MonoType* type) const;

		MonoDomain* GetMonoDomain() const { return m_AppDomain.Get(); }
		MonoImage* GetCoreImage() const;
		MonoImage* GetClientImage() const;

	private:
		void AddEntityClasses(MonoAssembly* assembly);

	private:
		AppDomain m_AppDomain;	// First, to be unloaded after everything else is destroyed

		MonoAssembly* m_CoreAssembly = nullptr;
		MonoAssembly* m_ClientAssembly = nullptr;
		std::map<std::filesystem::path, MonoAssembly*> m_Assemblies;

		std::shared_ptr<ScriptClass> m_EntityBaseClass;
		std::vector<std::string> m_EntityClassNames;
		std::unordered_map<std::string, std::shared_ptr<ScriptClass>> m_EntityClasses;
		std::unordered_map<std::string, std::shared_ptr<ScriptClass>> m_OtherClasses;
		std::unique_ptr<ScriptInstance> m_AttributeLookup;
		ComponentTypeMap m_ComponentTypes;
	};
}
