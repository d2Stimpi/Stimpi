#include "stpch.h"
#include "RuntimeLayer.h"

#include "Stimpi/Core/ProjectManager.h"
#include "Stimpi/Graphics/Renderer2D.h"
#include "Stimpi/Scene/SceneManager.h"

#include <stdexcept>

namespace Stimpi
{

	RuntimeLayer::RuntimeLayer()
	{
	}

	RuntimeLayer::~RuntimeLayer()
	{

	}

	void RuntimeLayer::OnAttach()
	{
		Renderer2D::Instance()->EnableLocalRendering(true);

		SceneManager::Instance()->RegisterOnSceneChangeListener([this]() { PlayActiveScene(); });
		if (!SceneManager::Instance()->LoadStartingScene())
			throw std::runtime_error(fmt::format("Failed to load the starting scene: {}", ProjectManager::GetActiveProject()->GetStartingScenePath().u8string()));
	}

	void RuntimeLayer::OnDetach()
	{

	}

	void RuntimeLayer::PlayActiveScene()
	{
		Renderer2D::Instance()->ClearScene();

		m_Scene = SceneManager::Instance()->GetActiveSceneRef();
		m_Scene->OnScenePlay();

		// There is no other camera in a game
		if (!m_Scene->GetRenderCamera())
			ST_ERROR("Scene {} has no main camera, nothing is shown", m_Scene->GetName());
	}

	void RuntimeLayer::Update(Timestep ts)
	{
		auto renderer = Renderer2D::Instance();
		renderer->StartFrame();
		{
			m_Scene->OnUpdate(ts);
		}
		renderer->EndFrame();
	}

	void RuntimeLayer::OnEvent(Event* e)
	{
		if (e->GetEventType() == Stimpi::EventType::WindowEvent)
		{
			auto* we = (Stimpi::WindowEvent*)e;
			if (we->GetType() == Stimpi::WindowEventType::WINDOW_EVENT_RESIZE)
			{
				Renderer2D::Instance()->ResizeCanvas(we->GetWidth(), we->GetHeight());
			}
		}

		// Pass events to the Scene
		m_Scene->OnEvent(e);
	}

}