#pragma once

#include "ImGui/src/imgui.h"

#include <string>
#include <vector>

namespace Stimpi
{
	/**
	 * Special data string starting with "#" indicates separator with text
	 */

	class SearchPopup
	{
	public:
		static bool OnImGuiRender(const char* popupName, const std::vector<std::string>& data, ImVec2 size = { 200.0f, 160.0f });
		static std::string GetSelection();
		static void OpenPopup(const char* popupName);
		static void ClosePopup();
		static bool IsActive();
	};
}