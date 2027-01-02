#include "ProjectTest.h"

#include "Stimpi/Core/ProjectManager.h"
#include "Stimpi/Export/ProjectExporter.h"
#include "Stimpi/Export/ScriptStrings.h"

#include <algorithm>
#include <fstream>
#include <set>

using namespace Stimpi;

namespace StimpiTest
{
	// A project with fake files of the engine, nothing of it is run
	class ProjectExporterTest : public ProjectTest
	{
	protected:
		void SetUp() override
		{
			ProjectTest::SetUp();
			m_PreviousPaths = EnginePaths::Get();

			auto engineDir = m_TestDir / "engine";
			EnginePaths paths;
			paths.m_ShadersDir = engineDir / "shaders";
			paths.m_CoreScript = engineDir / "Stimpi-ScriptCore.dll";
			paths.m_MonoDir = engineDir / "mono";
			paths.m_BinDir = engineDir / "bin";
			EnginePaths::Set(paths);

			CreateFile(paths.m_ShadersDir / "shader.shader");
			CreateFile(paths.m_CoreScript);
			for (auto name : { "mscorlib", "System", "System.Core", "System.Xml", "System.Configuration", "System.Security", "System.Numerics", "Mono.Security" })
				CreateFile(paths.m_MonoDir / (std::string(name) + ".dll"));
			for (auto name : { "Runtime.exe", "Stimpi.dll", "SDL2.dll", "yaml-cpp.dll" })
			{
				CreateFile(paths.GetRuntimeDir("Release") / name);
				CreateFile(paths.GetRuntimeDir("Debug") / name);
			}
			for (auto name : { "msvcp140.dll", "vcruntime140.dll", "vcruntime140_1.dll" })
				CreateFile(paths.GetRuntimeDir("Release") / name);

			CreateFile(m_ProjectDir / "assets/scenes/Start.d2s", StartScene());
			Register(1000, "SCENE", "scenes\\Start.d2s");
		}

		void TearDown() override
		{
			EnginePaths::Set(m_PreviousPaths);
			ProjectTest::TearDown();
		}

		void CreateFile(const std::filesystem::path& path, const std::string& content = "x")
		{
			std::filesystem::create_directories(path.parent_path());
			std::ofstream file(path, std::ios::binary);
			file << content;
			ASSERT_TRUE(file.good()) << path;
		}

		static std::string StartScene(const std::string& components = "")
		{
			return "Scene:\n  Entity:\n    CameraComponent:\n      IsMain: true\n" + components;
		}

		void Register(uint64_t handle, const std::string& type, const std::string& path)
		{
			m_Registry += "  Asset:\n    Handle: " + std::to_string(handle) + "\n    Metadata:\n      AssetType: " + type + "\n      FilePath: " + path + "\n";
		}

		void CreateAsset(uint64_t handle, const std::string& type, const std::string& path, const std::string& content = "x")
		{
			Register(handle, type, path);
			CreateFile(m_ProjectDir / "assets" / path, content);
		}

		// An assembly with nothing but string literals
		static std::string CreateAssembly(const std::vector<std::u16string>& strings)
		{
			std::string heap(1, '\0');
			for (auto& text : strings)
			{
				size_t length = text.size() * 2 + 1;
				if (length >= 0x80)
					heap += (char)(0x80 | length >> 8);
				heap += (char)(length & 0xFF);
				for (char16_t c : text)
				{
					heap += (char)(c & 0xFF);
					heap += (char)(c >> 8);
				}
				heap += '\0';
			}

			auto number = [](uint32_t value) { return std::string((const char*)&value, 4); };
			std::string streams = number(44) + number((uint32_t)heap.size()) + std::string("#US\0", 4);
			std::string header = std::string("BSJB") + number(1) + number(0) + number(12) + std::string("v4.0.30319\0\0", 12) + number(1 << 16);
			return "MZ BSJB " + header + streams + heap;
		}

		std::shared_ptr<Project> LoadProject()
		{
			CreateFile(m_ProjectDir / "Game.d2sproj", "Project:\n  Name: Game\n  AssetsSubDir: assets\n  StartingScene: Start.d2s\n  Export:\n    GameConfig:\n      Window:\n        Width: 800\n");
			CreateFile(m_ProjectDir / "resources/Game_Registry.d2ar", "AssetRegistry:\n" + m_Registry);
			return Project::Load(m_ProjectDir / "Game.d2sproj");
		}

		// Returns the error, empty if it worked
		std::string Export()
		{
			ExportOptions options;
			options.m_OutputDir = m_OutputDir;
			ProjectExporter exporter(LoadProject(), options);
			bool exported = exporter.Export(exporter.BuildManifest());
			EXPECT_EQ(exported, exporter.GetError().empty());
			return exporter.GetError();
		}

		static std::string Read(const std::filesystem::path& path)
		{
			std::ifstream file(path, std::ios::binary);
			return std::string((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
		}

		ExportManifest BuildManifest(ExportOptions options = {}, const std::string& exportConfig = "", const std::string& startingScene = "  StartingScene: Start.d2s\n")
		{
			CreateFile(m_ProjectDir / "Game.d2sproj", "Project:\n  Name: Game\n  AssetsSubDir: assets\n" + startingScene + exportConfig);
			CreateFile(m_ProjectDir / "resources/Game_Registry.d2ar", "AssetRegistry:\n" + m_Registry);
			auto project = Project::Load(m_ProjectDir / "Game.d2sproj");
			if (!project)
			{
				ADD_FAILURE() << "The project can't be loaded";
				return {};
			}
			return ProjectExporter(project, options).BuildManifest();
		}

		static const ExportFile* Find(const ExportManifest& manifest, const std::string& destination)
		{
			auto it = std::find_if(manifest.m_Files.begin(), manifest.m_Files.end(), [&](const ExportFile& file) { return file.m_Destination.generic_string() == destination; });
			return it != manifest.m_Files.end() ? &*it : nullptr;
		}

		static bool Contains(const std::vector<std::string>& messages, const std::string& text)
		{
			return std::any_of(messages.begin(), messages.end(), [&](const std::string& message) { return message.find(text) != std::string::npos; });
		}

	protected:
		std::filesystem::path m_ProjectDir = std::filesystem::temp_directory_path() / "StimpiProjectTest" / "Game";
		std::filesystem::path m_OutputDir = m_ProjectDir.parent_path() / "Exported" / "MyGame";
		std::string m_Registry;
		EnginePaths m_PreviousPaths;
	};

	TEST_F(ProjectExporterTest, MinimalGame)
	{
		auto manifest = BuildManifest();

		EXPECT_TRUE(manifest.m_Errors.empty()) << manifest.m_Errors.front();
		EXPECT_TRUE(manifest.m_Warnings.empty()) << manifest.m_Warnings.front();
		EXPECT_EQ(manifest.m_Files.size(), 1u + 1 + 1 + 8 + 7);
		EXPECT_EQ(manifest.m_Registry.size(), 1u);
		for (auto name : { "Game.exe", "Stimpi.dll", "data/assets/scenes/Start.d2s", "data/engine/shaders/shader.shader",
			"data/engine/scripts/Stimpi-ScriptCore.dll", "data/engine/mono/mscorlib.dll" })
			EXPECT_TRUE(Find(manifest, name)) << name;

		std::set<std::filesystem::path> destinations;
		for (auto& file : manifest.m_Files)
		{
			EXPECT_TRUE(file.m_Source.is_absolute()) << file.m_Source;
			EXPECT_TRUE(std::filesystem::exists(file.m_Source)) << file.m_Source;
			EXPECT_TRUE(file.m_Destination.is_relative()) << file.m_Destination;
			EXPECT_TRUE(destinations.insert(file.m_Destination).second) << file.m_Destination;
		}
	}

	TEST_F(ProjectExporterTest, FollowsReferences)
	{
		CreateFile(m_ProjectDir / "assets/scenes/Start.d2s", StartScene(
			"    PrefabComponent:\n      AssetHandle: 2000\n"
			"    SpriteComponent:\n      AssetHandle: 3000\n"
			"    AnimatedSpriteComponent:\n      DefaultAnimationHandle: 0\n      Animations:\n        Animation:\n          AnimationHandle: 4000\n        Animation:\n          AnimationHandle: 4001\n"
			"      Shader: 5000\n"
			"    FutureComponent:\n      Targets:\n        - 1001\n"));
		// The prefab uses itself, and the scenes each other
		CreateAsset(2000, "PREFAB", "a.fab", "Prefab:\n  ScriptFields:\n    PrefabHandle: 2001\n  AssetHandle: 2000\n");
		CreateAsset(2001, "PREFAB", "b.fab", "Prefab:\n  AssetHandle: 3001\n");
		CreateAsset(1001, "SCENE", "scenes/Next.d2s", "Scene:\n  Entity:\n    Target: 1000\n");
		CreateAsset(3000, "TEXTURE", "textures/a.png");
		CreateAsset(3001, "TEXTURE", "textures/b.png");
		CreateAsset(3002, "TEXTURE", "textures/c.png");
		CreateAsset(3003, "TEXTURE", "textures/unused.png");
		CreateAsset(4000, "ANIMATION", "a.anim", "Animation:\n  Texture: textures\\c.png\n");
		CreateAsset(4001, "ANIMATION", "b.anim", "Animation:\n  TextureAssetHandle: 3002\n");
		CreateAsset(5000, "SHADER", "shaders/a.shader");
		CreateAsset(5001, "SHADER", "shaders/unused.shader");
		CreateFile(m_ProjectDir / "resources/vs/5000.egh", "Params: 1\n");
		CreateFile(m_ProjectDir / "resources/vs/5001.egh", "Params: 1\n");

		auto manifest = BuildManifest();

		EXPECT_TRUE(manifest.m_Errors.empty()) << manifest.m_Errors.front();
		EXPECT_TRUE(manifest.m_Warnings.empty()) << manifest.m_Warnings.front();
		std::set<uint64_t> handles;
		for (auto& [handle, metadata] : manifest.m_Registry)
			handles.insert(handle);
		EXPECT_EQ(handles, (std::set<uint64_t>{ 1000, 1001, 2000, 2001, 3000, 3001, 3002, 4000, 4001, 5000 }));
		EXPECT_TRUE(Find(manifest, "data/graphs/5000.egh"));
		EXPECT_FALSE(Find(manifest, "data/graphs/5001.egh"));
		EXPECT_FALSE(Find(manifest, "data/assets/textures/unused.png"));
		ASSERT_TRUE(Find(manifest, "data/assets/textures/b.png"));
		EXPECT_EQ(Find(manifest, "data/assets/textures/b.png")->m_ReferencedBy, "b.fab");
	}

	TEST_F(ProjectExporterTest, FindsPaths)
	{
		CreateFile(m_ProjectDir / "assets/scenes/Start.d2s", StartScene(
			"    SpriteComponent:\n      FilePath: ../assets/textures/a.png\n"
			"    Other:\n      - Textures\\B.png\n      - \"" + (m_ProjectDir / "assets/textures/c.png").generic_string() + "\"\n"));
		CreateAsset(3000, "TEXTURE", "textures\\a.png");
		CreateAsset(3001, "TEXTURE", "textures/b.png");
		CreateAsset(3002, "TEXTURE", "textures/c.png");

		auto manifest = BuildManifest();

		EXPECT_EQ(manifest.m_Registry.size(), 4u);
		// The absolute path only works on this PC
		ASSERT_EQ(manifest.m_Warnings.size(), 1u);
		EXPECT_TRUE(Contains(manifest.m_Warnings, "c.png"));
	}

	TEST_F(ProjectExporterTest, WarnsAboutMissingAssets)
	{
		CreateFile(m_ProjectDir / "assets/scenes/Start.d2s", StartScene(
			"    TagComponent:\n      Tag: \"Not a path: <?>|\"\n"
			"    A:\n      AssetHandle: 7001\n"
			"    B:\n      AssetHandle: 7001\n      UUID: 7002\n"
			"    C:\n      FilePath: textures/unknown.png\n"
			"    D:\n      AssetHandle: 3000\n"
			"    E:\n      AssetHandle: 3001\n"));
		Register(3000, "TEXTURE", "textures/deleted.png");
		Register(3001, "TEXTURE", "..\\outside.png");
		CreateFile(m_ProjectDir / "outside.png");

		auto manifest = BuildManifest({}, "  Export:\n    AlwaysInclude:\n      - scenes/none.d2s\n");

		EXPECT_TRUE(manifest.m_Errors.empty()) << manifest.m_Errors.front();
		EXPECT_EQ(manifest.m_Warnings.size(), 5u);
		for (auto text : { "AssetHandle: 7001", "textures/unknown.png", "textures/deleted.png", "outside.png", "scenes/none.d2s" })
			EXPECT_TRUE(Contains(manifest.m_Warnings, text)) << text;
		EXPECT_EQ(manifest.m_Registry.size(), 1u);
	}

	TEST_F(ProjectExporterTest, FindsAssetsInScripts)
	{
		CreateAsset(4000, "ANIMATION", "animations/walk.anim", "Animation:\n  TextureAssetHandle: 3000\n");
		CreateAsset(4001, "ANIMATION", "animations/unused.anim", "Animation:\n");
		CreateAsset(3000, "TEXTURE", "textures/walk.png");
		CreateAsset(5000, "SHADER", "shaders/glow.shader");
		CreateFile(m_ProjectDir / "assets/scripts/Game-Script.dll", CreateAssembly({
			std::u16string(200, u'x'), u"animations\\walk.anim", u"glow.shader", u"unused.anim", u"animations/none.anim", u"\xD800 <>", u"unused", u"none.shader", u"https://example.com/logo.png" }));
		CreateFile(m_ProjectDir / "assets/scripts/Broken.dll", "MZ BSJB");

		auto manifest = BuildManifest();

		EXPECT_EQ(manifest.m_Registry.size(), 4u);
		EXPECT_TRUE(Find(manifest, "data/assets/textures/walk.png"));
		ASSERT_TRUE(Find(manifest, "data/assets/shaders/glow.shader"));
		EXPECT_EQ(Find(manifest, "data/assets/shaders/glow.shader")->m_ReferencedBy, "Game-Script.dll");
		EXPECT_TRUE(Find(manifest, "data/assets/scripts/Game-Script.dll"));
		EXPECT_EQ(manifest.m_Warnings.size(), 3u);
		EXPECT_TRUE(Contains(manifest.m_Warnings, "none.shader"));
		EXPECT_TRUE(Contains(manifest.m_Warnings, "animations/none.anim"));
		EXPECT_TRUE(Contains(manifest.m_Warnings, "Broken.dll"));
	}

	TEST_F(ProjectExporterTest, StartingSceneErrors)
	{
		auto scene = m_ProjectDir / "assets/scenes/Start.d2s";

		CreateFile(scene, "Scene:\n  Entity:\n    CameraComponent:\n      IsMain: false\n");
		auto manifest = BuildManifest();
		EXPECT_TRUE(Contains(manifest.m_Warnings, "no main camera"));
		EXPECT_TRUE(manifest.m_Errors.empty());

		CreateFile(scene, "Scene: [");
		EXPECT_TRUE(Contains(BuildManifest().m_Errors, "can't be read"));

		std::filesystem::remove(scene);
		EXPECT_TRUE(Contains(BuildManifest().m_Errors, "doesn't exist"));

		CreateFile(scene, StartScene());
		m_Registry = "  Asset:\n    Handle: 1\n    Metadata:\n      AssetType: SCENE\n      FilePath: scenes/other.d2s\n";
		EXPECT_TRUE(Contains(BuildManifest().m_Errors, "not a registered asset"));
	}

	TEST_F(ProjectExporterTest, StartingSceneOutsideOfAssets)
	{
		CreateFile(m_ProjectDir / "assets/scenes/Start.d2s", StartScene());
		CreateFile(m_ProjectDir / "shared/Start.d2s", StartScene());
		Register(1001, "SCENE", "..\\shared\\Start.d2s");

		for (auto& name : { std::string("../../shared/Start.d2s"), (m_ProjectDir / "assets/scenes/Start.d2s").generic_string() })
			EXPECT_TRUE(Contains(BuildManifest({}, "  StartingScene: \"" + name + "\"\n", "").m_Errors, "starting scene has to be")) << name;
	}

	TEST_F(ProjectExporterTest, PrefabTagIsNotAReference)
	{
		CreateFile(m_ProjectDir / "assets/scenes/Start.d2s", StartScene("    TagComponent:\n      Tag: Player.fab\n    PrefabComponent:\n      AssetHandle: 2000\n"));
		CreateAsset(2000, "PREFAB", "scenes/Player.fab", "Prefab:\n  TagComponent:\n    Tag: Player.fab\n");

		auto manifest = BuildManifest();
		EXPECT_TRUE(manifest.m_Warnings.empty()) << manifest.m_Warnings.front();
		EXPECT_EQ(manifest.m_Registry.size(), 2u);
	}

	TEST_F(ProjectExporterTest, AliasToItself)
	{
		CreateFile(m_ProjectDir / "assets/scenes/Start.d2s", StartScene("    Other: &a\n      Self: *a\n"));
		EXPECT_TRUE(Contains(BuildManifest().m_Warnings, "too many levels"));
	}

	TEST_F(ProjectExporterTest, InvalidGameNames)
	{
		for (auto name : { "", "NUL", "com1.game", "a\\tb", "end." })
			EXPECT_TRUE(Contains(BuildManifest({}, std::string("  Export:\n    GameName: \"") + name + "\"\n").m_Errors, "name of the game")) << name;
	}

	TEST_F(ProjectExporterTest, WrongExportSettingsKeepTheProject)
	{
		for (auto settings : { "5", "\n    AlwaysInclude: a.png", "\n    GameConfig:\n      Window:\n        Width: [1, 2]" })
			EXPECT_TRUE(BuildManifest({}, std::string("  Export: ") + settings + "\n").m_Errors.empty()) << settings;

		BuildManifest({}, "  Export:\n    GameConfig:\n      Game:\n        Name:\n");
		EXPECT_EQ(Project::Load(m_ProjectDir / "Game.d2sproj")->GetConfig().m_ExportConfig.m_GameConfig.GetString("Game", "Name", "default"), "");
	}

	TEST(ScriptStringsTest, CompiledAssembly)
	{
		auto strings = ReadScriptStrings(EnginePaths::Get().m_CoreScript);
		ASSERT_TRUE(strings);
		EXPECT_TRUE(std::any_of(strings->begin(), strings->end(), [](const std::u16string& text) { return text.find(u"AnimatedSpriteComponent (AddAnimation)") != std::u16string::npos; }));
	}

	TEST_F(ProjectExporterTest, VCRuntime)
	{
		auto manifest = BuildManifest();	// Release
		for (auto name : { "msvcp140.dll", "vcruntime140.dll", "vcruntime140_1.dll" })
			EXPECT_TRUE(Find(manifest, name)) << name;
		EXPECT_TRUE(manifest.m_Errors.empty());
		EXPECT_TRUE(manifest.m_Warnings.empty());

		// The debug version may not be distributed
		ExportOptions options;
		options.m_BuildConfig = ExportBuildConfig::Debug;
		manifest = BuildManifest(options);
		EXPECT_FALSE(Find(manifest, "msvcp140.dll"));
		EXPECT_TRUE(manifest.m_Errors.empty());
		EXPECT_TRUE(Contains(manifest.m_Warnings, "Visual Studio"));

		std::filesystem::remove(EnginePaths::Get().GetRuntimeDir("Release") / "vcruntime140_1.dll");
		EXPECT_TRUE(Contains(BuildManifest().m_Errors, "vcruntime140_1.dll"));
	}

	TEST_F(ProjectExporterTest, EngineFileErrors)
	{
		std::filesystem::remove(EnginePaths::Get().m_MonoDir / "System.dll");
		std::filesystem::remove(EnginePaths::Get().GetRuntimeDir("Debug") / "SDL2.dll");

		ExportOptions options;
		options.m_BuildConfig = ExportBuildConfig::Debug;
		auto manifest = BuildManifest(options, "  Export:\n    GameName: \"a/b\"\n");

		EXPECT_EQ(manifest.m_Errors.size(), 3u);
		for (auto text : { "System.dll", "SDL2.dll", "a/b" })
			EXPECT_TRUE(Contains(manifest.m_Errors, text)) << text;
	}

	TEST_F(ProjectExporterTest, SavesExportConfig)
	{
		std::string config = "  Export:\n    GameName: My Game\n    AlwaysInclude:\n      - scenes/Start.d2s\n    GameConfig:\n      Window:\n        Width: 800\n";
		EXPECT_TRUE(Find(BuildManifest({}, config), "My Game.exe"));

		auto projectFile = m_ProjectDir / "Game.d2sproj";
		ASSERT_TRUE(Project::Load(projectFile)->Save());
		ExportConfig saved = Project::Load(projectFile)->GetConfig().m_ExportConfig;

		EXPECT_EQ(saved.m_GameName, "My Game");
		ASSERT_EQ(saved.m_AlwaysInclude.size(), 1u);
		EXPECT_EQ(saved.m_AlwaysInclude[0].GetPath(), std::filesystem::path("scenes/Start.d2s"));
		EXPECT_EQ(saved.m_GameConfig.GetInt("Window", "Width", 0), 800);
	}

	TEST_F(ProjectExporterTest, Export)
	{
		CreateFile(m_ProjectDir / "assets/scenes/Start.d2s", StartScene("    SpriteComponent:\n      AssetHandle: 3000\n"));
		CreateAsset(3000, "TEXTURE", "textures/a.png", "texture\r\n\x1A content");
		CreateAsset(3001, "TEXTURE", "textures/unused.png");

		ASSERT_EQ(Export(), "");

		EXPECT_EQ(Read(m_OutputDir / "data/assets/textures/a.png"), "texture\r\n\x1A content");
		EXPECT_TRUE(std::filesystem::exists(m_OutputDir / "Game.exe"));
		EXPECT_FALSE(std::filesystem::exists(m_OutputDir / "data/assets/textures/unused.png"));

		std::string projectFile = Read(m_OutputDir / "data/project.d2sproj");
		EXPECT_EQ(projectFile.find("Export"), std::string::npos);
		EXPECT_EQ(projectFile.find("AssetsSubDir"), std::string::npos);

		ConfigFile config;
		ASSERT_TRUE(config.Load(m_OutputDir / "config.ini"));
		EXPECT_EQ(config.GetString("Game", "Name", ""), "Game");
		EXPECT_EQ(config.GetInt("Window", "Width", 0), 800);
		EXPECT_EQ(config.GetInt("Window", "Height", 0), 720);

		// As the Runtime does it, in another working directory and without the project
		std::filesystem::remove_all(m_ProjectDir);
		auto workingDir = std::filesystem::current_path();
		std::filesystem::current_path(m_TestDir);
		auto game = Project::LoadGame(m_OutputDir);
		std::filesystem::current_path(workingDir);
		ASSERT_TRUE(game);
		EXPECT_TRUE(std::filesystem::exists(game->GetStartingScenePath()));
		EXPECT_EQ(game->GetEditorAssetManager()->GetAssetRegistry().size(), 2u);
		EXPECT_TRUE(game->GetEditorAssetManager()->IsAssetHandleValid(3000));
	}

	TEST_F(ProjectExporterTest, SecondExportRemovesOldFiles)
	{
		auto scene = m_ProjectDir / "assets/scenes/Start.d2s";
		CreateFile(scene, StartScene("    A:\n      AssetHandle: 3000\n    B:\n      AssetHandle: 3001\n"));
		CreateAsset(3000, "TEXTURE", "textures/old/a.png");
		CreateAsset(3001, "TEXTURE", "sprites/b.png");
		std::filesystem::permissions(m_ProjectDir / "assets/textures/old/a.png", std::filesystem::perms::owner_write | std::filesystem::perms::group_write | std::filesystem::perms::others_write, std::filesystem::perm_options::remove);
		ASSERT_EQ(Export(), "");
		std::filesystem::permissions(m_ProjectDir / "assets/textures/old/a.png", std::filesystem::perms::owner_write, std::filesystem::perm_options::add);

		CreateFile(m_OutputDir / "save.txt", "mine");
		CreateFile(m_OutputDir / "data/assets/sprites/mine.txt", "mine");
		CreateFile(scene, StartScene());
		ASSERT_EQ(Export(), "");

		EXPECT_FALSE(std::filesystem::exists(m_OutputDir / "data/assets/textures"));
		EXPECT_FALSE(std::filesystem::exists(m_OutputDir / "data/assets/sprites/b.png"));
		EXPECT_EQ(Read(m_OutputDir / "save.txt"), "mine");
		EXPECT_EQ(Read(m_OutputDir / "data/assets/sprites/mine.txt"), "mine");
		EXPECT_EQ(Read(m_OutputDir / "data/assets/scenes/Start.d2s"), StartScene());
	}

	TEST_F(ProjectExporterTest, ExportKeepsOtherFiles)
	{
		// Not from an export
		CreateFile(m_OutputDir / "other.txt");
		EXPECT_NE(Export().find("not from an export"), std::string::npos);
		EXPECT_FALSE(std::filesystem::exists(m_OutputDir / "data"));
		std::filesystem::remove(m_OutputDir / "other.txt");

		// A file with the name of a new one
		ASSERT_EQ(Export(), "");
		CreateFile(m_OutputDir / "data/assets/textures/A.png", "mine");
		CreateFile(m_ProjectDir / "assets/scenes/Start.d2s", StartScene("    A:\n      AssetHandle: 3000\n"));
		CreateAsset(3000, "TEXTURE", "textures/a.png");
		EXPECT_NE(Export().find("not from an export"), std::string::npos);
		EXPECT_EQ(Read(m_OutputDir / "data/assets/textures/A.png"), "mine");
		EXPECT_TRUE(std::filesystem::exists(m_OutputDir / "Game.exe"));
	}

	TEST_F(ProjectExporterTest, ListOfFilesIsNotTrusted)
	{
		auto victim = m_OutputDir.parent_path() / "victim.txt";
		for (auto& path : { std::string("../victim.txt"), std::string("data/../../victim.txt"), victim.generic_string(), std::string("C:victim.txt") })
		{
			CreateFile(victim);
			CreateFile(m_OutputDir / "export_manifest.yaml", "ExportManifest:\n  Files:\n    - \"" + path + "\"\n");
			EXPECT_NE(Export().find("not inside"), std::string::npos) << path;
			EXPECT_TRUE(std::filesystem::exists(victim)) << path;
		}
		for (auto content : { "", "[", "Files: 1", "ExportManifest: 1", "ExportManifest:\n  Files: 1", "ExportManifest:\n  Files:\n    - [a]", "ExportManifest:\n  Files:\n    - Export_Manifest.yaml" })
		{
			CreateFile(m_OutputDir / "export_manifest.yaml", content);
			EXPECT_NE(Export(), "") << content;
			EXPECT_FALSE(std::filesystem::exists(m_OutputDir / "data")) << content;
		}
	}

	TEST_F(ProjectExporterTest, ExportAfterAFailedOne)
	{
		ExportOptions options;
		options.m_OutputDir = m_OutputDir;
		ProjectExporter exporter(LoadProject(), options);
		auto manifest = exporter.BuildManifest();
		manifest.AddFile({ ExportFileType::Asset, m_ProjectDir / "deleted.png", "data/assets/deleted.png", "" });
		EXPECT_FALSE(exporter.Export(manifest));
		EXPECT_NE(exporter.GetError().find("deleted.png"), std::string::npos);
		EXPECT_FALSE(std::filesystem::exists(m_OutputDir));

		// Closed while it was writing: the list has no checksums, and not all files exist
		{
			ExportFolder folder(m_OutputDir);
			folder.Prepare({ "data/a.txt", "data/b.txt" });
			CreateFile(folder.AddFile("data/a.txt"));
		}
		EXPECT_EQ(Export(), "");
		EXPECT_FALSE(std::filesystem::exists(m_OutputDir / "data/a.txt"));

		// Failed while it was writing: a file that was not written is not listed, so a new one with its name is kept
		{
			ExportFolder folder(m_OutputDir);
			folder.Prepare({ "a.txt", "config.ini" });
			CreateFile(folder.AddFile("a.txt"));
			folder.Finish();
		}
		CreateFile(m_OutputDir / "config.ini", "mine");
		EXPECT_NE(Export().find("config.ini"), std::string::npos);
		EXPECT_EQ(Read(m_OutputDir / "config.ini"), "mine");
	}

	TEST_F(ProjectExporterTest, InvalidOutputDir)
	{
		for (auto dir : { "assets/game", "resources/game", "assets" })
		{
			m_OutputDir = m_ProjectDir / dir;
			if (std::string(dir) != "assets")
				EXPECT_NE(Export().find("can't be in"), std::string::npos) << dir;
			else
				EXPECT_NE(Export(), "");
		}
		EXPECT_FALSE(std::filesystem::exists(m_ProjectDir / "assets/game"));

		m_OutputDir = m_ProjectDir / "Game.d2sproj";
		EXPECT_NE(Export().find("is a file"), std::string::npos);
		m_OutputDir.clear();
		EXPECT_NE(Export().find("No output folder"), std::string::npos);
	}

	TEST_F(ProjectExporterTest, ChangedFilesAreKept)
	{
		ASSERT_EQ(Export(), "");
		CreateFile(m_OutputDir / "config.ini", "[Window]\nWidth=640\n");

		EXPECT_NE(Export().find("config.ini was changed"), std::string::npos);
		EXPECT_EQ(Read(m_OutputDir / "config.ini"), "[Window]\nWidth=640\n");
		EXPECT_TRUE(std::filesystem::exists(m_OutputDir / "Game.exe"));

		std::filesystem::remove(m_OutputDir / "config.ini");
		EXPECT_EQ(Export(), "");
	}

	TEST_F(ProjectExporterTest, KeepOrReplaceChangedFiles)
	{
		CreateFile(m_ProjectDir / "assets/scenes/Start.d2s", StartScene("    A:\n      AssetHandle: 3000\n"));
		CreateAsset(3000, "TEXTURE", "textures/a.png");
		ASSERT_EQ(Export(), "");
		CreateFile(m_OutputDir / "config.ini", "mine");
		CreateFile(m_OutputDir / "data/assets/textures/a.png", "mine");
		CreateFile(m_OutputDir / "data/registry.d2ar", "mine");
		CreateFile(m_ProjectDir / "assets/scenes/Start.d2s", StartScene());	// the texture is not needed any more

		// Returns how many changed files there were
		auto exportWith = [&](ChangedFileAction action) -> size_t
		{
			ExportOptions options;
			options.m_OutputDir = m_OutputDir;
			ProjectExporter exporter(LoadProject(), options);
			auto manifest = exporter.BuildManifest();
			for (auto& file : manifest.m_ChangedFiles)
				file.m_Action = file.m_Path.filename() == "registry.d2ar" ? ChangedFileAction::Replace : action;
			EXPECT_TRUE(exporter.Export(manifest)) << exporter.GetError();
			return manifest.m_ChangedFiles.size();
		};

		EXPECT_EQ(exportWith(ChangedFileAction::Keep), 3u);
		EXPECT_EQ(Read(m_OutputDir / "config.ini"), "mine");
		EXPECT_EQ(Read(m_OutputDir / "data/assets/textures/a.png"), "mine");
		EXPECT_NE(Read(m_OutputDir / "data/registry.d2ar"), "mine");

		// Asks again each time
		EXPECT_EQ(exportWith(ChangedFileAction::Keep), 2u);
		EXPECT_EQ(Read(m_OutputDir / "config.ini"), "mine");

		EXPECT_EQ(exportWith(ChangedFileAction::Replace), 2u);
		EXPECT_NE(Read(m_OutputDir / "config.ini").find("Width=800"), std::string::npos);
		EXPECT_FALSE(std::filesystem::exists(m_OutputDir / "data/assets/textures"));
		EXPECT_EQ(exportWith(ChangedFileAction::Ask), 0u);

		// A kept file where a folder is needed
		ExportFolder first(m_TestDir / "Folder");
		first.Prepare({ "data" });
		CreateFile(first.AddFile("data"));
		first.Finish();
		CreateFile(m_TestDir / "Folder/data", "mine");
		ExportFolder second(m_TestDir / "Folder");
		second.KeepFile("DATA");
		EXPECT_THROW(second.Prepare({ "data/a.txt" }), std::exception);
		EXPECT_EQ(Read(m_TestDir / "Folder/data"), "mine");

		// An export that fails halfway
		second.Prepare({ "data", "b.txt" });
		CreateFile(second.AddFile("b.txt"));
		EXPECT_EQ(Read(m_TestDir / "Folder/data"), "mine");
		EXPECT_EQ(ExportFolder(m_TestDir / "Folder").GetChangedFiles(), std::vector<std::filesystem::path>{ "data" });
		EXPECT_THROW(second.KeepFile("other"), std::exception);
	}

	TEST_F(ProjectExporterTest, UnsavedSettings)
	{
		auto project = LoadProject();
		EXPECT_FALSE(project->HasUnsavedSettings());
		project->GetExportConfig().m_GameName = "Other";
		EXPECT_TRUE(project->HasUnsavedSettings());
		ASSERT_TRUE(project->Save());
		EXPECT_FALSE(project->HasUnsavedSettings());
		project->GetExportConfig().m_GameConfig.Set("Window", "Width", "640");
		EXPECT_TRUE(project->HasUnsavedSettings());
	}

	// The folder can change after the manifest was built
	TEST_F(ProjectExporterTest, ExportChecksTheFolderAgain)
	{
		ExportOptions options;
		options.m_OutputDir = m_OutputDir;
		ProjectExporter exporter(LoadProject(), options);
		auto manifest = exporter.BuildManifest();
		ASSERT_TRUE(manifest.m_Errors.empty());

		CreateFile(m_OutputDir / "other.txt");
		EXPECT_FALSE(exporter.Export(manifest));
		std::filesystem::remove(m_OutputDir / "other.txt");
		EXPECT_TRUE(exporter.Export(manifest)) << exporter.GetError();

		EXPECT_FALSE(exporter.Export({}));
		EXPECT_TRUE(std::filesystem::exists(m_OutputDir / "Game.exe"));
	}

	TEST_F(ProjectExporterTest, FailuresKeepTheLastExport)
	{
		ExportOptions options;
		options.m_OutputDir = m_OutputDir;
		ProjectExporter exporter(LoadProject(), options);
		auto manifest = exporter.BuildManifest();
		ASSERT_TRUE(exporter.Export(manifest)) << exporter.GetError();

		auto expectFailure = [&](const ExportManifest& changedManifest, const std::string& text)
		{
			EXPECT_FALSE(exporter.Export(changedManifest));
			EXPECT_NE(exporter.GetError().find(text), std::string::npos) << exporter.GetError();
			for (auto& file : manifest.m_Files)
				EXPECT_TRUE(std::filesystem::exists(m_OutputDir / file.m_Destination)) << file.m_Destination;
		};

		auto missing = manifest;
		missing.AddFile({ ExportFileType::Asset, m_ProjectDir / "deleted.png", "data/assets/deleted.png", "" });
		expectFailure(missing, "File not found");

		auto inOutput = manifest;
		inOutput.AddFile({ ExportFileType::Asset, m_OutputDir / "Game.exe", "data/assets/a.png", "" });
		expectFailure(inOutput, "in the output folder");

		auto duplicate = manifest;
		duplicate.m_Files.push_back(duplicate.m_Files.front());
		expectFailure(duplicate, "Two files");

		// A file where a folder is needed, and a folder where a file is needed
		CreateFile(m_OutputDir / "data/extra", "mine");
		auto folderNeeded = manifest;
		folderNeeded.AddFile({ ExportFileType::Asset, m_ProjectDir / "Game.d2sproj", "data/extra/a.png", "" });
		expectFailure(folderNeeded, "data/extra");
		std::filesystem::create_directories(m_OutputDir / "data/folder.png");
		auto fileNeeded = manifest;
		fileNeeded.AddFile({ ExportFileType::Asset, m_ProjectDir / "Game.d2sproj", "data/folder.png", "" });
		expectFailure(fileNeeded, "folder.png");

#ifdef _WIN32
		// The game is running
		FILE* exe = _fsopen((m_OutputDir / "Game.exe").string().c_str(), "rb", _SH_DENYNO);
		ASSERT_TRUE(exe);
		expectFailure(manifest, "still running");
		fclose(exe);
#endif
		EXPECT_TRUE(exporter.Export(manifest)) << exporter.GetError();
	}

	TEST_F(ProjectExporterTest, PathsThatDifferInCase)
	{
		CreateFile(m_ProjectDir / "assets/scenes/Start.d2s", StartScene("    A:\n      Path: textures/a.png\n"));
		CreateAsset(3000, "TEXTURE", "textures/a.png");
		Register(3001, "TEXTURE", "textures/A.png");
		ASSERT_EQ(Export(), "");
		EXPECT_EQ(Project::LoadGame(m_OutputDir)->GetEditorAssetManager()->GetAssetRegistry().size(), 3u);

		// Also if it isn't ASCII
		auto name = std::filesystem::u8path("\xC3\x84.txt");
		ExportFolder(m_TestDir / "Case").Prepare({ name });
		CreateFile(m_TestDir / "Case" / name);
		EXPECT_NO_THROW(ExportFolder(m_TestDir / "Case").Prepare({ std::filesystem::u8path("\xC3\xA4.txt") }));
	}

	TEST_F(ProjectExporterTest, GameConfigErrors)
	{
		for (auto setting : { "Name: \"a\\nb\"", "Name: \" a\"", "\"#Name\": a", "\"a=b\": c" })
			EXPECT_TRUE(Contains(BuildManifest({}, std::string("  Export:\n    GameConfig:\n      Game:\n        ") + setting + "\n").m_Errors, "config.ini")) << setting;
	}

	TEST_F(ProjectExporterTest, NoExportWithErrors)
	{
		std::filesystem::remove(m_ProjectDir / "assets/scenes/Start.d2s");
		EXPECT_NE(Export().find("doesn't exist"), std::string::npos);
		EXPECT_FALSE(std::filesystem::exists(m_OutputDir));
	}

	// The real project. Its scene references everything that the scripts use, so this doesn't test searching them
	TEST(SandboxExportTest, DemoScene)
	{
		ExportOptions options;
		options.m_BuildConfig = ExportBuildConfig::Debug;
		auto manifest = ProjectExporter(ProjectManager::GetActiveProject(), options).BuildManifest();

		std::set<std::string> assets;
		for (auto& file : manifest.m_Files)
			assets.insert(file.m_Destination.generic_string());

		for (auto name : { "data/assets/scenes/Demo/DemoScene.d2s", "data/assets/animations/char/sword_walk_back.anim",
			"data/assets/animations/fireball01.anim", "data/assets/shaders/shader2.shader" })
			EXPECT_EQ(assets.count(name), 1u) << name;
		EXPECT_EQ(assets.count("data/assets/scenes/Jump.d2s"), 0u);
		// The Runtime may not be built, the other files have to exist
		for (auto& error : manifest.m_Errors)
			EXPECT_NE(error.find("Runtime"), std::string::npos) << error;
	}

	// The games are kept in the temporary folder, to start them by hand
	TEST(SandboxExportTest, Export)
	{
		bool isExported = false;
		for (auto config : { ExportBuildConfig::Debug, ExportBuildConfig::Release, ExportBuildConfig::Dist })
		{
			std::string name = ProjectExporter::BuildConfigToString(config);
			// Not built, or an old build of a configuration that isn't used
			auto runtimeDir = EnginePaths::Get().GetRuntimeDir(name);
			if (!std::filesystem::exists(runtimeDir / "Runtime.exe") || !std::filesystem::exists(runtimeDir / "yaml-cpp.dll"))
				continue;

			ExportOptions options;
			options.m_BuildConfig = config;
			options.m_OutputDir = std::filesystem::temp_directory_path() / ("StimpiSandboxExport-" + name);

			ProjectExporter exporter(ProjectManager::GetActiveProject(), options);
			ASSERT_TRUE(exporter.Export(exporter.BuildManifest())) << name << ": " << exporter.GetError();
			EXPECT_TRUE(Project::LoadGame(options.m_OutputDir)) << name;
			isExported = true;
		}
		if (!isExported)
			GTEST_SKIP() << "Runtime is not built";
	}
}
