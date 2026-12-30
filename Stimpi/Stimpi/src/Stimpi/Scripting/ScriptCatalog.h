#pragma once

#include "Stimpi/Core/Core.h"

#include <filesystem>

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
		// Adds or reads again one assembly. If it can't be loaded, returns false and keeps what is known about it
		bool Update(const std::filesystem::path& path);
		void Remove(const std::filesystem::path& path);

		// Returns nullptr if there is no such class. If more than one assembly has it, the last one is used
		const std::filesystem::path* FindAssembly(const std::string& className) const;
		std::vector<std::string>& GetClassNames() { return m_ClassNames; }

	private:
		struct AssemblyEntry
		{
			std::filesystem::path m_Path;
			std::vector<std::string> m_ClassNames;
		};

		std::vector<AssemblyEntry> ReadAssemblies(const std::vector<std::filesystem::path>& paths) const;
		void RefreshClasses();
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
