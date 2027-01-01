#pragma once

#include "Stimpi/Core/Core.h"

#include <filesystem>
#include <map>
#include <string>

namespace Stimpi
{
	/**
	 * Settings in an .ini file: [Section], and Key=Value below it.
	 * Lines that start with ; or # are comments, they are not kept when saving.
	 */
	class ST_API ConfigFile
	{
	public:
		// Returns false if the file can't be read. The defaults of the getters are used then
		bool Load(const std::filesystem::path& filePath);
		bool Save(const std::filesystem::path& filePath) const;

		// Return the default if the key is missing or its value is invalid
		std::string GetString(const std::string& section, const std::string& key, const std::string& defaultValue) const;
		int GetInt(const std::string& section, const std::string& key, int defaultValue) const;
		bool GetBool(const std::string& section, const std::string& key, bool defaultValue) const;

		// Keys and values by section
		const std::map<std::string, std::map<std::string, std::string>>& GetSections() const { return m_Sections; }

		void Set(const std::string& section, const std::string& key, const std::string& value);

	private:
		const std::string* Find(const std::string& section, const std::string& key) const;

	private:
		std::map<std::string, std::map<std::string, std::string>> m_Sections;
	};
}
