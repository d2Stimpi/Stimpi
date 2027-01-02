#pragma once

#include <string>

namespace Stimpi
{
	/**
	 * Shows a message in a modal popup until the user closes it. Can be used from anywhere in the Editor
	 */

	class MessagePopup
	{
	public:
		// Several messages are shown one after another. One that is already waiting is not added again
		static void Show(const std::string& message);
		// Called once per frame by the EditorLayer
		static void OnImGuiRender();
	};
}
