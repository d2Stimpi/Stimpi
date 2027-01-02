#include "stpch.h"
#if defined(_WIN32)
#include "Stimpi/Utils/PlatformUtils.h"

#include "Stimpi/Log.h"
#include "Stimpi/Core/Window.h"
#include "Stimpi/Utils/FileWatcher.h"

#include "Windows.h"
#include <WinUser.h>
#include <ShlObj_core.h>
#include <ShObjIdl.h>
#include <commdlg.h>
#include <SDL.h>
#include <SDL_syswm.h>
#include <CommCtrl.h>

#define STSHELL_USER_EVENT		WM_USER + 200

namespace Stimpi
{
	static HWND GetWindowHandle()
	{
		SDL_Window* sdlWindow = SDL_GL_GetCurrentWindow();
		SDL_SysWMinfo wmInfo;
		SDL_VERSION(&wmInfo.version);
		SDL_GetWindowWMInfo(sdlWindow, &wmInfo);

		return wmInfo.info.win.window;
	}

	std::string FileDialogs::OpenFile(const char* filter)
	{
		HWND hwnd = GetWindowHandle();

		OPENFILENAMEA ofn;
		CHAR szFile[260] = { 0 };
		ZeroMemory(&ofn , sizeof(OPENFILENAME));
		ofn.lStructSize = sizeof(OPENFILENAME);
		ofn.hwndOwner = hwnd;
		ofn.lpstrFile = szFile;
		ofn.nMaxFile = sizeof(szFile);
		ofn.lpstrFilter = filter;
		ofn.nFilterIndex = 1;
		ofn.Flags = OFN_PATHMUSTEXIST | OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR;
		if (GetOpenFileNameA(&ofn) == TRUE)
		{
			return ofn.lpstrFile;
		}
		return {};
	}

	std::string FileDialogs::SaveFile(const char* filter)
	{
		HWND hwnd = GetWindowHandle();

		OPENFILENAMEA ofn;
		CHAR szFile[260] = { 0 };
		ZeroMemory(&ofn, sizeof(OPENFILENAME));
		ofn.lStructSize = sizeof(OPENFILENAME);
		ofn.hwndOwner = hwnd;
		ofn.lpstrFile = szFile;
		ofn.nMaxFile = sizeof(szFile);
		ofn.lpstrFilter = filter;
		ofn.nFilterIndex = 1;
		ofn.Flags = OFN_PATHMUSTEXIST | OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR;
		if (GetSaveFileNameA(&ofn) == TRUE)
		{
			return ofn.lpstrFile;
		}
		return {};
	}

	std::string FileDialogs::OpenFolder(const std::string& title)
	{
		HWND hwnd = GetWindowHandle();

		BROWSEINFOW bfn;
		WCHAR szDir[MAX_PATH] = { 0 };
		ZeroMemory(&bfn, sizeof(BROWSEINFOW));
		std::wstring wTitle = std::filesystem::u8path(title).wstring();
		bfn.ulFlags = BIF_USENEWUI;
		bfn.lpszTitle = wTitle.c_str();
		bfn.hwndOwner = hwnd;
		bfn.pszDisplayName = szDir;

		LPITEMIDLIST lpItem = SHBrowseForFolderW(&bfn);
		if (lpItem != NULL)
		{
			WCHAR szPath[MAX_PATH] = { 0 };
			BOOL hasPath = SHGetPathFromIDListW(lpItem, szPath);
			CoTaskMemFree(lpItem);
			return hasPath ? std::filesystem::path(szPath).u8string() : "";
		}

		return {};
	}

	static LRESULT CALLBACK SubClassProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam, UINT_PTR uIdSubclass, DWORD_PTR dwRefData)
	{
		ShellEvetData event;

		if (uMsg == STSHELL_USER_EVENT)
		{
			ShellUtils::ProcessEvent(wParam, lParam, &event);
			if (event.m_Event != 0)
			{
				ST_CORE_INFO("ShellEvet: {} - {} : {}", event.m_Event, event.m_FilePath, event.m_NewFilePath);
				std::shared_ptr<SystemShellEvent> shEvent{ SystemShellEvent::CreateSystemShellEvent(event) };
				FileWatcher::ProcessShellEvent(shEvent);
			}
		}

		return DefSubclassProc(hWnd, uMsg, wParam, lParam);
	}

	void ShellUtils::InitWindowSubclass(Window* window)
	{
		SDL_Window* sdlWindow = GetSDLWindow(window);
		if (sdlWindow)
		{
			SDL_SysWMinfo wmInfo;
			SDL_VERSION(&wmInfo.version);
			SDL_GetWindowWMInfo(sdlWindow, &wmInfo);
			SetWindowSubclass(wmInfo.info.win.window, &SubClassProc, 1, 0);
		}
	}

	bool ShellUtils::ChangeNotifyRegister(const char* path, unsigned long* handle)
	{
		HWND hwnd = GetWindowHandle();
		wchar_t wPath[MAX_PATH];
		PCWSTR pszPath;
		HRESULT hr = 0;

		mbstowcs(wPath, path, strlen(path) + 1);
		pszPath = wPath;

		IShellItem* psiItem;
		hr = SHCreateItemFromParsingName(pszPath, NULL, IID_PPV_ARGS(&psiItem));
		if (hr == ERROR_FILE_NOT_FOUND)
		{
			ST_CORE_ERROR("File {} not found", path);
			return false;
		}
		else if (!SUCCEEDED(hr))
		{
			ST_CORE_ERROR("SHCreateItemFromParsingName - error for file {} : {}", path, GetLastError());
			return false;
		}

		PIDLIST_ABSOLUTE pidlWatch;
		hr = SHGetIDListFromObject(psiItem, &pidlWatch);
		if (SUCCEEDED(hr))
		{
			PIDLIST_ABSOLUTE pidl = ILCreateFromPath(pszPath);
			SHChangeNotifyEntry const entries[] = { pidl, false/*fRecursive*/ };	// TODO: add recursive param

			int const nSources = SHCNRF_ShellLevel | SHCNRF_InterruptLevel | SHCNRF_NewDelivery;
			*handle = SHChangeNotifyRegister(hwnd, nSources, SHCNE_ALLEVENTS, STSHELL_USER_EVENT, ARRAYSIZE(entries), entries);
			hr = *handle != 0 ? S_OK : E_FAIL;

			CoTaskMemFree(pidlWatch);
		}
		else
		{
			ST_CORE_ERROR("SHChangeNotifyRegister - error {}", hr);
		}

		return hr == S_OK ? true : false;
	}

	bool ShellUtils::ChangeNotifyUnregister(unsigned long handle)
	{
		if (handle)
		{
			SHChangeNotifyDeregister(handle);
			handle = 0;
		}

		return true;
	}

	SystemShellEventType ShellUtils::PlatformEventToSystemShellEventType(const ShellEvetData& data)
	{
		switch (data.m_Event)
		{
		case SHCNE_UPDATEITEM:	return SystemShellEventType::SH_UPDATED;
		case SHCNE_CREATE:		return SystemShellEventType::SH_CREATED;
		case SHCNE_DELETE:		return SystemShellEventType::SH_DELETED;
		case SHCNE_RENAMEITEM:	return SystemShellEventType::SH_RENAMED;
		default:				return SystemShellEventType::NONE;
		}
	}

	void ShellUtils::ProcessEvent(WPARAM wParam, LPARAM lParam, ShellEvetData* shEvent)
	{
		HWND hwnd = GetWindowHandle();
		long event = lParam;
		PIDLIST_ABSOLUTE* pidl = (PIDLIST_ABSOLUTE*)wParam;
		HANDLE hNotifyLock = SHChangeNotification_Lock((HANDLE)wParam, (DWORD)lParam, &pidl, &event);
		if (hNotifyLock)
		{
			WCHAR szFileOld[MAX_PATH] = L"\0";
			WCHAR szFileNew[MAX_PATH] = L"\0";
			std::wstring wStrOld;
			std::wstring wStrNew;
			// check for event type
			if (event & (SHCNE_UPDATEITEM | SHCNE_CREATE | SHCNE_DELETE | SHCNE_RENAMEITEM))
			{
				IShellItem2* psi1 = NULL, * psi2 = NULL;

				if (pidl[0])
				{
					SHCreateItemFromIDList(pidl[0], IID_PPV_ARGS(&psi1));
					SHGetPathFromIDListW(pidl[0], szFileOld);
					wStrOld = szFileOld;
				}

				if (pidl[1])
				{
					SHCreateItemFromIDList(pidl[1], IID_PPV_ARGS(&psi2));
					SHGetPathFromIDListW(pidl[1], szFileNew);
					wStrNew = szFileNew;
				}

				std::string strOld(wStrOld.begin(), wStrOld.end());
				std::string strNew(wStrNew.begin(), wStrNew.end());

				shEvent->m_Event = event;
				shEvent->m_FilePath = strOld;
				shEvent->m_NewFilePath = strNew;
			}

			SHChangeNotification_Unlock(hNotifyLock);
		}
	}
}
#endif