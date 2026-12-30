#include "stpch.h"
#include "Stimpi/Scripting/ScriptDomain.h"

#include "Stimpi/Log.h"
#include "Stimpi/Scripting/MonoUtils.h"
#include "Stimpi/Scripting/ScriptClass.h"
#include "Stimpi/Scripting/ScriptGlue.h"
#include "Stimpi/Scripting/ScriptGlueTypes.h"
#include "Stimpi/Scripting/ScriptInstance.h"

#include "mono/metadata/assembly.h"
#include "mono/metadata/object.h"

namespace Stimpi
{
	ScriptDomain::ScriptDomain() = default;
	ScriptDomain::~ScriptDomain() = default;

	bool ScriptDomain::LoadCore(const std::filesystem::path& corePath, const std::filesystem::path& clientPath)
	{
		m_CoreAssembly = MonoUtils::LoadAssembly(corePath);
		if (m_CoreAssembly == nullptr)
			return false;

		m_EntityBaseClass = std::make_shared<ScriptClass>(s_CoreNamespace, "Entity", m_CoreAssembly);
		m_AttributeLookup = std::make_unique<ScriptInstance>(std::make_shared<ScriptClass>(s_CoreNamespace, s_AttributeLookup, m_CoreAssembly));
		ScriptGlue::RegisterComponents(GetCoreImage(), m_ComponentTypes);

		m_Assemblies[corePath] = m_CoreAssembly;
		AddEntityClasses(m_CoreAssembly);
		m_ClientAssembly = LoadScriptAssembly(clientPath);
		return true;
	}

	MonoAssembly* ScriptDomain::LoadScriptAssembly(const std::filesystem::path& path)
	{
		MonoAssembly* assembly = m_CoreAssembly ? MonoUtils::LoadAssembly(path) : nullptr;
		if (assembly == nullptr)
		{
			ST_CORE_ERROR("[ScriptDomain] Failed to load {}, its scripts are not available", path.string());
			return nullptr;
		}

		m_Assemblies[path] = assembly;
		AddEntityClasses(assembly);
		return assembly;
	}

	MonoAssembly* ScriptDomain::GetAssembly(const std::filesystem::path& path) const
	{
		auto it = m_Assemblies.find(path);
		return it != m_Assemblies.end() ? it->second : nullptr;
	}

	void ScriptDomain::AddEntityClasses(MonoAssembly* assembly)
	{
		for (MonoClass* monoClass : MonoUtils::GetDerivedClasses(assembly, m_EntityBaseClass->GetMonoClass()))
		{
			auto scriptClass = std::make_shared<ScriptClass>(monoClass);
			std::string fullName = scriptClass->GetFullName();

			if (m_EntityClasses.find(fullName) == m_EntityClasses.end())
				m_EntityClassNames.push_back(fullName);
			else
				ST_CORE_WARN("[ScriptDomain] Class {} is in more than one assembly, the last one is used", fullName);
			m_EntityClasses[fullName] = scriptClass;
		}
	}

	std::shared_ptr<ScriptClass> ScriptDomain::FindEntityClass(const std::string& fullName) const
	{
		auto it = m_EntityClasses.find(fullName);
		return it != m_EntityClasses.end() ? it->second : nullptr;
	}

	std::shared_ptr<ScriptClass> ScriptDomain::FindClass(const std::string& namespaceName, const std::string& className)
	{
		auto& scriptClass = m_OtherClasses[namespaceName + "." + className];
		for (MonoAssembly* assembly : { m_CoreAssembly, m_ClientAssembly })
		{
			if (scriptClass == nullptr && assembly)
			{
				if (MonoClass* monoClass = MonoUtils::FindClass(assembly, namespaceName, className))
					scriptClass = std::make_shared<ScriptClass>(monoClass);
			}
		}
		return scriptClass;
	}

	const ComponentFunctions* ScriptDomain::FindComponent(MonoType* type) const
	{
		auto it = m_ComponentTypes.find(type);
		return it != m_ComponentTypes.end() ? &it->second : nullptr;
	}

	MonoImage* ScriptDomain::GetCoreImage() const
	{
		return m_CoreAssembly ? mono_assembly_get_image(m_CoreAssembly) : nullptr;
	}

	MonoImage* ScriptDomain::GetClientImage() const
	{
		return m_ClientAssembly ? mono_assembly_get_image(m_ClientAssembly) : nullptr;
	}
}
