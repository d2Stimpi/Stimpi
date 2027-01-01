#include "stpch.h"
#include "Window.h"

#include "Stimpi/Graphics/Renderer2D.h"
#include "Stimpi/Utils/PlatformUtils.h"
#include "Stimpi/Core/Event.h"

#include "Stimpi/Platform/OpenGLTypes.h"

namespace Stimpi
{
	// Window type is selected
	auto s_WindowImplType = WindowType::SDL;

	WindowConfiguration s_WindowConfiguration;

	Window* Window::CreateAppWindow()
	{
		switch (s_WindowImplType)
		{
			case Stimpi::WindowType::None: { ST_CORE_WARN("WindowImpl: not supported"); return nullptr; }
			case Stimpi::WindowType::SDL: { return new WindowSDL(s_WindowConfiguration.m_WindowWidth, s_WindowConfiguration.m_WindowHeight); }
		}
		ST_CORE_ASSERT_MSG(true, "WindowImpl unknown!");
		return nullptr;
	}

	Stimpi::WindowConfiguration Window::GetWindowConfiguration()
	{
		return s_WindowConfiguration;
	}

	void Window::SetWindowConfiguration(const WindowConfiguration& config)
	{
		s_WindowConfiguration = config;
	}

	/* SDL Window */

	WindowSDL::WindowSDL(uint32_t w, uint32_t h) 
		: Window(w, h)
	{
		Init();
	}

	WindowSDL::~WindowSDL()
	{
		Deinit();
	}

	void WindowSDL::Init()
	{
		// Init SDL
		if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_TIMER | SDL_INIT_GAMECONTROLLER) != 0)
			throw std::runtime_error(fmt::format("Failed to initialize SDL: {}", SDL_GetError()));

		const char* glslVersion = "#version 330";
		SDL_GL_SetAttribute(SDL_GL_CONTEXT_FLAGS, 0);
#ifdef ST_PLATFORM_WEB
		// WebGL2
		SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
		SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
		SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
#else
		SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
		SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
		SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
#endif
		// From 2.0.18: Enable native IME.
#ifdef SDL_HINT_IME_SHOW_UI
		SDL_SetHint(SDL_HINT_IME_SHOW_UI, "1");
#endif
		// Create window with graphics context
		SDL_GL_SetAttribute(SDL_GL_SHARE_WITH_CURRENT_CONTEXT, 1);
		SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
		SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 24);
		SDL_GL_SetAttribute(SDL_GL_STENCIL_SIZE, 8);
#ifdef ST_PLATFORM_WEB
		// No HIGHDPI: with display scaling (125%) the canvas would get more pixels than the engine draws, leaving part of it black
		SDL_WindowFlags windowFlags = (SDL_WindowFlags)(SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE);
#else
		SDL_WindowFlags windowFlags = (SDL_WindowFlags)(SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI);
#endif
		if (s_WindowConfiguration.m_Fullscreen)
			windowFlags = (SDL_WindowFlags)(windowFlags | SDL_WINDOW_FULLSCREEN_DESKTOP);

		m_Window = SDL_CreateWindow(s_WindowConfiguration.m_Title.c_str(), SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, m_Width, m_Height, windowFlags);
		if (!m_Window)
			throw std::runtime_error(fmt::format("Failed to create the window: {}", SDL_GetError()));

		// Can be different from the requested size, ex: in fullscreen
		int width, height;
		SDL_GetWindowSize(m_Window, &width, &height);
		m_Width = s_WindowConfiguration.m_WindowWidth = width;
		m_Height = s_WindowConfiguration.m_WindowHeight = height;

		m_ID = SDL_GetWindowID(m_Window);

		// Enable processing System events
		uint8_t state = SDL_EventState(SDL_SYSWMEVENT, SDL_ENABLE);

		// Create a sub window class in order to capture ShellEvents
		ShellUtils::InitWindowSubclass(this);
	}

	void WindowSDL::Deinit()
	{
		SDL_DestroyWindow(m_Window);
		SDL_Quit();
	}

	bool WindowSDL::PollEvent(Event** e)
	{
		SDL_Event event;
		bool pending = SDL_PollEvent(&event);

		if (pending)
		{
			*e = EventFactory::EventCreate(event);
			if (*e != nullptr)
			{
				(*e)->SetRawSDLEvent(event);
			}
		}

		return pending;
	}


	void WindowSDL::GetWindowPosition(int* x, int* y)
	{
		SDL_GetWindowPosition(m_Window, x, y);
	}

	void WindowSDL::SwapWindow()
	{
		SDL_GL_SwapWindow(m_Window);
	}

	void WindowSDL::OnResizeEvent(uint32_t width, uint32_t height)
	{
		m_Width = width;
		m_Height = height;

		if (Renderer2D::Instance()->IsLocalRendering()) // Do not resize for editor rendering
			Renderer2D::Instance()->ResizeCanvas(width, height);
	}

	SDL_Window* GetSDLWindow(Window* window)
	{
		if (s_WindowImplType == WindowType::SDL)
		{
			return ((WindowSDL*)window)->GetSDLWindow();
		}
		else
		{
			ST_CORE_CRITICAL("GetSDLWindow: wrong window implementation type!");
			return nullptr;
		}
	}
}