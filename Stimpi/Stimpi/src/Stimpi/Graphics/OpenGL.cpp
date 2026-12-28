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
		SDL_GL_MakeCurrent(GetSDLWindow(window), s_GLcontext);
		SDL_GL_SetSwapInterval(1); // Enable vsync
#ifndef ST_PLATFORM_WEB
		gladLoadGL();
#endif
	}
}