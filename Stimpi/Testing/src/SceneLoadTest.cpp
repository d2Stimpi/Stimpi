#include <gtest/gtest.h>

#include "Stimpi/Scene/Camera.h"
#include "Stimpi/Scene/Component.h"
#include "Stimpi/Scene/Entity.h"
#include "Stimpi/Core/Runtime.h"
#include "Stimpi/Scene/SceneManager.h"

#include <filesystem>
#include <fstream>

using namespace Stimpi;

namespace StimpiTest
{
	class SceneLoadTest : public testing::Test
	{
	protected:
		void SetUp() override
		{
			m_PreviousMode = Runtime::GetRuntimeMode();
			m_Path = (std::filesystem::temp_directory_path() / "StimpiSceneLoadTest.d2s").string();
			SceneManager::Instance()->NewScene();
			SceneManager::Instance()->GetActiveScene()->CreateEntity("Unsaved");
		}
		void TearDown() override
		{
			std::filesystem::remove(m_Path);
			std::filesystem::remove("tmp.d2s");
			SceneManager::Instance()->NewScene();
			Runtime::SetRuntimeMode(m_PreviousMode);
		}

		bool Load(const std::string& content)
		{
			std::ofstream(m_Path) << content;
			return SceneManager::Instance()->LoadScene(m_Path);
		}

		static std::string Read(const std::string& path)
		{
			std::ifstream file(path);
			return { std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>() };
		}

		std::string m_Path;
		RuntimeMode m_PreviousMode = RuntimeMode::APPLICATION;
	};

	// Saving the active scene must not overwrite a file that couldn't be read
	TEST_F(SceneLoadTest, FailureKeepsTheActiveScene)
	{
		auto scene = SceneManager::Instance()->GetActiveScene();

		EXPECT_FALSE(SceneManager::Instance()->LoadScene(m_Path));	// missing
		for (auto content : { "Scene: [", "text", "Other: 1", "Scene:\n  Entity:\n    UUIDComponent:\n      UUID: abc\n    TagComponent:\n      Tag: A\n" })
		{
			EXPECT_FALSE(Load(content)) << content;
			EXPECT_EQ(SceneManager::Instance()->GetActiveScene(), scene);
			EXPECT_TRUE(SceneManager::Instance()->GetActiveScenePath().string().empty());
		}
	}

	TEST_F(SceneLoadTest, FailureWithoutActiveSceneUsesAnEmptyOne)
	{
		SceneManager::Instance()->CloseScene();
		EXPECT_FALSE(Load("Scene: ["));
		EXPECT_NE(SceneManager::Instance()->GetActiveScene(), nullptr);
		EXPECT_TRUE(SceneManager::Instance()->GetActiveScenePath().string().empty());
	}

	TEST_F(SceneLoadTest, SaveAndLoad)
	{
		SceneManager::Instance()->SaveScene(m_Path);
		ASSERT_TRUE(SceneManager::Instance()->LoadScene(m_Path));
		Entity entity = SceneManager::Instance()->GetActiveScene()->FindentityByName("Unsaved");
		EXPECT_EQ(entity.GetComponent<TagComponent>().m_Tag, "Unsaved");
		EXPECT_EQ(SceneManager::Instance()->GetActiveScenePath().string(), FilePath(m_Path).string());
	}

	TEST_F(SceneLoadTest, UnsavedChanges)
	{
		Runtime::SetRuntimeMode(RuntimeMode::EDITOR);
		SceneManager::Instance()->SaveScene(m_Path);
		ASSERT_TRUE(SceneManager::Instance()->LoadScene(m_Path));
		EXPECT_FALSE(SceneManager::Instance()->HasUnsavedChanges());
		SceneManager::Instance()->GetActiveScene()->CreateEntity("New");
		EXPECT_TRUE(SceneManager::Instance()->HasUnsavedChanges());
		SceneManager::Instance()->SaveScene(m_Path);
		EXPECT_FALSE(SceneManager::Instance()->HasUnsavedChanges());

		// Play and stop
		ASSERT_TRUE(SceneManager::Instance()->SaveScene("tmp.d2s"));
		SceneManager::Instance()->GetActiveScene()->CreateEntity("Spawned");
		ASSERT_TRUE(SceneManager::Instance()->LoadScene("tmp.d2s"));
		EXPECT_FALSE(SceneManager::Instance()->HasUnsavedChanges());

		// The path and the changes stay if it can't be saved, here because it is a folder
		SceneManager::Instance()->GetActiveScene()->CreateEntity("Other");
		EXPECT_FALSE(SceneManager::Instance()->SaveScene(std::filesystem::temp_directory_path().string()));
		EXPECT_EQ(SceneManager::Instance()->GetActiveScenePath().string(), FilePath(m_Path).string());
		EXPECT_TRUE(SceneManager::Instance()->HasUnsavedChanges());

		SceneManager::Instance()->NewScene();
		EXPECT_TRUE(SceneManager::Instance()->HasUnsavedChanges());
	}

	TEST_F(SceneLoadTest, SavingAnUnchangedSceneKeepsItsFile)
	{
		// Has entities with several animations
		ASSERT_TRUE(SceneManager::Instance()->LoadScene("../assets/scenes/Demo/DemoScene.d2s"));
		ASSERT_TRUE(SceneManager::Instance()->SaveScene(m_Path));
		std::string saved = Read(m_Path);
		ASSERT_FALSE(saved.empty());
		ASSERT_TRUE(SceneManager::Instance()->LoadScene(m_Path));
		ASSERT_TRUE(SceneManager::Instance()->SaveScene(m_Path));
		EXPECT_EQ(Read(m_Path), saved);
	}

	TEST_F(SceneLoadTest, RenderCameraIsNotUsedAfterItIsRemoved)
	{
		auto scene = SceneManager::Instance()->GetActiveScene();
		auto camera = std::make_shared<Camera>(0.0f, 128.0f, 0.0f, 72.0f);
		auto entity = scene->CreateEntity("Camera");
		entity.AddComponent<CameraComponent>(camera, true);

		scene->OnScenePlay();
		EXPECT_EQ(scene->GetRenderCamera(), camera.get());
		entity.RemoveComponent<CameraComponent>();
		EXPECT_EQ(scene->GetRenderCamera(), nullptr);
		scene->OnSceneStop();
	}
}
