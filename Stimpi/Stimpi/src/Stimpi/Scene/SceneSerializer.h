#pragma once

#include "Stimpi/Scene/Scene.h"

namespace Stimpi
{
	class SceneSerializer
	{
	public:
		SceneSerializer(Scene* scene);

		bool Serialize(const std::string& filePath);
		// The content of the scene file
		std::string SerializeToString();
		bool Deseriealize(const std::string& filePath);

	private:
		Scene* m_Scene;
	};
}