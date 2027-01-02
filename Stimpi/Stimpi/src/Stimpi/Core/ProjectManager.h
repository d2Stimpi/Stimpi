#pragma once

#include "Stimpi/Core/Core.h"
#include "Stimpi/Core/Project.h"

#include <filesystem>
#include <functional>
#include <memory>

namespace Stimpi
{
	using OnProjectChangedListener = std::function<void(void)>;

	/**
	 * Owns the active project. There is only one at a time, because the renderer, the script runtime and
	 * the shader and graph registries are shared by the whole process.
	 */
	class ST_API ProjectManager
	{
	public:
		// Loads the project and makes it the active one. If it fails, nothing is changed.
		// Fails if there already is an active project, switching between projects is not supported yet
		static bool OpenProject(const std::filesystem::path& projectFilePath);
		// Same for an exported game. From then on, the files of the engine are also read from its folder
		static bool OpenGame(const std::filesystem::path& gameDir);

		// nullptr until a project is opened
		static const std::shared_ptr<Project>& GetActiveProject();

		static void RegisterOnProjectChangedListener(OnProjectChangedListener listener);

	private:
		static void ActivateProject(std::shared_ptr<Project> project);
	};
}
