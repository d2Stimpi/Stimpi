#include "stpch.h"
#include "Application.h"

#include "Stimpi/Log.h"
#include "Stimpi/Core/Layer.h"

#include "Stimpi/Core/EventQueue.h"
#include "Stimpi/Core/InputManager.h"
#include "Stimpi/Core/WindowManager.h"
#include "Stimpi/Core/Time.h"
#include "Stimpi/Utils/ThreadPool.h"

#include "Stimpi/Scene/SceneManager.h"
#include "Stimpi/Scripting/ScriptRuntime.h"
#include "Stimpi/VisualScripting/NNodeMethodRegistry.h"

#ifdef ST_PLATFORM_WEB
	#include <emscripten.h>
#endif

namespace Stimpi
{
	Application::Application()
	{
		Init();
	}

	Application::~Application()
	{
		// Scenes have to be destroyed before the script runtime. The layers release theirs in ~LayerStack
		SceneManager::Instance()->CloseScene();
	}

	void Application::Init()
	{
		m_Window.reset(Window::CreateAppWindow());
		m_Context.CreateContext(m_Window.get());

		WindowManager::Instance()->SetActiveWindow(m_Window.get());

		m_ScriptRuntime = std::make_unique<ScriptRuntime>();

		// Create resource loader thread pool
		ThreadPool::InitThreadPools();

		// Node methods for Visual Scripting
		NNodeMethodRegistry::PopulateMethods();
	}

	void Application::Run()
	{
		ST_CORE_INFO("Application Run!");

#ifdef ST_PLATFORM_WEB
		// The browser must not be blocked: it calls the function once per screen refresh, and Run returns immediately
		Time::Instance()->FrameBegin();
		emscripten_set_main_loop_arg([](void* arg)
		{
			auto* app = static_cast<Application*>(arg);

			// The browser sets the frame rate, so a frame lasts from one call to the next
			Time::Instance()->FrameEnd();
			Time::Instance()->FrameBegin();

			app->RunFrame();

			if (!app->m_Running)
			{
				emscripten_cancel_main_loop();
				delete app;	// Nothing else does it, see WebMain.cpp
			}
		}, this, 0, false);
#else
		while (m_Running)
		{
			// Time measure - Start of frame
			Time::Instance()->FrameBegin();

			RunFrame();

			// Time measure - End of frame
			Time::Instance()->FPSCapDelay();
			Time::Instance()->FrameEnd();

			m_Window->SwapWindow();
		};
#endif
	}

	void Application::Stop()
	{
		m_Running = false;
		ST_CORE_INFO("Stopping Application!");
	}

	void Application::PushLayer(Layer* layer)
	{
		m_LayerStack.AttachLayer(layer);
	}

	void Application::PushOverlay(Layer* layer)
	{
		m_LayerStack.AttachOverlay(layer);
	}

	void Application::PopLayer(Layer* layer)
	{
		m_LayerStack.DetachLayer(layer);
	}

	/* Private methods */
	void Application::RunFrame()
	{
		Timestep ts = Time::Instance()->DeltaTime();

		// Read and consume all events
		ProcessEvents();
		m_ScriptRuntime->Update();

		m_LayerStack.Update(ts);

		// Clear all KeyboardEvents this game loop
		InputManager::Instance()->ClearEvents();
	}

	void Application::ProcessEvents()
	{
		Event* event;
		while (m_Window->PollEvent(&event))
		{
			if (event != nullptr)
			{
				EventDispatcher<WindowEvent> dispatcher;
				dispatcher.Dispatch(event, [&](WindowEvent* e) -> bool {
					if (e->GetType() == WindowEventType::WINDOW_EVENT_QUIT)
					{
						Stop();
						return true;
					}
					// The Editor has more windows, ex: detached panels
					if (e->GetType() == WindowEventType::WINDOW_EVENT_RESIZE && e->GetRawSDLEvent()->window.windowID == m_Window->GetID())
					{
						m_Window->OnResizeEvent(e->GetWidth(), e->GetHeight());
					}
					return false;
				});

				EventDispatcher<KeyboardEvent> keyboardDispatcher;
				keyboardDispatcher.Dispatch(event, [&](KeyboardEvent* e) -> bool {
					InputManager::Instance()->AddEvent(*e);
					return InputManager::Instance()->HandleKeyboardEvent(*e);
				});

				EventDispatcher<MouseEvent> mouseDispatcher;
				mouseDispatcher.Dispatch(event, [&](MouseEvent* e) -> bool {
					InputManager::Instance()->AddEvent(*e);
					return InputManager::Instance()->HandleMouseEvent(*e);
				});

				m_LayerStack.OnEvent(event);

				// Manually delete the processed event
				delete event;
				event = nullptr;
			}
		}
	}
}