#pragma once

#include "Stimpi/Core/Core.h"
#include "Stimpi/Log.h"
#include "Stimpi/Scripting/MonoTypes.h"

namespace Stimpi
{
	class ScriptProperty;

	class ST_API ScriptClass
	{
	public:
		ScriptClass() = default;
		ScriptClass(MonoClass* monoClass);
		ScriptClass(const std::string& namespaceName, const std::string& className, MonoAssembly* monoAssembly);

		MonoObject* Instantiate();

		MonoMethod* GetMethod(const std::string& methodName, int parameterCount);
		void InvokeMethod(MonoObject* instance, MonoMethod* method, void** params);

		// Copies the returned value to outValue. Returns false and leaves outValue unchanged if the method threw
		// an exception or doesn't return a T. Only for value types: bool, int, structs...
		template <typename T>
		bool InvokeMethod(MonoObject* instance, MonoMethod* method, void** params, T& outValue)
		{
			static_assert(std::is_trivially_copyable_v<T> && !std::is_pointer_v<T>, "InvokeMethod can only return value types");
			return InvokeMethodWithResult(instance, method, params, &outValue, sizeof(T));
		}

		// Same as above, for methods that return a string
		bool InvokeMethod(MonoObject* instance, MonoMethod* method, void** params, std::string& outValue);

		std::string GetFullName() { return fmt::format("{}.{}", m_Namespace, m_Name); }
		std::string& GetNamespace() { return m_Namespace; }
		std::string& GetName() { return m_Name; }

		MonoClassField* GetMonoField(const std::string& fieldName);
		std::vector<MonoClassField*>& GetAllMonoFields() { return m_Fields; }

		std::shared_ptr<ScriptProperty> GetPropertyByName(const std::string& propName);
	private:
		bool InvokeMethodWithResult(MonoObject* instance, MonoMethod* method, void** params, void* outValue, size_t outSize);

		void LoadFields();
		void LoadProperties();

		std::string m_Namespace;
		std::string m_Name;

		MonoClass* m_Class = nullptr;
		std::vector<MonoClassField*> m_Fields;
	};
}
