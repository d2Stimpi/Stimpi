#include "ProjectTest.h"

#include "Stimpi/Asset/TextureImporter.h"
#include "Stimpi/Core/ProjectManager.h"
#include "Stimpi/Graphics/ShaderRegistry.h"
#include "Stimpi/Utils/SystemUtils.h"
#include "Stimpi/Utils/YamlUtils.h"
#include "Stimpi/VisualScripting/ExecTreeRegistry.h"

#include <fstream>

using namespace Stimpi;

namespace StimpiTest
{
	// Project::Save only writes the asset registry in editor mode
	class EditorModeScope
	{
	public:
		EditorModeScope() : m_PreviousMode(Runtime::GetRuntimeMode()) { Runtime::SetRuntimeMode(RuntimeMode::EDITOR); }
		~EditorModeScope() { Runtime::SetRuntimeMode(m_PreviousMode); }

	private:
		RuntimeMode m_PreviousMode;
	};

	static const FilePath s_ShaderPath = "shaders/project_test.shader";

	void ProjectTest::SetUp()
	{
		m_TestDir = std::filesystem::temp_directory_path() / "StimpiProjectTest";
		std::filesystem::remove_all(m_TestDir);
		std::filesystem::create_directories(m_TestDir);
	}

	void ProjectTest::TearDown()
	{
		std::filesystem::remove_all(m_TestDir);
	}

	std::filesystem::path ProjectTest::CreateProject(const std::string& name)
	{
		auto dir = m_TestDir / name;
		std::filesystem::create_directories(dir / "assets" / "textures");
		std::filesystem::create_directories(dir / "resources");

		auto projectFile = dir / (name + ".d2sproj");
		WriteFile(projectFile,
			"Project:\n"
			"  Name: " + name + "\n"
			"  StartingScene: Start.d2s\n"
			"  AssetsSubDir: assets\n"
			"  SortingLayers:\n"
			"    Layer:\n"
			"      Name: Background\n"
			"    Layer:\n"
			"      Name: Default\n");
		WriteFile(dir / "resources" / (name + "_Registry.d2ar"),
			"AssetRegistry:\n"
			"  Asset:\n"
			"    Handle: 1234567\n"
			"    Metadata:\n"
			"      AssetType: SHADER\n"
			"      FilePath: " + s_ShaderPath.string() + "\n");
		return projectFile;
	}

	void ProjectTest::WriteFile(const std::filesystem::path& path, const std::string& content)
	{
		std::ofstream file(path);
		file << content;
		ASSERT_TRUE(file.good()) << path;
	}

	TEST_F(ProjectTest, Load)
	{
		auto project = Project::Load(CreateProject("First"));
		ASSERT_NE(project, nullptr);

		EXPECT_EQ(project->GetConfig().m_Name, "First");
		EXPECT_EQ(project->GetProjectDir(), m_TestDir / "First");
		EXPECT_EQ(project->GetAssetsDir(), m_TestDir / "First" / "assets");
		EXPECT_EQ(project->GetStartingScenePath(), m_TestDir / "First" / "assets" / "scenes" / "Start.d2s");
		EXPECT_EQ(project->GetSortingLayers().size(), 2);
		EXPECT_EQ(project->GetDefaultSortingLayerIndex(), 1);
		EXPECT_EQ(project->GetEditorAssetManager()->GetAssetRegistry().size(), 1);
		EXPECT_TRUE(project->GetEditorAssetManager()->IsAssetRegistered(s_ShaderPath));
	}

	TEST_F(ProjectTest, MovedProject)
	{
		auto projectFile = CreateProject("First");
		// Written by older versions, and still exists
		WriteFile(projectFile, "Project:\n  Name: First\n  ProjectDir: " + m_TestDir.generic_string() + "/First\n  AssetsSubDir: assets\n");
		std::filesystem::copy(m_TestDir / "First", m_TestDir / "Copy", std::filesystem::copy_options::recursive);

		auto project = Project::Load(m_TestDir / "Copy" / "First.d2sproj");
		ASSERT_NE(project, nullptr);
		EXPECT_EQ(project->GetProjectDir(), m_TestDir / "Copy");

		// Relative path, with another working directory after loading
		auto workingDir = std::filesystem::current_path();
		std::filesystem::current_path(m_TestDir / "Copy" / "assets");
		project = Project::Load("../First.d2sproj");
		std::filesystem::current_path(workingDir);
		ASSERT_NE(project, nullptr);
		EXPECT_EQ(project->GetProjectDir(), m_TestDir / "Copy");
	}

	TEST_F(ProjectTest, LoadWithoutRegistry)
	{
		auto projectFile = CreateProject("First");
		std::filesystem::remove(m_TestDir / "First" / "resources" / "First_Registry.d2ar");

		auto project = Project::Load(projectFile);
		ASSERT_NE(project, nullptr);
		EXPECT_TRUE(project->GetEditorAssetManager()->GetAssetRegistry().empty());
	}

	TEST_F(ProjectTest, LoadFailure)
	{
		EXPECT_EQ(Project::Load(m_TestDir / "Missing.d2sproj"), nullptr);

		auto projectFile = CreateProject("Broken");
		WriteFile(projectFile, "Scene:\n  Name: Broken\n");
		EXPECT_EQ(Project::Load(projectFile), nullptr);
		WriteFile(projectFile, "Project: {Name: [");
		EXPECT_EQ(Project::Load(projectFile), nullptr);

		projectFile = CreateProject("BrokenRegistry");
		WriteFile(m_TestDir / "BrokenRegistry" / "resources" / "BrokenRegistry_Registry.d2ar", "AssetRegistry: {Asset: [");
		EXPECT_EQ(Project::Load(projectFile), nullptr);

		projectFile = CreateProject("NoAssets");
		std::filesystem::remove_all(m_TestDir / "NoAssets" / "assets");
		EXPECT_EQ(Project::Load(projectFile), nullptr);
	}

	TEST_F(ProjectTest, ProjectsAreIndependent)
	{
		auto activeProject = ProjectManager::GetActiveProject();
		auto shaderNames = ShaderRegistry::GetShaderNames();

		auto first = Project::Load(CreateProject("First"));
		auto second = Project::Load(CreateProject("Second"));
		ASSERT_NE(first, nullptr);
		ASSERT_NE(second, nullptr);

		first->GetEditorAssetManager()->RegisterAsset({ AssetType::TEXTURE, "textures/first.png" });
		first->GetPhysicsConfig().m_GravityForce = { 1.0f, 2.0f };

		EXPECT_EQ(first->GetEditorAssetManager()->GetAssetRegistry().size(), 2);
		EXPECT_EQ(second->GetEditorAssetManager()->GetAssetRegistry().size(), 1);
		EXPECT_NE(second->GetPhysicsConfig().m_GravityForce, first->GetPhysicsConfig().m_GravityForce);

		// Loading doesn't affect the active project
		EXPECT_EQ(ProjectManager::GetActiveProject(), activeProject);
		EXPECT_EQ(ShaderRegistry::GetShaderNames(), shaderNames);
		EXPECT_FALSE(activeProject->GetEditorAssetManager()->IsAssetRegistered(s_ShaderPath));
	}

	TEST_F(ProjectTest, OpenWhileAnotherIsActive)
	{
		auto activeProject = ProjectManager::GetActiveProject();
		ASSERT_NE(activeProject, nullptr);

		EXPECT_FALSE(ProjectManager::OpenProject(CreateProject("First")));
		EXPECT_EQ(ProjectManager::GetActiveProject(), activeProject);
	}

	TEST_F(ProjectTest, SaveAndLoad)
	{
		auto projectFile = CreateProject("First");
		auto project = Project::Load(projectFile);
		ASSERT_NE(project, nullptr);

		project->GetPhysicsConfig().m_GravityForce = { 1.0f, -9.5f };
		AssetHandle handle = project->GetEditorAssetManager()->RegisterAsset({ AssetType::TEXTURE, "textures/saved.png" });
		{
			EditorModeScope editorMode;
			ASSERT_TRUE(project->Save());
		}

		auto loaded = Project::Load(projectFile);
		ASSERT_NE(loaded, nullptr);
		EXPECT_EQ(loaded->GetConfig().m_Name, "First");
		EXPECT_EQ(loaded->GetProjectDir(), project->GetProjectDir());
		EXPECT_EQ(loaded->GetPhysicsConfig().m_GravityForce, glm::vec2(1.0f, -9.5f));
		EXPECT_EQ(loaded->GetSortingLayers().size(), 2);
		EXPECT_EQ(loaded->GetEditorAssetManager()->GetAssetRegistry().size(), 2);
		EXPECT_EQ(loaded->GetEditorAssetManager()->GetAssetHandle(FilePath("textures/saved.png")), handle);
		EXPECT_EQ(loaded->GetEditorAssetManager()->GetAssetMetadata(handle).m_Type, AssetType::TEXTURE);
	}

	TEST_F(ProjectTest, SaveWithoutProjectFileAccess)
	{
		auto projectFile = CreateProject("First");
		auto project = Project::Load(projectFile);
		ASSERT_NE(project, nullptr);
		AssetHandle handle = project->GetEditorAssetManager()->RegisterAsset({ AssetType::TEXTURE, "textures/saved.png" });

		// Windows makes a file read-only when nobody may write it
		const auto writeAccess = std::filesystem::perms::owner_write | std::filesystem::perms::group_write | std::filesystem::perms::others_write;
		std::filesystem::permissions(projectFile, writeAccess, std::filesystem::perm_options::remove);
		{
			EditorModeScope editorMode;
			EXPECT_FALSE(project->Save());
		}
		std::filesystem::permissions(projectFile, writeAccess, std::filesystem::perm_options::add);

		// The asset registry is saved anyway
		auto loaded = Project::Load(projectFile);
		ASSERT_NE(loaded, nullptr);
		EXPECT_EQ(loaded->GetEditorAssetManager()->GetAssetHandle(FilePath("textures/saved.png")), handle);
	}

	TEST_F(ProjectTest, RegistryHasRelativePaths)
	{
		auto project = Project::Load(CreateProject("First"));
		ASSERT_NE(project, nullptr);
		auto assets = project->GetEditorAssetManager();
		WriteFile(project->GetAssetsDir() / "textures" / "inside.png", "inside");

		AssetHandle handle = assets->RegisterAsset({ AssetType::TEXTURE, project->GetAssetsDir() / "textures" / "inside.png" });
		ASSERT_NE(handle, INVALID_ASSET_HANDLE);
		EXPECT_EQ(assets->GetAssetMetadata(handle).m_FilePath.string(), std::filesystem::path("textures/inside.png").make_preferred().string());

#ifdef _WIN32
		EXPECT_EQ(TextureImporter::ImportTextureFile(*assets, project->GetAssetsDir() / "Textures" / "INSIDE.png"), handle);
#endif
		// The same file gets the same handle, for each spelling of its path
		size_t count = assets->GetAssetRegistry().size();
		EXPECT_EQ(assets->RegisterAsset({ AssetType::TEXTURE, "textures/inside.png" }), handle);
		EXPECT_EQ(TextureImporter::ImportTextureFile(*assets, project->GetAssetsDir() / "textures" / "inside.png"), handle);
		EXPECT_TRUE(assets->IsAssetRegistered(project->GetAssetsDir() / "textures" / "inside.png"));
		EXPECT_EQ(assets->GetAssetRegistry().size(), count);

		WriteFile(m_TestDir / "outside.png", "outside");
		EXPECT_EQ(assets->RegisterAsset({ AssetType::TEXTURE, m_TestDir / "outside.png" }), INVALID_ASSET_HANDLE);
		EXPECT_EQ(assets->GetAssetRegistry().size(), count);
	}

	TEST_F(ProjectTest, ImportTextureCopiesToTheAssetsFolder)
	{
		auto project = Project::Load(CreateProject("First"));
		ASSERT_NE(project, nullptr);
		auto assets = project->GetEditorAssetManager();
		auto outside = m_TestDir / "outside.png";

		WriteFile(outside, "first");
		AssetHandle first = TextureImporter::ImportTextureFile(*assets, outside);
		ASSERT_NE(first, INVALID_ASSET_HANDLE);
		EXPECT_TRUE(std::filesystem::exists(project->GetAssetsDir() / "textures" / "outside.png"));
		EXPECT_TRUE(std::filesystem::exists(outside));

		// Importing it again doesn't make another copy
		EXPECT_EQ(TextureImporter::ImportTextureFile(*assets, outside), first);

		// Another texture with the same name doesn't replace the first one
		WriteFile(outside, "other");
		AssetHandle other = TextureImporter::ImportTextureFile(*assets, outside);
		ASSERT_NE(other, INVALID_ASSET_HANDLE);
		EXPECT_NE(other, first);
		EXPECT_EQ(assets->GetAssetMetadata(other).m_FilePath.GetFileName(), "outside_1.png");
		EXPECT_EQ(assets->GetAssetMetadata(first).m_FilePath.GetFileName(), "outside.png");

		EXPECT_EQ(TextureImporter::ImportTextureFile(*assets, m_TestDir / "missing.png"), INVALID_ASSET_HANDLE);
	}

	TEST_F(ProjectTest, AbsolutePathsInOldRegistry)
	{
		auto projectFile = CreateProject("First");
		auto texture = m_TestDir / "First" / "assets" / "textures" / "old.png";
		WriteFile(texture, "old");
		WriteFile(m_TestDir / "First" / "resources" / "First_Registry.d2ar",
			"AssetRegistry:\n"
			"  Asset:\n"
			"    Handle: 77\n"
			"    Metadata:\n"
			"      AssetType: TEXTURE\n"
			"      FilePath: " + texture.generic_string() + "\n");

		auto project = Project::Load(projectFile);
		ASSERT_NE(project, nullptr);
		EXPECT_EQ(project->GetEditorAssetManager()->GetAssetHandle(FilePath("textures/old.png")), 77);
	}

	TEST_F(ProjectTest, LoadGame)
	{
		auto projectFile = CreateProject("First");
		auto gameDir = m_TestDir / "Game";
		std::filesystem::create_directories(gameDir / "data" / "assets" / "scenes");
		std::filesystem::copy_file(projectFile, ProjectPaths::GetGameProjectFile(gameDir));
		std::filesystem::copy_file(m_TestDir / "First" / "resources" / "First_Registry.d2ar", ProjectPaths::ForGame(gameDir).m_RegistryFile);

		auto project = Project::LoadGame(gameDir);
		ASSERT_NE(project, nullptr);
		EXPECT_EQ(project->GetAssetsDir(), gameDir / "data" / "assets");
		EXPECT_EQ(project->GetStartingScenePath(), gameDir / "data" / "assets" / "scenes" / "Start.d2s");
		EXPECT_TRUE(project->GetEditorAssetManager()->IsAssetRegistered(s_ShaderPath));

		// Loading doesn't change which files of the engine are used
		EXPECT_EQ(EnginePaths::Get().m_ShadersDir, EnginePaths::ForEditor().m_ShadersDir);

		EXPECT_EQ(Project::LoadGame(m_TestDir / "First"), nullptr);
	}

	// A game in Program Files can't write to its own folder
	TEST_F(ProjectTest, LoadingGraphsDoesNotWrite)
	{
		auto graph = m_TestDir / "2222.egh";
		WriteFile(graph, "# not written by the serializer\nParams: ~\n");
		ExecTreeRegistry::LoadProjectExecTrees(m_TestDir);

		std::ifstream file(graph);
		std::string line;
		std::getline(file, line);
		EXPECT_EQ(line, "# not written by the serializer");
		EXPECT_NE(ExecTreeRegistry::GetExecTree(2222), nullptr);
	}

	TEST_F(ProjectTest, BrokenGraphFiles)
	{
		WriteFile(m_TestDir / "1111.egh", "Params: [");
		WriteFile(m_TestDir / "99999999999999999999999999.egh", "Params: ~");
		WriteFile(m_TestDir / "name.egh", "Params: ~");

		EXPECT_NO_THROW(ExecTreeRegistry::LoadProjectExecTrees(m_TestDir));
		EXPECT_EQ(ExecTreeRegistry::GetExecTree(1111), nullptr);
	}

	TEST_F(ProjectTest, WriteToFile)
	{
		EXPECT_TRUE(FileSystem::WriteToFile(m_TestDir / "a.yaml", "Value: 1"));
		EXPECT_TRUE(FileSystem::WriteToFile(m_TestDir / "b.yaml", "Value: 2"));
		EXPECT_TRUE(FileSystem::WriteToFile(m_TestDir / "new_folder" / "a.yaml", "Value: 1"));
		EXPECT_FALSE(FileSystem::WriteToFile(m_TestDir, "Value: 1"));

		EXPECT_FALSE(YamlUtils::CompareFiles(m_TestDir / "a.yaml", m_TestDir / "b.yaml"));
		// Replaces the old content
		EXPECT_TRUE(YamlUtils::WriteToFile(m_TestDir / "b.yaml", YAML::Load("Value: 1")));
		EXPECT_TRUE(YamlUtils::CompareFiles(m_TestDir / "a.yaml", m_TestDir / "b.yaml"));
	}
}
