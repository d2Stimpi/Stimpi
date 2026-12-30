#pragma once

#include "Stimpi/Core/Core.h"

namespace Stimpi
{
	class Scene;

	/**
	 * Sets the scene that internal calls use while C# code runs, and restores the previous one at the end.
	 * ScriptInstance opens a scope for each call into a script. Main thread only.
	 */
	class ST_API ScriptScope
	{
	public:
		// Keeps the current scene if scene is nullptr, ex: for instances that don't belong to an entity
		explicit ScriptScope(Scene* scene);
		~ScriptScope();

		ScriptScope(const ScriptScope&) = delete;
		ScriptScope& operator=(const ScriptScope&) = delete;

		// Scene of the running script, nullptr if no script is running
		static Scene* GetScene();

	private:
		Scene* m_Previous;
	};
}
