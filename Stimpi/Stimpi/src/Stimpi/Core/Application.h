#pragma once

#include <memory>

#include "Stimpi/Core/Core.h"
#include "Stimpi/Core/Layer.h"
#include "Stimpi/Core/Window.h"
#include "Stimpi/Graphics/OpenGL.h"

namespace Stimpi
{
	class ScriptRuntime;

	class ST_API Application
	{
	public:
		Application();
		virtual ~Application();

		void Init();
		void Run();
		void Stop();

		void PushLayer(Layer* layer);
		void PushOverlay(Layer* layer);
		void PopLayer(Layer* layer);
	private:
		void RunFrame();
		void ProcessEvents();
	protected:
		std::unique_ptr<Window> m_Window;
		GLContext m_Context;
	private:
		std::unique_ptr<ScriptRuntime> m_ScriptRuntime;	// Before the layers, they can own scenes
		LayerStack m_LayerStack;
		bool m_Running{ true };

	};

	// Defined in Client app
	Application* CreateApplication();
}