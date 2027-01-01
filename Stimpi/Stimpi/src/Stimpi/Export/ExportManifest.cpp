#include "stpch.h"
#include "Stimpi/Export/ExportManifest.h"

namespace Stimpi
{
	static void AddUnique(std::vector<std::string>& messages, const std::string& message)
	{
		if (std::find(messages.begin(), messages.end(), message) == messages.end())
			messages.push_back(message);
	}

	void ExportManifest::AddFile(const ExportFile& file)
	{
		auto sameDestination = [&](const ExportFile& other) { return other.m_Destination == file.m_Destination; };
		if (std::none_of(m_Files.begin(), m_Files.end(), sameDestination))
			m_Files.push_back(file);
	}

	void ExportManifest::AddWarning(const std::string& message)
	{
		AddUnique(m_Warnings, message);
	}

	void ExportManifest::AddError(const std::string& message)
	{
		AddUnique(m_Errors, message);
	}
}
