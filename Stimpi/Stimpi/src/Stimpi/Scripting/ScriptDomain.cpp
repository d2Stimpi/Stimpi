#include "stpch.h"
#include "Stimpi/Scripting/ScriptDomain.h"

#include "Stimpi/Log.h"
#include "Stimpi/Scripting/MonoUtils.h"
#include "Stimpi/Scripting/ScriptCatalog.h"
#include "Stimpi/Scripting/ScriptClass.h"
#include "Stimpi/Scripting/ScriptGlue.h"
#include "Stimpi/Scripting/ScriptGlueTypes.h"
#include "Stimpi/Scripting/ScriptInstance.h"

#include "mono/metadata/assembly.h"
#include "mono/metadata/class.h"
#include "mono/metadata/object.h"
#include "mono/metadata/reflection.h"

namespace Stimpi
{
	ScriptDomain::ScriptDomain(const ScriptCatalog& catalog)
		: m_Catalog(catalog)
	{
	}

	ScriptDomain::~ScriptDomain() = default;

	bool ScriptDomain::LoadCore(const std::filesystem::path& corePath)
	{
		AppDomainScope scope(GetMonoDomain());

		m_CoreAssembly = MonoUtils::LoadAssembly(corePath);
		if (m_CoreAssembly == nullptr)
			return false;

		m_EntityBaseClass = std::make_shared<ScriptClass>(s_CoreNamespace, "Entity", m_CoreAssembly);
		m_AttributeLookup = std::make_unique<ScriptInstance>(std::make_shared<ScriptClass>(s_CoreNamespace, s_AttributeLookup, m_CoreAssembly));
		ScriptGlue::RegisterComponents(GetCoreImage(), m_ComponentTypes);

		m_Assemblies[corePath] = m_CoreAssembly;
		return true;
	}

	MonoAssembly* ScriptDomain::GetAssembly(const std::filesystem::path& path)
	{
		auto it = m_Assemblies.find(path);
		if (it != m_Assemblies.end())
			return it->second;

		AppDomainScope scope(GetMonoDomain());

		// Also remember a failure, to not try again each time a class is looked up
		MonoAssembly* assembly = m_CoreAssembly ? MonoUtils::LoadAssembly(path) : nullptr;
		if (assembly == nullptr)
			ST_CORE_ERROR("[ScriptDomain] Failed to load {}, its scripts are not available", path.string());

		m_Assemblies[path] = assembly;
		return assembly;
	}

	bool ScriptDomain::FailedToLoad(const std::filesystem::path& path) const
	{
		auto it = m_Assemblies.find(path);
		return it != m_Assemblies.end() && it->second == nullptr;
	}

	bool ScriptDomain::RetryAssembly(const std::filesystem::path& path)
	{
		if (!FailedToLoad(path))
			return false;

		m_Assemblies.erase(path);
		return true;
	}

	bool ScriptDomain::MatchesCatalog() const
	{
		for (auto& [fullName, scriptClass] : m_EntityClasses)
		{
			const std::filesystem::path* path = m_Catalog.FindAssembly(fullName);
			auto it = path ? m_Assemblies.find(*path) : m_Assemblies.end();
			if (it == m_Assemblies.end() || it->second == nullptr)
				return false;
			if (mono_assembly_get_image(it->second) != mono_class_get_image(scriptClass->GetMonoClass()))
				return false;
		}
		return true;
	}

	std::shared_ptr<ScriptClass> ScriptDomain::FindEntityClass(const std::string& fullName)
	{
		auto it = m_EntityClasses.find(fullName);
		if (it != m_EntityClasses.end())
			return it->second;

		const std::filesystem::path* path = m_Catalog.FindAssembly(fullName);
		MonoAssembly* assembly = path ? GetAssembly(*path) : nullptr;
		if (assembly == nullptr)
			return nullptr;

		size_t separator = fullName.rfind('.');
		std::string namespaceName = separator != std::string::npos ? fullName.substr(0, separator) : "";
		std::string className = separator != std::string::npos ? fullName.substr(separator + 1) : fullName;
		MonoClass* monoClass = MonoUtils::FindClass(assembly, namespaceName, className);
		if (monoClass == nullptr)
			return nullptr;

		auto scriptClass = std::make_shared<ScriptClass>(monoClass);
		m_EntityClasses[fullName] = scriptClass;
		return scriptClass;
	}

	std::shared_ptr<ScriptClass> ScriptDomain::FindClass(const std::string& namespaceName, const std::string& className)
	{
		std::string fullName = namespaceName.empty() ? className : namespaceName + "." + className;
		auto it = m_CoreClasses.find(fullName);
		if (it != m_CoreClasses.end())
			return it->second;

		MonoClass* monoClass = m_CoreAssembly ? MonoUtils::FindClass(m_CoreAssembly, namespaceName, className) : nullptr;
		if (monoClass == nullptr)
			return FindEntityClass(fullName);

		auto scriptClass = std::make_shared<ScriptClass>(monoClass);
		m_CoreClasses[fullName] = scriptClass;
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

	MonoReflectionType* ScriptDomain::GetReflectionType(MonoType* type) const
	{
		return type ? mono_type_get_object(GetMonoDomain(), type) : nullptr;
	}

	MonoReflectionType* ScriptDomain::FindReflectionType(std::string typeName)
	{
		// Mono changes the text it gets, so it can't be used after this
		std::string coreTypeName = typeName;
		MonoImage* coreImage = GetCoreImage();
		if (MonoType* type = coreImage ? mono_reflection_type_from_name(coreTypeName.data(), coreImage) : nullptr)
			return GetReflectionType(type);

		auto scriptClass = FindEntityClass(typeName);
		return scriptClass ? GetReflectionType(mono_class_get_type(scriptClass->GetMonoClass())) : nullptr;
	}

	MonoString* ScriptDomain::CreateString(const std::string& str) const
	{
		return mono_string_new(GetMonoDomain(), str.c_str());
	}
}
