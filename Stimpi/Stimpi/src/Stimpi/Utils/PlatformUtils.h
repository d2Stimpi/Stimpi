#pragma once

#include "Stimpi/Core/Core.h"
#include <cstdint>
#include <string>

namespace Stimpi
{
	class Window;

	class ST_API FileDialogs
	{
	public:
		static std::string OpenFile(const char* filter);
		static std::string SaveFile(const char* filter);

		// The result is UTF-8, the ones above use the code page of Windows
		static std::string OpenFolder(const std::string& title);
	};

	enum class SystemShellEventType { NONE = 0, SH_CREATED, SH_UPDATED, SH_DELETED, SH_RENAMED };

	struct ST_API ShellEvetData
	{
		long m_Event = 0;
		std::string m_FilePath;
		std::string m_NewFilePath;

		ShellEvetData() = default;
		ShellEvetData(long event, const std::string& filePath, const std::string& newFilePath)
			: m_Event(event), m_FilePath(filePath), m_NewFilePath(newFilePath)
		{
		}
	};

	class ST_API ShellUtils
	{
	public:
		// Create a sub window class in order to capture ShellEvents
		static void InitWindowSubclass(Window* window);

		static bool ChangeNotifyRegister(const char* path, unsigned long* handle);
		static bool ChangeNotifyUnregister(unsigned long handle);

		static SystemShellEventType PlatformEventToSystemShellEventType(const ShellEvetData& data);
		// Same types as WPARAM and LPARAM, without needing Windows.h
		static void ProcessEvent(uintptr_t wParam, intptr_t lParam, ShellEvetData* shEvent);
	};
}