#include "stpch.h"
#if defined(__EMSCRIPTEN__) || defined(ST_PLATFORM_WEB)
#include "Stimpi/Utils/PlatformUtils.h"

#include "Stimpi/Log.h"

namespace Stimpi
{
	std::string FileDialogs::OpenFile(const char* filter)
	{
		ST_CORE_WARN("FileDialogs::OpenFile - Not implemented on Web build version!");
		return {};
	}

	std::string FileDialogs::SaveFile(const char* filter)
	{
		ST_CORE_WARN("FileDialogs::SaveFile - Not implemented on Web build version!");
		return {};
	}

	std::string FileDialogs::OpenFolder(const std::string& title)
	{
		ST_CORE_WARN("FileDialogs::OpenFolder - Not implemented on Web build version!");
		return {};
	}

	void ShellUtils::InitWindowSubclass(Window* window)
	{
		ST_CORE_WARN("ShellUtils::InitWindowSubclass - Not implemented on Web build version!");
	}

	bool ShellUtils::ChangeNotifyRegister(const char* path, unsigned long* handle)
	{
		ST_CORE_WARN("ShellUtils::ChangeNotifyRegister - Not implemented on Web build version!");
		return false;
	}

	bool ShellUtils::ChangeNotifyUnregister(unsigned long handle)
	{
		ST_CORE_WARN("ShellUtils::ChangeNotifyUnregister - Not implemented on Web build version!");
		return false;
	}

	SystemShellEventType ShellUtils::PlatformEventToSystemShellEventType(const ShellEvetData& data)
	{
		ST_CORE_WARN("ShellUtils::PlatformEventToSystemShellEventType - Not implemented on Web build version!");
		return SystemShellEventType::NONE;
	}

	void ShellUtils::ProcessEvent(uintptr_t wParam, intptr_t lParam, ShellEvetData* shEvent)
	{
		ST_CORE_WARN("ShellUtils::ProcessEvent - Not implemented on Web build version!");
	}


}
#endif