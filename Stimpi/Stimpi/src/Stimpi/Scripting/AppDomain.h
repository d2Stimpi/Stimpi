#pragma once

#include "Stimpi/Core/Core.h"
#include "Stimpi/Scripting/MonoTypes.h"

namespace Stimpi
{
	/**
	 * A Mono app domain. It is the current domain while it exists, then it is unloaded together with everything
	 * loaded into it. All GCHandles to objects in the domain have to be released before that.
	 * Without hot reload support (web, NoDomain) all instances share the root domain, and nothing is unloaded.
	 */
	class AppDomain
	{
	public:
		AppDomain();
		~AppDomain();

		AppDomain(const AppDomain&) = delete;
		AppDomain& operator=(const AppDomain&) = delete;

		MonoDomain* Get() const { return m_Domain; }

	private:
		MonoDomain* m_Domain = nullptr;
		MonoDomain* m_Previous = nullptr;
	};
}
