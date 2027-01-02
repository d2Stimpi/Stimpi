#pragma once

#include "Stimpi/Core/Layer.h"
#include "Stimpi/Scene/Scene.h"

namespace Stimpi
{
	// Plays the game, starting with the starting scene of the project
	class RuntimeLayer : public Layer
	{
	public:
		RuntimeLayer();
		~RuntimeLayer();

		void OnAttach() override;
		void OnDetach() override;
		void Update(Timestep ts) override;
		void OnEvent(Event* e) override;

	private:
		void PlayActiveScene();

	private:
		std::shared_ptr<Scene> m_Scene;
	};
}
