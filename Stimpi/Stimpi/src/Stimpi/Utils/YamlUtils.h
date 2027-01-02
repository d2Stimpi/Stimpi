#pragma once

#include "Stimpi/Core/Core.h"
#include "Stimpi/Utils/FilePath.h"

#include <yaml-cpp/yaml.h>

namespace Stimpi
{
	class ST_API YamlUtils
	{
	public:
		static bool NodesEqual(const YAML::Node& nodeA, const YAML::Node& nodeB, const std::vector<std::string> ignoreKeys = {});
		static void NodeReplace(YAML::Node& oldNode, const YAML::Node& newNode);

		static bool WriteToFile(const FilePath& filePath, const YAML::Node& data);
		// Returns true if both files have the same content, except for the ignored keys
		static bool CompareFiles(const FilePath& fileA, const FilePath& fileB, const std::vector<std::string>& ignoreKeys = {});
	};
}