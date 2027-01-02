#include <gtest/gtest.h>

#include "Stimpi/Utils/ConfigFile.h"

#include <filesystem>
#include <fstream>

using namespace Stimpi;

namespace StimpiTest
{
	class ConfigFileTest : public testing::Test
	{
	protected:
		void SetUp() override { m_Path = std::filesystem::temp_directory_path() / "StimpiConfigFileTest.ini"; }
		void TearDown() override { std::filesystem::remove(m_Path); }

		bool Load(const std::string& content)
		{
			std::ofstream(m_Path, std::ios::binary) << content;
			return m_Config.Load(m_Path);
		}

		std::filesystem::path m_Path;
		ConfigFile m_Config;
	};

	TEST_F(ConfigFileTest, Load)
	{
		ASSERT_TRUE(Load("\xEF\xBB\xBF; comment\r\n[Game]\r\nName = My = Game \r\n\r\n# comment\r\n[Window]\r\nWidth=800\r\nFullscreen=TRUE\r\nVSync=0"));
		EXPECT_EQ(m_Config.GetString("Game", "Name", ""), "My = Game");
		EXPECT_EQ(m_Config.GetInt("Window", "Width", 1), 800);
		EXPECT_TRUE(m_Config.GetBool("Window", "Fullscreen", false));
		EXPECT_FALSE(m_Config.GetBool("Window", "VSync", true));
	}

	TEST_F(ConfigFileTest, MissingFile)
	{
		EXPECT_FALSE(m_Config.Load(m_Path));
		EXPECT_EQ(m_Config.GetInt("Window", "Width", 1280), 1280);
	}

	TEST_F(ConfigFileTest, DefaultsForMissingAndInvalidValues)
	{
		ASSERT_TRUE(Load("no separator\n[Window]\nWidth=12px\nHeight=99999999999999\nVSync=maybe\nEmpty=\n"));
		EXPECT_EQ(m_Config.GetInt("Window", "Width", 1280), 1280);
		EXPECT_EQ(m_Config.GetInt("Window", "Height", 720), 720);
		EXPECT_EQ(m_Config.GetInt("Window", "Empty", 5), 5);
		EXPECT_EQ(m_Config.GetInt("Window", "Missing", 6), 6);
		EXPECT_EQ(m_Config.GetString("Missing", "Width", "default"), "default");
		EXPECT_TRUE(m_Config.GetBool("Window", "VSync", true));
	}

	TEST_F(ConfigFileTest, SaveAndLoad)
	{
		m_Config.Set("Editor", "LastProject", "C:/My Games/Game.d2sproj");
		m_Config.Set("Window", "Width", "640");
		ASSERT_TRUE(m_Config.Save(m_Path));

		ConfigFile loaded;
		ASSERT_TRUE(loaded.Load(m_Path));
		EXPECT_EQ(loaded.GetString("Editor", "LastProject", ""), "C:/My Games/Game.d2sproj");
		EXPECT_EQ(loaded.GetInt("Window", "Width", 0), 640);
	}
}
