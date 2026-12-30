#include "stpch.h"
#include "Stimpi/Scripting/ScriptCatalog.h"

#include "Stimpi/Log.h"
#include "Stimpi/Scripting/AppDomain.h"
#include "Stimpi/Scripting/MonoUtils.h"
#include "Stimpi/Scripting/ScriptGlueTypes.h"

#include "mono/metadata/class.h"

namespace Stimpi
{
	bool ScriptCatalog::Build(const std::filesystem::path& corePath, const std::filesystem::path& clientPath, const std::vector<std::filesystem::path>& otherPaths)
	{
		std::vector<std::filesystem::path> paths = { corePath, clientPath };
		paths.insert(paths.end(), otherPaths.begin(), otherPaths.end());
		std::vector<AssemblyEntry> entries = ReadAssemblies(paths);
		if (!HasCoreAndClient(entries))
			return false;

		m_CorePath = corePath;
		m_ClientPath = clientPath;
		m_Assemblies = std::move(entries);
		RefreshClasses();
		return true;
	}

	bool ScriptCatalog::HasCoreAndClient(const std::vector<AssemblyEntry>& entries) const
	{
		for (auto& path : { m_CorePath, m_ClientPath })
		{
			if (Contains(m_Assemblies, path) && !Contains(entries, path))
				return false;
		}
		return true;
	}

	bool ScriptCatalog::Contains(const std::vector<AssemblyEntry>& entries, const std::filesystem::path& path)
	{
		return std::any_of(entries.begin(), entries.end(), [&](const AssemblyEntry& entry) { return entry.m_Path == path; });
	}

	bool ScriptCatalog::Update(const std::filesystem::path& path)
	{
		std::vector<AssemblyEntry> entries = ReadAssemblies({ m_CorePath, m_ClientPath, path });
		if (!HasCoreAndClient(entries) || !Contains(entries, path))
			return false;

		auto it = std::find_if(m_Assemblies.begin(), m_Assemblies.end(), [&](const AssemblyEntry& entry) { return entry.m_Path == path; });
		if (it != m_Assemblies.end())
			*it = entries.back();
		else
			m_Assemblies.push_back(entries.back());

		RefreshClasses();
		return true;
	}

	bool ScriptCatalog::Remove(const std::filesystem::path& path)
	{
		if (!HasCoreAndClient(ReadAssemblies({ m_CorePath, m_ClientPath })))
			return false;

		m_Assemblies.erase(std::remove_if(m_Assemblies.begin(), m_Assemblies.end(),
			[&](const AssemblyEntry& entry) { return entry.m_Path == path; }), m_Assemblies.end());
		RefreshClasses();
		return true;
	}

	const std::filesystem::path* ScriptCatalog::FindAssembly(const std::string& className) const
	{
		auto it = m_AssemblyByClass.find(className);
		return it != m_AssemblyByClass.end() ? &it->second : nullptr;
	}

	// The first path is the core assembly. Assemblies that can't be loaded are not in the result
	std::vector<ScriptCatalog::AssemblyEntry> ScriptCatalog::ReadAssemblies(const std::vector<std::filesystem::path>& paths) const
	{
		AppDomain temporaryDomain;
		AppDomainScope domainScope(temporaryDomain.Get());

		std::vector<std::pair<std::filesystem::path, MonoAssembly*>> assemblies;
		for (auto& path : paths)
		{
			MonoAssembly* assembly = MonoUtils::LoadAssembly(path);
			if (assembly == nullptr)
			{
				if (path == paths.front())
					return {};
				continue;
			}

			// Mono returns the assembly it already has if the name is the same, ex: for a copy of a DLL
			auto it = std::find_if(assemblies.begin(), assemblies.end(), [&](auto& item) { return item.second == assembly; });
			if (it != assemblies.end())
			{
				ST_CORE_ERROR("[ScriptCatalog] {} is skipped, it has the same assembly name as {}", path.string(), it->first.string());
				continue;
			}
			assemblies.emplace_back(path, assembly);
		}

		std::vector<AssemblyEntry> entries;
		MonoClass* entityClass = MonoUtils::FindClass(assemblies.front().second, s_CoreNamespace, "Entity");
		if (entityClass == nullptr)
			return {};

		for (auto& [path, assembly] : assemblies)
		{
			AssemblyEntry& entry = entries.emplace_back();
			entry.m_Path = path;
			for (MonoClass* monoClass : MonoUtils::GetDerivedClasses(assembly, entityClass))
				entry.m_ClassNames.push_back(MonoUtils::GetFullName(monoClass));
		}
		return entries;
	}

	void ScriptCatalog::RefreshClasses()
	{
		m_ClassNames.clear();
		m_AssemblyByClass.clear();
		for (auto& entry : m_Assemblies)
		{
			for (auto& className : entry.m_ClassNames)
			{
				if (m_AssemblyByClass.find(className) == m_AssemblyByClass.end())
					m_ClassNames.push_back(className);
				else
					ST_CORE_WARN("[ScriptCatalog] Class {} is in more than one assembly, {} is used", className, entry.m_Path.string());
				m_AssemblyByClass[className] = entry.m_Path;
			}
		}
	}
}
