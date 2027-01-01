#include "stpch.h"
#include "Stimpi/Utils/ConfigFile.h"

#include "Stimpi/Log.h"
#include "Stimpi/Utils/SystemUtils.h"

#include <charconv>

namespace Stimpi
{
	static std::string Trim(const std::string& text)
	{
		const char* whitespace = " \t\r\n";
		auto begin = text.find_first_not_of(whitespace);
		if (begin == std::string::npos)
			return {};
		return text.substr(begin, text.find_last_not_of(whitespace) - begin + 1);
	}

	bool ConfigFile::Load(const std::filesystem::path& filePath)
	{
		m_Sections.clear();

		std::ifstream file(filePath);
		if (!file)
			return false;

		std::string section;
		std::string line;
		bool firstLine = true;
		while (std::getline(file, line))
		{
			// Notepad can save a UTF-8 BOM
			if (firstLine && line.rfind("\xEF\xBB\xBF", 0) == 0)
				line.erase(0, 3);
			firstLine = false;

			line = Trim(line);
			if (line.empty() || line[0] == ';' || line[0] == '#')
				continue;

			if (line.front() == '[' && line.back() == ']')
			{
				section = Trim(line.substr(1, line.size() - 2));
				continue;
			}

			auto separator = line.find('=');
			if (separator == std::string::npos)
			{
				ST_CORE_WARN("[ConfigFile] Ignored a line without '=': {}", line);
				continue;
			}
			m_Sections[section][Trim(line.substr(0, separator))] = Trim(line.substr(separator + 1));
		}

		return true;
	}

	bool ConfigFile::Save(const std::filesystem::path& filePath) const
	{
		std::string content;
		for (auto& [section, values] : m_Sections)
		{
			if (!content.empty())
				content += "\n";
			if (!section.empty())
				content += "[" + section + "]\n";
			for (auto& [key, value] : values)
				content += key + "=" + value + "\n";
		}

		return FileSystem::WriteToFile(filePath, content);
	}

	std::string ConfigFile::GetString(const std::string& section, const std::string& key, const std::string& defaultValue) const
	{
		auto* value = Find(section, key);
		return value ? *value : defaultValue;
	}

	int ConfigFile::GetInt(const std::string& section, const std::string& key, int defaultValue) const
	{
		auto* value = Find(section, key);
		if (!value)
			return defaultValue;

		int result = 0;
		const char* end = value->data() + value->size();
		auto [parsed, error] = std::from_chars(value->data(), end, result);
		if (error != std::errc() || parsed != end)
		{
			ST_CORE_WARN("[ConfigFile] {} is not a number: {}", key, *value);
			return defaultValue;
		}
		return result;
	}

	bool ConfigFile::GetBool(const std::string& section, const std::string& key, bool defaultValue) const
	{
		auto* value = Find(section, key);
		if (!value)
			return defaultValue;

		std::string text = *value;
		std::transform(text.begin(), text.end(), text.begin(), [](unsigned char c) { return (char)std::tolower(c); });
		if (text == "true" || text == "1")
			return true;
		if (text == "false" || text == "0")
			return false;

		ST_CORE_WARN("[ConfigFile] {} is neither true nor false: {}", key, *value);
		return defaultValue;
	}

	void ConfigFile::Set(const std::string& section, const std::string& key, const std::string& value)
	{
		m_Sections[section][key] = value;
	}

	const std::string* ConfigFile::Find(const std::string& section, const std::string& key) const
	{
		auto sectionIt = m_Sections.find(section);
		if (sectionIt == m_Sections.end())
			return nullptr;

		auto it = sectionIt->second.find(key);
		return it != sectionIt->second.end() ? &it->second : nullptr;
	}
}
