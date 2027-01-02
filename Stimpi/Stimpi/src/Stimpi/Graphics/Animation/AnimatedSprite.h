#pragma once

#include "Stimpi/Core/Core.h"

#include "Stimpi/Graphics/Animation/Animation.h"
#include "Stimpi/Core/Timestep.h"

#include <glm/glm.hpp>

/**
 *  TODO: fix drawing animating sprite from a sprite sheet, currently not correctly supported
 * 
 *  TODO: add WrapModes: ClampForever, Once, Loop
 */

namespace Stimpi
{
	enum class AnimationState { RUNNING = 0, PAUSED, STOPPED, COMPELETED };	// Stopped - start form 0 frame; COMPELETED - used for maintaning correct UI data
	enum class AnimationWrapMode { ONCE = 0, LOOPING, CLAMP };	// Clamp - show last frame when animation is complete

	class ST_API AnimatedSprite
	{
	public:
		AnimatedSprite();
		AnimatedSprite(AssetHandle animationHandle);

		void SetAnimation(AssetHandle animationHandle);
		std::shared_ptr<Animation> GetAnimation();
		AssetHandle GetAnimationHandle() { return m_AnimationHandle; }
		
		void Update(Timestep ts);
		void SetCurrentFrame(uint32_t frame);
		void SetLooping(bool looping) { looping ? m_WrapMode = AnimationWrapMode::LOOPING : m_WrapMode = AnimationWrapMode::ONCE; }
		bool GetLooping() { return m_WrapMode == AnimationWrapMode::LOOPING; }

		void SetPlaybackSpeed(float speed) { m_PlaybackSpeed = speed; }
		float GetPlaybackSpeed() { return m_PlaybackSpeed; }

		void Stop() { m_State = AnimationState::STOPPED; m_CurrentFrame = 0; m_TimeElapsed = 0.0f; }
		void Start()
		{
			// A completed animation plays again from the first frame, a paused one continues
			if (m_State == AnimationState::COMPELETED)
				Stop();
			m_State = AnimationState::RUNNING;
		}
		void Pause() { m_State = AnimationState::PAUSED; }

		AnimationState GetAnimationState() { return m_State; }
		AnimationWrapMode GetWrapMode() { return m_WrapMode; }
		void SetWrapMode(AnimationWrapMode wrapMode) { m_WrapMode = wrapMode; }

		SubTexture* GetSubTexture();

	private:
		AssetHandle m_AnimationHandle;
		std::shared_ptr<SubTexture> m_SubTexture;

		AnimationState m_State = AnimationState::STOPPED;
		AnimationWrapMode m_WrapMode = AnimationWrapMode::ONCE;
		float m_PlaybackSpeed = 1.0f;

		// data determined from used Animation
		uint32_t m_FramesCount = 0;

		// time and frame tracking data
		float m_TimeElapsed = 0.0f;
		float m_FrameDuration = 0.0f;
		uint32_t m_CurrentFrame = 0;

	};
}