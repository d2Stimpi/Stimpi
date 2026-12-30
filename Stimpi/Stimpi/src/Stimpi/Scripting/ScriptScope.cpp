#include "stpch.h"
#include "Stimpi/Scripting/ScriptScope.h"

namespace Stimpi
{
	static Scene* s_CurrentScene = nullptr;

	ScriptScope::ScriptScope(Scene* scene)
		: m_Previous(s_CurrentScene)
	{
		if (scene)
			s_CurrentScene = scene;
	}

	ScriptScope::~ScriptScope()
	{
		s_CurrentScene = m_Previous;
	}

	Scene* ScriptScope::GetScene()
	{
		return s_CurrentScene;
	}
}
