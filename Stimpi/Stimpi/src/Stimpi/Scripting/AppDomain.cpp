#include "stpch.h"
#include "Stimpi/Scripting/AppDomain.h"

#include "Stimpi/Log.h"
#include "Stimpi/Scripting/ScriptEngine.h"

#include "mono/metadata/appdomain.h"
#include "mono/metadata/mono-gc.h"

namespace Stimpi
{
	AppDomain::AppDomain()
	{
#if ST_SCRIPT_HOT_RELOAD
		m_Previous = mono_domain_get();
		m_Domain = mono_domain_create_appdomain((char*)"StimpiScriptRuntime", nullptr);
		mono_domain_set(m_Domain, true);
#else
		m_Domain = mono_get_root_domain();
#endif
	}

	AppDomain::~AppDomain()
	{
#if ST_SCRIPT_HOT_RELOAD
		mono_domain_set(m_Previous, true);

		mono_gc_collect(mono_gc_max_generation());
		mono_domain_finalize(m_Domain, 2000);
		mono_gc_collect(mono_gc_max_generation());

		MonoObject* exception = nullptr;
		mono_domain_try_unload(m_Domain, &exception);
		if (exception)
			ST_CORE_ERROR("[AppDomain] Exception thrown when unloading the domain");
#endif
	}
}
