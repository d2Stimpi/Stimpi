#include "stpch.h"
#include "Stimpi/Scripting/Glue/Glue.h"
#include "Stimpi/Scripting/ScriptScope.h"

#include "Stimpi/Log.h"
#include "Stimpi/Core/InputManager.h"
#include "Stimpi/Core/KeyCodes.h"
#include "Stimpi/Core/WindowManager.h"
#include "Stimpi/Scene/Scene.h"
#include "Stimpi/Scene/Utils/SceneUtils.h"

namespace Stimpi
{
	static bool Input_IsKeyDown(uint32_t keycode)
	{
		return InputManager::Instance()->IsKeyDown(keycode);
	}

	static bool Input_IsKeyPressed(uint32_t keycode)
	{
		return InputManager::Instance()->IsKeyPressed(keycode);
	}

	static bool Input_IsKeyUp(uint32_t keycode)
	{
		return InputManager::Instance()->IsKeyUp(keycode);
	}

	static bool Input_IsMouseDown(uint32_t mousecode)
	{
		return InputManager::Instance()->IsMouseButtonDown(mousecode);
	}

	static bool Input_IsMousePressed(uint32_t mousecode)
	{
		return InputManager::Instance()->IsMouseButtonPressed(mousecode);
	}

	static bool Input_IsMouseUp(uint32_t mousecode)
	{
		return InputManager::Instance()->IsMouseButtonUp(mousecode);
	}

	static bool Input_GetMousePosition(glm::vec2* outPosition)
	{
		auto scene = ScriptScope::GetScene();
		ST_CORE_ASSERT(!scene);
		auto camera = scene->GetRenderCamera();
		ST_CORE_ASSERT(!camera);

		glm::vec2 mouseWinPos = InputManager::Instance()->GetMousePosition();
		glm::vec2 winSize = WindowManager::Instance()->GetWindowSize();
		glm::vec2 scenePos = SceneUtils::WindowToScenePosition(winSize, mouseWinPos);
		*outPosition = SceneUtils::WindowToWorldPoint(camera, winSize, scenePos);

		return true;
	}

	void RegisterInputGlue()
	{
		ST_ADD_INTERNAL_CALL(Input_IsKeyDown);
		ST_ADD_INTERNAL_CALL(Input_IsKeyPressed);
		ST_ADD_INTERNAL_CALL(Input_IsKeyUp);
		ST_ADD_INTERNAL_CALL(Input_IsMouseDown);
		ST_ADD_INTERNAL_CALL(Input_IsMousePressed);
		ST_ADD_INTERNAL_CALL(Input_IsMouseUp);
		ST_ADD_INTERNAL_CALL(Input_GetMousePosition);
	}
}
