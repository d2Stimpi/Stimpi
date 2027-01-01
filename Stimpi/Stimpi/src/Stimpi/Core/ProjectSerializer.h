#pragma once

#include "Stimpi/Core/Project.h"

namespace Stimpi
{
	class ProjectSerializer
	{
	public:
		static bool Serialize(const std::filesystem::path& projectFilePath, const ProjectConfig& projectConfig);
		// For an exported game: without paths and export settings
		static bool SerializeGame(const std::filesystem::path& projectFilePath, const ProjectConfig& projectConfig);
		static bool Deserialize(const std::filesystem::path& projectFilePath, ProjectConfig& projectConfig);
	};
}