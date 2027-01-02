#pragma once

#include <gtest/gtest.h>

#include <filesystem>

namespace StimpiTest
{
	// Creates projects in a temporary folder
	class ProjectTest : public testing::Test
	{
	protected:
		void SetUp() override;
		void TearDown() override;

		// Returns the path of the project file
		std::filesystem::path CreateProject(const std::string& name);
		void WriteFile(const std::filesystem::path& path, const std::string& content);

	protected:
		std::filesystem::path m_TestDir;
	};
}
