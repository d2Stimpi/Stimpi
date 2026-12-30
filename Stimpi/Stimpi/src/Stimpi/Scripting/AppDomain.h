#pragma once

#include "Stimpi/Core/Core.h"
#include "Stimpi/Scripting/MonoTypes.h"

namespace Stimpi
{
	/**
	 * A Mono app domain. It is unloaded at the end together with everything loaded into it. All GCHandles to
	 * objects in the domain have to be released before that, and it must not be the current domain.
	 * Without hot reload support (web, NoDomain) all instances share the root domain, and nothing is unloaded.
	 */
	class ST_API AppDomain
	{
	public:
		AppDomain();
		~AppDomain();

		AppDomain(const AppDomain&) = delete;
		AppDomain& operator=(const AppDomain&) = delete;

		// Domains that exist, including those that failed to unload
		static uint32_t GetCount();
		MonoDomain* Get() const { return m_Domain; }

	private:
		MonoDomain* m_Domain = nullptr;
	};

	// Makes the domain the current one, and restores the previous one at the end. Mono loads assemblies, creates
	// objects and runs methods in the current domain
	class AppDomainScope
	{
	public:
		// Keeps the current domain if domain is nullptr
		explicit AppDomainScope(MonoDomain* domain);
		~AppDomainScope();

		AppDomainScope(const AppDomainScope&) = delete;
		AppDomainScope& operator=(const AppDomainScope&) = delete;

	private:
		MonoDomain* m_Previous = nullptr;
	};
}
