#pragma once

#include "Stimpi/Core/Project.h"

namespace Stimpi
{
	class ProjectSerializer
	{
	public:
		static bool Serialize(const std::filesystem::path& projectFilePath, const ProjectConfig& projectConfig);
		static bool Deserialize(const std::filesystem::path& projectFilePath, ProjectConfig& projectConfig);
	};
}