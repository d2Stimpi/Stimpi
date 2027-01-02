#include <gtest/gtest.h>

#include "Stimpi/Asset/AssetManager.h"
#include "Stimpi/Graphics/Animation/AnimatedSprite.h"

using namespace Stimpi;

namespace StimpiTest
{
	class AnimatedSpriteTest : public testing::Test
	{
	protected:
		void SetUp() override
		{
			AssetHandle handle = AssetManager::GetEditorAssetManager()->GetAssetHandle(FilePath("animations/explosion01.anim"));
			m_Sprite.SetAnimation(handle);
			m_Animation = m_Sprite.GetAnimation();
			ASSERT_NE(m_Animation, nullptr);
			ASSERT_GT(m_Animation->GetFrames().size(), 2);
			ASSERT_NE(m_Sprite.GetSubTexture()->GetTexture(), nullptr);
		}

		// Updates for a bit longer than the duration of the frame
		void PlayFrame(size_t frame)
		{
			m_Sprite.Update(Timestep(m_Animation->GetFrames()[frame].m_Duration * 1000.0f + 0.01f));
		}

		void ExpectFrame(size_t frame)
		{
			float x = m_Animation->GetFrames()[frame].m_FramePosition.x / m_Sprite.GetSubTexture()->GetTexture()->GetWidth();
			EXPECT_FLOAT_EQ(m_Sprite.GetSubTexture()->GetUVMin().x, x) << "frame " << frame;
		}

		// Plays up to the start of the last frame, and expects every frame on the way
		void PlayToLastFrame(AnimationWrapMode wrapMode)
		{
			m_Sprite.SetWrapMode(wrapMode);
			m_Sprite.Start();
			for (size_t i = 0; i < LastFrame(); i++)
			{
				ExpectFrame(i);
				PlayFrame(i);
				EXPECT_EQ(m_Sprite.GetAnimationState(), AnimationState::RUNNING);
			}
			ExpectFrame(LastFrame());
		}

		size_t LastFrame() { return m_Animation->GetFrames().size() - 1; }

		AnimatedSprite m_Sprite;
		std::shared_ptr<Animation> m_Animation;
	};

	TEST_F(AnimatedSpriteTest, OnceCompletesAfterTheLastFrame)
	{
		PlayToLastFrame(AnimationWrapMode::ONCE);

		PlayFrame(LastFrame());
		EXPECT_EQ(m_Sprite.GetAnimationState(), AnimationState::COMPELETED);
		ExpectFrame(LastFrame());
	}

	TEST_F(AnimatedSpriteTest, StartReplaysACompletedAnimation)
	{
		PlayToLastFrame(AnimationWrapMode::ONCE);
		PlayFrame(LastFrame());
		ASSERT_EQ(m_Sprite.GetAnimationState(), AnimationState::COMPELETED);

		m_Sprite.Start();
		m_Sprite.Update(Timestep(0.0f));
		PlayToLastFrame(AnimationWrapMode::ONCE);
		PlayFrame(LastFrame());
		EXPECT_EQ(m_Sprite.GetAnimationState(), AnimationState::COMPELETED);
	}

	TEST_F(AnimatedSpriteTest, StartContinuesAPausedAnimation)
	{
		m_Sprite.Start();
		PlayFrame(0);
		m_Sprite.Pause();
		m_Sprite.Start();
		m_Sprite.Update(Timestep(0.0f));
		ExpectFrame(1);
	}

	TEST_F(AnimatedSpriteTest, ClampStaysOnTheLastFrame)
	{
		PlayToLastFrame(AnimationWrapMode::CLAMP);

		for (int i = 0; i < 3; i++)
		{
			PlayFrame(LastFrame());
			EXPECT_EQ(m_Sprite.GetAnimationState(), AnimationState::RUNNING);
			ExpectFrame(LastFrame());
		}
	}

	TEST_F(AnimatedSpriteTest, LoopingStartsAgain)
	{
		PlayToLastFrame(AnimationWrapMode::LOOPING);

		PlayFrame(LastFrame());
		EXPECT_EQ(m_Sprite.GetAnimationState(), AnimationState::RUNNING);
		ExpectFrame(0);
	}
}
