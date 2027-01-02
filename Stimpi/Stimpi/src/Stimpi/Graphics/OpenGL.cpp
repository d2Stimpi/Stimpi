#include "stpch.h"
#include "OpenGL.h"

#include "Stimpi/Platform/OpenGLTypes.h"

#include "Stimpi/Log.h"

namespace Stimpi
{
	GLContext::~GLContext()
	{
		SDL_GL_DeleteContext(s_GLcontext);
	}

	void GLContext::CreateContext(Window* window)
	{
		s_GLcontext = SDL_GL_CreateContext(GetSDLWindow(window));
		if (!s_GLcontext)
			throw std::runtime_error(fmt::format("The graphics card or its driver doesn't support OpenGL 3.3: {}", SDL_GetError()));
		SDL_GL_MakeCurrent(GetSDLWindow(window), s_GLcontext);
		SDL_GL_SetSwapInterval(Window::GetWindowConfiguration().m_VSync ? 1 : 0);
#ifndef ST_PLATFORM_WEB
		if (!gladLoadGL())
			throw std::runtime_error("Failed to load OpenGL");
#endif
	}
}