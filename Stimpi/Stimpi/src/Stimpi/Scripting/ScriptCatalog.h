#pragma once

#include "Stimpi/Core/Core.h"

#include <filesystem>
#include <string>
#include <unordered_map>
#include <vector>

namespace Stimpi
{
	/**
	 * Knows which assembly each Entity class is in, without keeping the assemblies loaded.
	 * They are read in a temporary app domain. Assemblies can use types of core and client, but not of each other.
	 */
	class ST_API ScriptCatalog
	{
	public:
		// The core and client assemblies are needed to read the other ones. If one of them can't be loaded any more,
		// ex: because it is still being written, returns false and keeps what is known
		bool Build(const std::filesystem::path& corePath, const std::filesystem::path& clientPath, const std::vector<std::filesystem::path>& otherPaths);
		// Adds or reads again one assembly. Returns false and keeps what is known if it, core or client can't be loaded
		bool Update(const std::filesystem::path& path);
		// Returns false and keeps it if core or client can't be loaded, the scripts can't be reloaded then
		bool Remove(const std::filesystem::path& path);

		// Returns nullptr if there is no such class. If more than one assembly has it, the last one is used
		const std::filesystem::path* FindAssembly(const std::string& className) const;
		// False if it couldn't be loaded, or was skipped
		bool HasAssembly(const std::filesystem::path& path) const { return Contains(m_Assemblies, path); }
		bool HasClass(const std::string& className) const { return FindAssembly(className) != nullptr; }
		const std::vector<std::string>& GetClassNames() const { return m_ClassNames; }

	private:
		struct AssemblyEntry
		{
			std::filesystem::path m_Path;
			std::vector<std::string> m_ClassNames;
		};

		std::vector<AssemblyEntry> ReadAssemblies(const std::vector<std::filesystem::path>& paths) const;
		void RefreshClasses();
		// False if core or client is in the catalog, but not in the entries
		bool HasCoreAndClient(const std::vector<AssemblyEntry>& entries) const;
		static bool Contains(const std::vector<AssemblyEntry>& entries, const std::filesystem::path& path);

	private:
		std::filesystem::path m_CorePath;
		std::filesystem::path m_ClientPath;
		std::vector<AssemblyEntry> m_Assemblies;

		// Collected from m_Assemblies
		std::vector<std::string> m_ClassNames;
		std::unordered_map<std::string, std::filesystem::path> m_AssemblyByClass;
	};
}
