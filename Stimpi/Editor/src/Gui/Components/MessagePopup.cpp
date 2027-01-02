#include "stpch.h"
#include "Gui/Components/MessagePopup.h"

#include "ImGui/src/imgui.h"

#include <deque>

namespace Stimpi
{
	static constexpr const char* s_PopupName = "Stimpi##MessagePopup";
	static std::deque<std::string> s_Messages;	// The first one is shown

	void MessagePopup::Show(const std::string& message)
	{
		if (std::find(s_Messages.begin(), s_Messages.end(), message) == s_Messages.end())
			s_Messages.push_back(message);
	}

	void MessagePopup::OnImGuiRender()
	{
		// Opening it would close another popup, so wait for that one
		if (!s_Messages.empty() && !ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopup))
			ImGui::OpenPopup(s_PopupName);

		if (ImGui::BeginPopupModal(s_PopupName, nullptr, ImGuiWindowFlags_AlwaysAutoResize))
		{
			if (!s_Messages.empty())
				ImGui::TextUnformatted(s_Messages.front().c_str());
			if (ImGui::Button("OK"))
			{
				if (!s_Messages.empty())
					s_Messages.pop_front();
				ImGui::CloseCurrentPopup();
			}
			ImGui::EndPopup();
		}
	}
}
