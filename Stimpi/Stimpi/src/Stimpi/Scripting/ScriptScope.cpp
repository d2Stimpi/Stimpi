#include "stpch.h"
#include "Stimpi/Scripting/ScriptScope.h"

#include "Stimpi/Log.h"
#include "Stimpi/Scene/Scene.h"
#include "Stimpi/Scripting/SceneScripts.h"
#include "Stimpi/Scripting/ScriptDomain.h"

#include "mono/metadata/appdomain.h"

namespace Stimpi
{
	static Scene* s_CurrentScene = nullptr;
	static ScriptDomain* s_CurrentDomain = nullptr;

	ScriptScope::ScriptScope(Scene* scene)
		: m_PreviousScene(s_CurrentScene), m_PreviousDomain(s_CurrentDomain)
	{
		if (scene)
			Set(scene, scene->GetScripts()->GetDomain().get());
	}

	ScriptScope::ScriptScope(ScriptDomain* domain)
		: m_PreviousScene(s_CurrentScene), m_PreviousDomain(s_CurrentDomain)
	{
		Set(nullptr, domain);
	}

	ScriptScope::~ScriptScope()
	{
		s_CurrentScene = m_PreviousScene;
		s_CurrentDomain = m_PreviousDomain;
#if ST_SCRIPT_HOT_RELOAD
		if (m_PreviousMonoDomain)
			mono_domain_set(m_PreviousMonoDomain, true);
#endif
	}

	void ScriptScope::Set(Scene* scene, ScriptDomain* domain)
	{
		s_CurrentScene = scene;
		s_CurrentDomain = domain;
#if ST_SCRIPT_HOT_RELOAD
		if (domain && domain->GetMonoDomain() != mono_domain_get())
		{
			m_PreviousMonoDomain = mono_domain_get();
			mono_domain_set(domain->GetMonoDomain(), true);
		}
#endif
	}

	Scene* ScriptScope::GetScene()
	{
		return s_CurrentScene;
	}

	ScriptDomain& ScriptScope::GetDomain()
	{
		ST_CORE_ASSERT_MSG(s_CurrentDomain == nullptr, "Scripts are used without a ScriptScope");
		return *s_CurrentDomain;
	}
}
