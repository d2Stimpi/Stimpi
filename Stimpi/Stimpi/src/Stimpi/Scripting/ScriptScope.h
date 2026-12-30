#pragma once

#include "Stimpi/Core/Core.h"
#include "Stimpi/Scripting/MonoTypes.h"

namespace Stimpi
{
	class Scene;
	class ScriptDomain;

	/**
	 * Sets the scene and the script domain that are used while C++ works with C# objects, and restores the
	 * previous ones at the end. Internal calls get their scene from here. ScriptInstance and SceneScripts open a
	 * scope themselves, other code needs one to use ScriptObject and ScriptField, ex: the inspector.
	 * Main thread only.
	 */
	class ST_API ScriptScope
	{
	public:
		// Keeps what is current if scene is nullptr, ex: for instances that don't belong to an entity
		explicit ScriptScope(Scene* scene);
		// For scripts without a scene, see ScriptRuntime::GetToolDomain
		explicit ScriptScope(ScriptDomain* domain);
		~ScriptScope();

		ScriptScope(const ScriptScope&) = delete;
		ScriptScope& operator=(const ScriptScope&) = delete;

		// nullptr outside of a scope. In a scope without a scene, GetScene returns nullptr too
		static Scene* GetScene();
		// Only call it in a scope of a scene that has scripts, or of a domain
		static ScriptDomain& GetDomain();

	private:
		void Set(Scene* scene, ScriptDomain* domain);

	private:
		Scene* m_PreviousScene;
		ScriptDomain* m_PreviousDomain;
		MonoDomain* m_PreviousMonoDomain = nullptr;
	};
}
