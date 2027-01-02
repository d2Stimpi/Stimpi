#include <gtest/gtest.h>

#include "Stimpi/Utils/SystemUtils.h"

#include <filesystem>
#include <fstream>

using namespace Stimpi;

namespace StimpiTest
{
	class FileSystemTest : public testing::Test
	{
	protected:
		void SetUp() override
		{
			m_TestDir = std::filesystem::temp_directory_path() / "StimpiFileSystemTest";
			std::filesystem::remove_all(m_TestDir);
			std::filesystem::create_directories(m_TestDir);
		}
		void TearDown() override { std::filesystem::remove_all(m_TestDir); }

		std::filesystem::path Write(const std::string& name, const std::string& content)
		{
			auto path = m_TestDir / name;
			std::ofstream(path, std::ios::binary) << content;
			return path;
		}

		std::filesystem::path m_TestDir;
	};

	TEST_F(FileSystemTest, HasSameContent)
	{
		// Binary, with a zero and line ends
		const std::string content("a\0b\r\nc", 6);
		auto first = Write("first.bin", content);

		EXPECT_TRUE(FileSystem::HasSameContent(first, first));
		EXPECT_TRUE(FileSystem::HasSameContent(first, Write("same.bin", content)));
		EXPECT_FALSE(FileSystem::HasSameContent(first, Write("same_size.bin", std::string("a\0b\r\nd", 6))));
		EXPECT_FALSE(FileSystem::HasSameContent(first, Write("longer.bin", content + "d")));
		EXPECT_TRUE(FileSystem::HasSameContent(Write("empty1.bin", ""), Write("empty2.bin", "")));
	}

	TEST_F(FileSystemTest, HasSameContentThrowsForAMissingFile)
	{
		auto file = Write("file.bin", "content");
		auto missing = m_TestDir / "missing.bin";

		EXPECT_THROW(FileSystem::HasSameContent(file, missing), std::filesystem::filesystem_error);
		EXPECT_THROW(FileSystem::HasSameContent(missing, file), std::filesystem::filesystem_error);
	}
}
