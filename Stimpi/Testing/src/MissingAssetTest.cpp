#include <gtest/gtest.h>

#include "Stimpi/Graphics/Material.h"
#include "Stimpi/Graphics/SubTexture.h"
#include "Stimpi/Scene/Component.h"

using namespace Stimpi;

namespace StimpiTest
{
	// A game with a missing asset has to keep running
	static constexpr UUIDType s_UnknownHandle = 42;

	TEST(MissingAssetTest, Material)
	{
		EXPECT_FALSE(Material(s_UnknownHandle).IsValid());
		EXPECT_FALSE(Material(0).IsValid());
	}

	TEST(MissingAssetTest, SubTexture)
	{
		SubTexture subTexture(s_UnknownHandle, { 0.0f, 0.0f }, { 1.0f, 1.0f });
		subTexture.SetSubRegion({ 0.0f, 0.0f }, { 1.0f, 1.0f });
		subTexture.SetSubRegion(1);
		EXPECT_EQ(subTexture.GetTexture(), nullptr);
	}

	TEST(MissingAssetTest, AnimatedSpriteComponent)
	{
		AnimatedSpriteComponent component(YAML::Load("DefaultAnimationHandle: 42\nAnimations:\n  Animation:\n    AnimationHandle: 42\nShader: 42\n"));
		EXPECT_TRUE(component.m_Animations.empty());
		EXPECT_EQ(component.GetActiveAnimationName(), "");
	}
}
