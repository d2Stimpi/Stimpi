#include "stpch.h"
#include "Stimpi/Scripting/AppDomain.h"

#include "Stimpi/Log.h"
#include "Stimpi/Scripting/ScriptEngine.h"

#include "mono/metadata/appdomain.h"
#include "mono/metadata/mono-gc.h"

namespace Stimpi
{
	static uint32_t s_DomainCount = 0;

	uint32_t AppDomain::GetCount()
	{
		return s_DomainCount;
	}

	AppDomain::AppDomain()
	{
#if ST_SCRIPT_HOT_RELOAD
		m_Domain = mono_domain_create_appdomain((char*)"StimpiScriptRuntime", nullptr);
		s_DomainCount++;
#else
		m_Domain = mono_get_root_domain();
#endif
	}

	AppDomain::~AppDomain()
	{
#if ST_SCRIPT_HOT_RELOAD
		ST_CORE_ASSERT_MSG(mono_domain_get() == m_Domain, "Unloading the current app domain");

		mono_gc_collect(mono_gc_max_generation());
		mono_domain_finalize(m_Domain, 2000);
		mono_gc_collect(mono_gc_max_generation());

		MonoObject* exception = nullptr;
		mono_domain_try_unload(m_Domain, &exception);
		if (exception)
			ST_CORE_ERROR("[AppDomain] Exception thrown when unloading the domain");
		else
			s_DomainCount--;
#endif
	}

	AppDomainScope::AppDomainScope(MonoDomain* domain)
	{
#if ST_SCRIPT_HOT_RELOAD
		if (domain && domain != mono_domain_get())
		{
			m_Previous = mono_domain_get();
			mono_domain_set(domain, true);
		}
#endif
	}

	AppDomainScope::~AppDomainScope()
	{
#if ST_SCRIPT_HOT_RELOAD
		if (m_Previous)
			mono_domain_set(m_Previous, true);
#endif
	}
}
