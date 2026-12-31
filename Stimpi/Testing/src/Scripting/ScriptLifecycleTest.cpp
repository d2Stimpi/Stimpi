#include "stpch.h"
#include "Scripting/ScriptLifecycleTest.h"
#include "Scripting/CSharpTests.h"

#include "Stimpi/Core/ProjectManager.h"
#include "Stimpi/Scene/SceneManager.h"
#include "Stimpi/Scripting/MonoUtils.h"
#include "Stimpi/Scripting/SceneScripts.h"
#include "Stimpi/Scripting/ScriptCatalog.h"
#include "Stimpi/Scripting/ScriptDomain.h"
#include "Stimpi/Scripting/AppDomain.h"
#include "Stimpi/Scripting/GCHandle.h"
#include "Stimpi/Scripting/ScriptRuntime.h"
#include "Stimpi/Scripting/ScriptScope.h"
#include "Stimpi/Utils/FileWatcher.h"

#include <chrono>
#include <filesystem>
#include <fstream>
#include <thread>

// The x64-NoDomain build can't reload scripts
#define SKIP_WITHOUT_HOT_RELOAD()	if (!ST_SCRIPT_HOT_RELOAD) GTEST_SKIP() << "No hot reload in this build"

namespace StimpiTest
{
	static std::string GetTempScenePath()
	{
		return (std::filesystem::temp_directory_path() / "StimpiScriptLifecycleTest.d2s").string();
	}

	static std::string ReadFile(const std::filesystem::path& path)
	{
		std::ifstream file(path, std::ios::binary);
		return std::string((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
	}

	static void WriteFile(const std::filesystem::path& path, const std::string& content)
	{
		std::ofstream(path, std::ios::binary) << content;
	}

	// Test-Scripts.dll is half written while this exists
	class BrokenTestAssembly
	{
	public:
		BrokenTestAssembly() : m_Content(ReadFile(GetTestAssemblyPath())) { WriteFile(GetTestAssemblyPath(), m_Content.substr(0, m_Content.size() / 2)); }
		~BrokenTestAssembly() { WriteFile(GetTestAssemblyPath(), m_Content); }

	private:
		std::string m_Content;
	};

	void ScriptLifecycleTest::SetUp()
	{
		SceneManager::Instance()->NewScene();
		m_Scene = SceneManager::Instance()->GetActiveScene();
	}

	Entity ScriptLifecycleTest::AddScript(Scene* scene, const std::string& className, const std::string& name)
	{
		Entity entity = scene->CreateEntity(name);
		entity.AddComponent<ScriptComponent>("StimpiTest." + className);
		return entity;
	}

	std::shared_ptr<ScriptInstance> ScriptLifecycleTest::GetInstance(Entity entity)
	{
		return entity.GetScene()->GetScripts()->GetInstance(entity);
	}

	void ScriptLifecycleTest::SetEntityField(Entity entity, const std::string& fieldName, Entity value)
	{
		ScriptScope scope(entity.GetScene());
		auto object = GetInstance(entity)->GetInstance()->GetFieldAsObject(fieldName, true);
		ASSERT_NE(object, nullptr);
		uint32_t id = value;
		object->SetFieldValue("ID", &id);
	}

	uint32_t ScriptLifecycleTest::GetEntityField(Entity entity, const std::string& fieldName)
	{
		ScriptScope scope(entity.GetScene());
		uint32_t id = 0;
		auto instance = GetInstance(entity);
		auto object = instance ? instance->GetInstance()->GetFieldAsObject(fieldName, false) : nullptr;
		if (object)
			object->GetFieldValue("ID", &id);
		return id;
	}

	void ScriptLifecycleTest::SaveScene()
	{
		SceneManager::Instance()->SaveScene(GetTempScenePath());
	}

	void ScriptLifecycleTest::LoadScene()
	{
		SceneManager::Instance()->LoadScene(GetTempScenePath());
		m_Scene = SceneManager::Instance()->GetActiveScene();
	}

	void ScriptLifecycleTest::RunFrames(Scene* scene, int count)
	{
		for (int i = 0; i < count; i++)
			scene->OnUpdate(1.0f / 60.0f);
	}

	/* ======== Loading ======== */

	TEST_F(ScriptLifecycleTest, InvalidAssembliesAreNotLoaded)
	{
		auto path = std::filesystem::temp_directory_path() / "StimpiInvalid.dll";
		EXPECT_EQ(nullptr, MonoUtils::LoadAssembly(path.parent_path() / "StimpiMissing.dll"));

		// Size of 0, a valid beginning cut off, and something else
		std::string content = ReadFile(ProjectManager::GetActiveProject()->GetScriptsDir() / "Stimpi-ScriptCore.dll");
		ASSERT_FALSE(content.empty());

		for (const std::string& invalid : { std::string(), content.substr(0, content.size() / 2), std::string("not a dll") })
		{
			WriteFile(path, invalid);
			EXPECT_EQ(nullptr, MonoUtils::LoadAssembly(path)) << "size " << invalid.size();
		}
		std::filesystem::remove(path);
	}

	TEST_F(ScriptLifecycleTest, ReloadKeepsFieldValues)
	{
		SKIP_WITHOUT_HOT_RELOAD();

		Entity owner = AddScript("ReferenceScript");
		Entity target = m_Scene->CreateEntity("Target");
		SetEntityField(owner, "Target", target);
		auto previous = GetInstance(owner)->GetScriptClass();

		std::weak_ptr<ScriptDomain> previousDomain = m_Scene->GetScripts()->GetDomain();
		ScriptRuntime::Get().ReloadAssembly();
		EXPECT_TRUE(previousDomain.expired());

		ASSERT_NE(nullptr, GetInstance(owner));
		EXPECT_NE(previous, GetInstance(owner)->GetScriptClass());
		EXPECT_EQ((uint32_t)target, GetEntityField(owner, "Target"));

		m_Scene->OnScenePlay();
		EXPECT_EQ((uint32_t)target, GetField<uint32_t>(owner, "TargetInCreate"));
		m_Scene->OnSceneStop();
	}

	// The file watcher can report a DLL that is still being written, and then once more when it is complete
	TEST_F(ScriptLifecycleTest, FailedReloadKeepsFieldValues)
	{
		SKIP_WITHOUT_HOT_RELOAD();

		Entity owner = AddScript("ReferenceScript");
		Entity target = m_Scene->CreateEntity("Target");
		SetEntityField(owner, "Target", target);

		{
			BrokenTestAssembly broken;
			ScriptRuntime::Get().ReloadAssembly();
			EXPECT_EQ(nullptr, GetInstance(owner));
		}

		ScriptRuntime::Get().ReloadAssembly();
		ASSERT_NE(nullptr, GetInstance(owner));
		EXPECT_EQ((uint32_t)target, GetEntityField(owner, "Target"));
	}

	TEST_F(ScriptLifecycleTest, ReloadDoesNotLeakHandles)
	{
		SKIP_WITHOUT_HOT_RELOAD();

		for (int i = 0; i < 10; i++)
			AddScript("ReferenceScript");

		ScriptRuntime::Get().ReloadAssembly();
		uint32_t count = GCHandle::GetCount();
		for (int i = 0; i < 3; i++)
			ScriptRuntime::Get().ReloadAssembly();
		EXPECT_EQ(count, GCHandle::GetCount());
	}

	TEST_F(ScriptLifecycleTest, AssetAssemblyIsLoadedOnFirstUse)
	{
		SKIP_WITHOUT_HOT_RELOAD();

		// A script of the game, it doesn't need the test assembly
		m_Scene->CreateEntity("Game").AddComponent<ScriptComponent>("Demo.DemoPlayer");
		std::weak_ptr<ScriptDomain> previousDomain = m_Scene->GetScripts()->GetDomain();
		ASSERT_FALSE(previousDomain.expired());

		// Listed for the inspector, but not loaded, so there is nothing to reload when it changes
		auto& names = ScriptRuntime::Get().GetCatalog().GetClassNames();
		EXPECT_NE(names.end(), std::find(names.begin(), names.end(), "StimpiTest.ReferenceScript"));
		ScriptRuntime::Get().ReloadAssetAssembly(GetTestAssemblyPath());
		EXPECT_FALSE(previousDomain.expired());

		Entity owner = AddScript("ReferenceScript");
		Entity target = m_Scene->CreateEntity("Target");
		SetEntityField(owner, "Target", target);
		ScriptRuntime::Get().ReloadAssetAssembly(GetTestAssemblyPath());
		EXPECT_TRUE(previousDomain.expired());
		EXPECT_EQ((uint32_t)target, GetEntityField(owner, "Target"));
	}

	// A class is first used while its DLL is half written, and again when the file is complete
	TEST_F(ScriptLifecycleTest, FailedFirstUseIsRetriedWhilePlaying)
	{
		SKIP_WITHOUT_HOT_RELOAD();

		ScriptRuntime::Get().ReloadAssembly();
		m_Scene->OnScenePlay();
		Entity entity;
		{
			BrokenTestAssembly broken;
			entity = AddScript("CountingScript");
			EXPECT_EQ(nullptr, GetInstance(entity));
		}

		ScriptRuntime::Get().ReloadAssetAssembly(GetTestAssemblyPath());
		ASSERT_NE(nullptr, GetInstance(entity));
		EXPECT_EQ(1, GetField<int>(entity, "Creates"));
		m_Scene->OnSceneStop();
	}

	TEST_F(ScriptLifecycleTest, CopyOfAnAssemblyIsSkipped)
	{
		SKIP_WITHOUT_HOT_RELOAD();

		// Same assembly name as an asset assembly that is already known
		auto path = std::filesystem::temp_directory_path() / "StimpiTests" / "Sandbox-Script - Copy.dll";
		std::filesystem::copy_file(ProjectManager::GetActiveProject()->GetAssetsDir() / "scripts" / "Sandbox-Script.dll", path, std::filesystem::copy_options::overwrite_existing);
		auto names = ScriptRuntime::Get().GetCatalog().GetClassNames();
		AddScript("CountingScript");
		std::weak_ptr<ScriptDomain> previousDomain = m_Scene->GetScripts()->GetDomain();

		ScriptRuntime::Get().ReloadAssetAssembly(path);
		EXPECT_EQ(names, ScriptRuntime::Get().GetCatalog().GetClassNames());
		EXPECT_FALSE(previousDomain.expired());
		std::filesystem::remove(path);
	}

	TEST_F(ScriptLifecycleTest, BrokenAssetAssemblyKeepsThePreviousVersion)
	{
		SKIP_WITHOUT_HOT_RELOAD();

		Entity entity = AddScript("CountingScript");
		auto instance = GetInstance(entity).get();

		BrokenTestAssembly broken;
		ScriptRuntime::Get().ReloadAssetAssembly(GetTestAssemblyPath());
		EXPECT_EQ(instance, GetInstance(entity).get());
	}

	TEST_F(ScriptLifecycleTest, AddedAssetAssemblyCreatesMissingInstances)
	{
		SKIP_WITHOUT_HOT_RELOAD();

		Entity owner = AddScript("ReferenceScript");
		Entity target = m_Scene->CreateEntity("Target");
		SetEntityField(owner, "Target", target);
		{
			BrokenTestAssembly broken;
			ScriptRuntime::Get().ReloadAssembly();
			EXPECT_EQ(nullptr, GetInstance(owner));
		}

		ScriptRuntime::Get().ReloadAssetAssembly(GetTestAssemblyPath());
		ASSERT_NE(nullptr, GetInstance(owner));
		EXPECT_EQ((uint32_t)target, GetEntityField(owner, "Target"));
	}

	TEST_F(ScriptLifecycleTest, ReloadWaitsUntilTheSceneStops)
	{
		SKIP_WITHOUT_HOT_RELOAD();

		Entity entity = AddScript("CountingScript");
		std::weak_ptr<ScriptDomain> previousDomain = m_Scene->GetScripts()->GetDomain();

		m_Scene->OnScenePlay();
		RunFrames(1);
		ScriptRuntime::Get().ReloadAssetAssembly(GetTestAssemblyPath());
		RunFrames(1);
		EXPECT_FALSE(previousDomain.expired());
		EXPECT_EQ(2, GetField<int>(entity, "Updates"));

		m_Scene->OnSceneStop();
		EXPECT_TRUE(previousDomain.expired());
		EXPECT_NE(nullptr, GetInstance(entity));
	}

	// The reload waits for all scenes, also if the playing one is closed without stopping it
	TEST_F(ScriptLifecycleTest, ReloadIsAppliedAfterAPlayingSceneIsClosed)
	{
		SKIP_WITHOUT_HOT_RELOAD();

		AddScript("CountingScript");
		std::weak_ptr<ScriptDomain> previousDomain = m_Scene->GetScripts()->GetDomain();
		auto playingScene = std::make_unique<Scene>();
		playingScene->OnScenePlay();

		ScriptRuntime::Get().ReloadAssetAssembly(GetTestAssemblyPath());
		ScriptRuntime::Get().Update();	// Called by Application in each frame
		EXPECT_FALSE(previousDomain.expired());

		playingScene.reset();
		ScriptRuntime::Get().Update();
		EXPECT_TRUE(previousDomain.expired());
	}

	TEST_F(ScriptLifecycleTest, ReloadWaitsUntilTheFileStopsChanging)
	{
		SKIP_WITHOUT_HOT_RELOAD();

		AddScript("CountingScript");
		std::weak_ptr<ScriptDomain> previousDomain = m_Scene->GetScripts()->GetDomain();

		ScriptRuntime::Get().OnScriptFileChanged(GetTestAssemblyPath());
		std::this_thread::sleep_for(std::chrono::milliseconds(150));
		ScriptRuntime::Get().OnScriptFileChanged(GetTestAssemblyPath());
		std::this_thread::sleep_for(std::chrono::milliseconds(100));
		ScriptRuntime::Get().Update();
		EXPECT_FALSE(previousDomain.expired());

		std::this_thread::sleep_for(std::chrono::milliseconds(150));
		ScriptRuntime::Get().Update();
		EXPECT_TRUE(previousDomain.expired());
	}

	TEST_F(ScriptLifecycleTest, FileWatcherEventReloadsTheCoreAssembly)
	{
		SKIP_WITHOUT_HOT_RELOAD();

		AddScript("CountingScript");
		std::weak_ptr<ScriptDomain> previousDomain = m_Scene->GetScripts()->GetDomain();

		auto path = std::filesystem::weakly_canonical(std::filesystem::absolute(ProjectManager::GetActiveProject()->GetScriptsDir() / "Stimpi-ScriptCore.dll"));
		FileWatcher::ProcessShellEvent(std::make_shared<SystemShellEvent>(SystemShellEventType::SH_UPDATED, path.string(), ""));
		std::this_thread::sleep_for(std::chrono::milliseconds(250));
		ScriptRuntime::Get().Update();
		EXPECT_TRUE(previousDomain.expired());
		EXPECT_NE(nullptr, m_Scene->GetScripts()->GetDomain());
	}

	// The scripts of the game are an asset assembly, in a folder that is watched
	TEST_F(ScriptLifecycleTest, FileWatcherEventReloadsAnAssetAssembly)
	{
		SKIP_WITHOUT_HOT_RELOAD();

		Entity entity = m_Scene->CreateEntity("Ball");
		entity.AddComponent<ScriptComponent>("Stimpi.Ball");
		ASSERT_NE(nullptr, GetInstance(entity));
		std::weak_ptr<ScriptDomain> previousDomain = m_Scene->GetScripts()->GetDomain();

		Scene otherScene;	// Doesn't use the assembly
		AddScript(&otherScene, "CountingScript");
		std::weak_ptr<ScriptDomain> otherDomain = otherScene.GetScripts()->GetDomain();

		auto path = std::filesystem::weakly_canonical(std::filesystem::absolute(ProjectManager::GetActiveProject()->GetAssetsDir() / "scripts" / "Sandbox-Script.dll"));
		EXPECT_FALSE(otherDomain.lock()->UsesAssembly(path));
		FileWatcher::ProcessShellEvent(std::make_shared<SystemShellEvent>(SystemShellEventType::SH_UPDATED, path.string(), ""));
		std::this_thread::sleep_for(std::chrono::milliseconds(250));
		ScriptRuntime::Get().Update();
		EXPECT_TRUE(previousDomain.expired());
		EXPECT_FALSE(otherDomain.expired());
		EXPECT_NE(nullptr, GetInstance(entity));
	}

	TEST_F(ScriptLifecycleTest, ClassesAreFoundInAssetAssemblies)
	{
		Entity entity = AddScript("CountingScript");
		ScriptScope scope(m_Scene);
		auto& domain = *m_Scene->GetScripts()->GetDomain();

		EXPECT_NE(nullptr, domain.FindClass("Stimpi", "AttributeLookup"));	// core
		EXPECT_NE(nullptr, domain.FindClass("Stimpi", "Ball"));
		EXPECT_EQ(nullptr, domain.FindClass("Stimpi", "NoSuchClass"));
		EXPECT_NE(nullptr, domain.FindReflectionType("Stimpi.QuadComponent"));	// core
		EXPECT_NE(nullptr, domain.FindReflectionType("Stimpi.Ball"));
		EXPECT_EQ(nullptr, domain.FindReflectionType("Stimpi.NoSuchClass"));
	}

	// Ex: the file is locked for longer, there is no file event when that ends
	TEST_F(ScriptLifecycleTest, FailedReloadIsTriedAgain)
	{
		SKIP_WITHOUT_HOT_RELOAD();

		AddScript("CountingScript");
		std::weak_ptr<ScriptDomain> previousDomain = m_Scene->GetScripts()->GetDomain();
		{
			BrokenTestAssembly broken;
			ScriptRuntime::Get().OnScriptFileChanged(GetTestAssemblyPath());
			std::this_thread::sleep_for(std::chrono::milliseconds(250));
			ScriptRuntime::Get().Update();
			EXPECT_FALSE(previousDomain.expired());
		}

		std::this_thread::sleep_for(std::chrono::milliseconds(250));
		ScriptRuntime::Get().Update();
		EXPECT_TRUE(previousDomain.expired());
	}

	// The full reload works without the asset assembly, which is loaded when it can be read again
	TEST_F(ScriptLifecycleTest, AssetMissedByAFullReloadIsTriedAgain)
	{
		SKIP_WITHOUT_HOT_RELOAD();

		Entity owner = AddScript("ReferenceScript");
		Entity target = m_Scene->CreateEntity("Target");
		SetEntityField(owner, "Target", target);
		{
			BrokenTestAssembly broken;
			ScriptRuntime::Get().ReloadAssembly();
			EXPECT_EQ(nullptr, GetInstance(owner));
		}

		std::this_thread::sleep_for(std::chrono::milliseconds(250));
		ScriptRuntime::Get().Update();
		ASSERT_NE(nullptr, GetInstance(owner));
		EXPECT_EQ((uint32_t)target, GetEntityField(owner, "Target"));
	}

	// Core and the game scripts are built together, and core is ready first
	TEST_F(ScriptLifecycleTest, AssetThatIsStillWrittenDuringACoreReloadIsTriedAgain)
	{
		SKIP_WITHOUT_HOT_RELOAD();

		Entity owner = AddScript("ReferenceScript");
		Entity target = m_Scene->CreateEntity("Target");
		SetEntityField(owner, "Target", target);
		{
			BrokenTestAssembly broken;
			ScriptRuntime::Get().OnScriptFileChanged(ProjectManager::GetActiveProject()->GetScriptsDir() / "Stimpi-ScriptCore.dll");
			ScriptRuntime::Get().OnScriptFileChanged(GetTestAssemblyPath());
			std::this_thread::sleep_for(std::chrono::milliseconds(250));
			ScriptRuntime::Get().Update();
			EXPECT_EQ(nullptr, GetInstance(owner));
		}

		std::this_thread::sleep_for(std::chrono::milliseconds(250));
		ScriptRuntime::Get().Update();
		ASSERT_NE(nullptr, GetInstance(owner));
		EXPECT_EQ((uint32_t)target, GetEntityField(owner, "Target"));
	}

	TEST_F(ScriptLifecycleTest, FailedLoadIsTriedAgainWhilePlaying)
	{
		SKIP_WITHOUT_HOT_RELOAD();

		ScriptRuntime::Get().ReloadAssembly();
		m_Scene->OnScenePlay();
		Entity entity;
		{
			BrokenTestAssembly broken;
			entity = AddScript("CountingScript");
			ScriptRuntime::Get().OnScriptFileChanged(GetTestAssemblyPath());
			std::this_thread::sleep_for(std::chrono::milliseconds(250));
			ScriptRuntime::Get().Update();
			EXPECT_EQ(nullptr, GetInstance(entity));
		}

		std::this_thread::sleep_for(std::chrono::milliseconds(250));
		ScriptRuntime::Get().Update();
		EXPECT_NE(nullptr, GetInstance(entity));
		m_Scene->OnSceneStop();
	}

	TEST_F(ScriptLifecycleTest, FullReloadWaitsUntilTheSceneStops)
	{
		SKIP_WITHOUT_HOT_RELOAD();

		Entity entity = AddScript("CountingScript");
		std::weak_ptr<ScriptDomain> previousDomain = m_Scene->GetScripts()->GetDomain();
		m_Scene->OnScenePlay();
		ScriptRuntime::Get().ReloadAssembly();
		EXPECT_FALSE(previousDomain.expired());
		EXPECT_EQ(1, GetField<int>(entity, "Creates"));

		m_Scene->OnSceneStop();
		EXPECT_TRUE(previousDomain.expired());
	}

	// Uses a copy, the real one belongs to the project
	TEST_F(ScriptLifecycleTest, CatalogIsKeptIfCoreIsBroken)
	{
		SKIP_WITHOUT_HOT_RELOAD();

		auto folder = std::filesystem::temp_directory_path() / "StimpiTests" / "Catalog";
		std::filesystem::create_directories(folder);
		std::filesystem::path core = folder / "Stimpi-ScriptCore.dll";
		std::filesystem::copy_file(ProjectManager::GetActiveProject()->GetScriptsDir() / core.filename(), core, std::filesystem::copy_options::overwrite_existing);

		ScriptCatalog catalog;
		ASSERT_TRUE(catalog.Build(core, { GetTestAssemblyPath() }));
		auto names = catalog.GetClassNames();
		ASSERT_FALSE(names.empty());

		std::string content = ReadFile(core);
		WriteFile(core, content.substr(0, content.size() / 2));
		EXPECT_FALSE(catalog.Build(core, { GetTestAssemblyPath() }));
		EXPECT_FALSE(catalog.Update(GetTestAssemblyPath()));
		EXPECT_FALSE(catalog.Remove(GetTestAssemblyPath()));
		EXPECT_EQ(names, catalog.GetClassNames());
		WriteFile(core, content);
		EXPECT_TRUE(catalog.Update(GetTestAssemblyPath()));
		std::filesystem::remove_all(folder);
	}

	TEST_F(ScriptLifecycleTest, InvalidAssetAssemblyIsSkipped)
	{
		auto path = std::filesystem::temp_directory_path() / "StimpiTests" / "InvalidAsset.dll";
		WriteFile(path, "not a dll");
		ScriptRuntime::Get().ReloadAssetAssembly(path);

		// Scripts still work
		Entity entity = AddScript("CountingScript");
		m_Scene->OnScenePlay();
		RunFrames(1);
		EXPECT_EQ(1, GetField<int>(entity, "Updates"));
		m_Scene->OnSceneStop();
		std::filesystem::remove(path);
	}

	/* ======== Play and stop ======== */

	TEST_F(ScriptLifecycleTest, PlayCallsCreateOnceAndUpdateEachFrame)
	{
		Entity entity = AddScript("CountingScript");
		EXPECT_EQ(0, GetField<int>(entity, "Creates"));

		m_Scene->OnScenePlay();
		RunFrames(3);

		EXPECT_EQ(1, GetField<int>(entity, "Creates"));
		EXPECT_EQ(3, GetField<int>(entity, "Updates"));
		m_Scene->OnSceneStop();
	}

	TEST_F(ScriptLifecycleTest, SecondPlayStartsFromSavedScene)
	{
		AddScript("CountingScript", "Counter");

		for (int i = 0; i < 2; i++)
		{
			SaveScene();
			m_Scene->OnScenePlay();
			RunFrames(2);

			Entity entity = m_Scene->FindentityByName("Counter");
			EXPECT_EQ(1, GetField<int>(entity, "Creates"));
			EXPECT_EQ(2, GetField<int>(entity, "Updates"));

			m_Scene->OnSceneStop();
			LoadScene();
		}

		EXPECT_EQ(0, GetField<int>(m_Scene->FindentityByName("Counter"), "Creates"));
	}

	TEST_F(ScriptLifecycleTest, EntityReferenceSurvivesSaveAndLoad)
	{
		Entity removed = m_Scene->CreateEntity("Removed");	// so that the entity ids change after loading
		Entity owner = AddScript("ReferenceScript", "Owner");
		Entity target = m_Scene->CreateEntity("Target");
		SetEntityField(owner, "Target", target);
		m_Scene->RemoveEntity(removed);

		SaveScene();
		LoadScene();

		uint32_t loadedTarget = m_Scene->FindentityByName("Target");
		EXPECT_NE(0u, loadedTarget);
		EXPECT_NE((uint32_t)target, loadedTarget);
		EXPECT_EQ(loadedTarget, GetEntityField(m_Scene->FindentityByName("Owner"), "Target"));
	}

	TEST_F(ScriptLifecycleTest, ExceptionDoesNotStopOtherScripts)
	{
		Entity throwing = AddScript("ThrowingScript");
		Entity counting = AddScript("CountingScript");

		m_Scene->OnScenePlay();
		RunFrames(3);

		EXPECT_EQ(3, GetField<int>(throwing, "Updates"));
		EXPECT_EQ(3, GetField<int>(counting, "Updates"));
		m_Scene->OnSceneStop();
	}

	TEST_F(ScriptLifecycleTest, ExceptionInConstructorDoesNotStopTheEngine)
	{
		Entity throwing = AddScript("ThrowingConstructorScript");
		Entity counting = AddScript("CountingScript");

		m_Scene->OnScenePlay();
		RunFrames(2);

		EXPECT_EQ(2, GetField<int>(throwing, "Updates"));
		EXPECT_EQ(2, GetField<int>(counting, "Updates"));
		m_Scene->OnSceneStop();
	}

	TEST_F(ScriptLifecycleTest, FieldsAreKeptWhileTheScriptClassIsMissing)
	{
		Entity owner = AddScript("ReferenceScript", "Owner");
		SetEntityField(owner, "Target", m_Scene->CreateEntity("Target"));
		SaveScene();
		LoadScene();

		// Same as a failed reload: the class is gone, and the scene is saved and loaded without it
		owner = m_Scene->FindentityByName("Owner");
		owner.GetComponent<ScriptComponent>().m_ScriptName = "StimpiTest.MissingScript";
		EXPECT_EQ(nullptr, m_Scene->GetScripts()->CreateInstance(owner));
		SaveScene();
		LoadScene();

		owner = m_Scene->FindentityByName("Owner");
		EXPECT_EQ(nullptr, GetInstance(owner));
		owner.GetComponent<ScriptComponent>().m_ScriptName = "StimpiTest.ReferenceScript";
		m_Scene->GetScripts()->CreateInstance(owner);
		EXPECT_EQ((uint32_t)m_Scene->FindentityByName("Target"), GetEntityField(owner, "Target"));
	}

	// Lower priority values first, scripts without the attribute last
	TEST_F(ScriptLifecycleTest, ScriptOrderSortsUpdates)
	{
		std::vector<Entity> unordered, first, second;
		for (int i = 0; i < 5; i++)
		{
			unordered.push_back(AddScript("UnorderedScript"));
			second.push_back(AddScript("SecondScript"));
			first.push_back(AddScript("FirstScript"));
		}

		m_Scene->OnScenePlay();
		RunFrames(1);

		int previous = 0;
		for (auto* group : { &first, &second, &unordered })
		{
			for (Entity entity : *group)
			{
				// Within a group: the order in which the entities were created
				int order = GetField<int>(entity, "Order");
				EXPECT_GT(order, previous);
				previous = order;
			}
		}
		m_Scene->OnSceneStop();
	}

	/* ======== Spawn and destroy ======== */

	TEST_F(ScriptLifecycleTest, SpawnInUpdate)
	{
		Entity spawner = AddScript("SpawnInUpdateScript");
		Entity other = AddScript("CountingScript");

		m_Scene->OnScenePlay();
		RunFrames(3);

		EXPECT_EQ(200, GetField<int>(spawner, "Spawned"));
		EXPECT_EQ(3, GetField<int>(spawner, "Updates"));
		EXPECT_EQ(3, GetField<int>(other, "Updates"));

		// Spawned entities are updated from the next frame on
		auto spawned = m_Scene->FindAllEntitiesByName("StimpiTest.CountingScript");
		ASSERT_EQ(200u, spawned.size());
		for (Entity entity : spawned)
		{
			ASSERT_EQ(1, GetField<int>(entity, "Creates"));
			ASSERT_EQ(2, GetField<int>(entity, "Updates"));
		}
		m_Scene->OnSceneStop();
	}

	TEST_F(ScriptLifecycleTest, SpawnInCreate)
	{
		Entity spawner = AddScript("SpawnInCreateScript");
		Entity other = AddScript("CountingScript");

		m_Scene->OnScenePlay();
		RunFrames(2);

		EXPECT_EQ(1, GetField<int>(spawner, "Creates"));
		EXPECT_EQ(200, GetField<int>(spawner, "Spawned"));
		EXPECT_EQ(1, GetField<int>(other, "Creates"));

		auto spawned = m_Scene->FindAllEntitiesByName("StimpiTest.CountingScript");
		ASSERT_EQ(200u, spawned.size());
		for (Entity entity : spawned)
		{
			ASSERT_EQ(1, GetField<int>(entity, "Creates"));
			ASSERT_EQ(2, GetField<int>(entity, "Updates"));
		}
		m_Scene->OnSceneStop();
	}

	TEST_F(ScriptLifecycleTest, DestroySelfInUpdate)
	{
		AddScript("DestroySelfScript", "Doomed");
		Entity other = AddScript("CountingScript");

		m_Scene->OnScenePlay();
		RunFrames(2);

		EXPECT_FALSE(m_Scene->FindentityByName("Doomed"));
		EXPECT_EQ(2, GetField<int>(other, "Updates"));
		m_Scene->OnSceneStop();
	}

	TEST_F(ScriptLifecycleTest, DestroySelfWithScriptOrder)
	{
		AddScript("OrderedDestroySelfScript", "Doomed");

		m_Scene->OnScenePlay();
		RunFrames(2);

		EXPECT_FALSE(m_Scene->FindentityByName("Doomed"));
		m_Scene->OnSceneStop();
	}

	TEST_F(ScriptLifecycleTest, DestroyEntityWithoutScript)
	{
		Entity destroyer = AddScript("DestroyTargetScript");
		m_Scene->CreateEntity("Target");

		m_Scene->OnScenePlay();
		RunFrames(3);

		EXPECT_FALSE(m_Scene->FindentityByName("Target"));
		EXPECT_EQ(1, GetField<int>(destroyer, "Destroyed"));
		m_Scene->OnSceneStop();
	}

	TEST_F(ScriptLifecycleTest, DestroyedChildIsRemovedFromItsParent)
	{
		AddScript("DestroyTargetScript");
		Entity parent = m_Scene->CreateEntity("Parent");
		Entity child = m_Scene->CreateEntity("Target");
		parent.AddComponent<HierarchyComponent>().m_Children.push_back(child.GetComponent<UUIDComponent>().m_UUID);
		child.AddComponent<HierarchyComponent>().m_Parent = parent.GetComponent<UUIDComponent>().m_UUID;

		m_Scene->OnScenePlay();
		RunFrames(1);

		EXPECT_FALSE(m_Scene->FindentityByName("Target"));
		EXPECT_TRUE(parent.GetComponent<HierarchyComponent>().m_Children.empty());
		m_Scene->OnSceneStop();
	}

	// Removing the body of an entity calls OnCollisionEnd for both entities
	TEST_F(ScriptLifecycleTest, CollisionEndsBeforeTheEntityIsDestroyed)
	{
		std::vector<Entity> entities;
		for (int i = 0; i < 2; i++)
		{
			Entity entity = AddScript("CollisionEndScript");
			entity.AddComponent<QuadComponent>(glm::vec3{ 0.0f }, glm::vec2{ 1.0f, 1.0f });
			entity.AddComponent<BoxCollider2DComponent>();
			entity.AddComponent<RigidBody2DComponent>().m_Type = RigidBody2DComponent::BodyType::DYNAMIC;
			entities.push_back(entity);
		}

		m_Scene->OnScenePlay();
		RunFrames(2);
		EXPECT_EQ(0, GetField<int>(entities[1], "Ended"));

		m_Scene->RemoveEntity(entities[0]);
		RunFrames(1);
		EXPECT_EQ(2, GetField<int>(entities[1], "Ended"));
		EXPECT_EQ(2, GetField<int>(entities[1], "EndedComplete"));
		m_Scene->OnSceneStop();
	}

	TEST_F(ScriptLifecycleTest, DestroyEntityWithChildren)
	{
		AddScript("DestroyTargetScript");
		Entity parent = m_Scene->CreateEntity("Target");
		parent.AddComponent<HierarchyComponent>();
		for (int i = 0; i < 20; i++)
		{
			Entity child = m_Scene->CreateEntity("Child");
			child.AddComponent<HierarchyComponent>();
			parent.GetComponent<HierarchyComponent>().m_Children.push_back(child.GetComponent<UUIDComponent>().m_UUID);
		}
		m_Scene->RemoveEntity(m_Scene->FindentityByName("Child"));	// one that is already gone

		m_Scene->OnScenePlay();
		RunFrames(1);

		EXPECT_FALSE(m_Scene->FindentityByName("Target"));
		EXPECT_FALSE(m_Scene->FindentityByName("Child"));
		m_Scene->OnSceneStop();
	}

	TEST_F(ScriptLifecycleTest, InstantiateRestoresFieldsBeforeCreate)
	{
		Entity target = m_Scene->CreateEntity("Target");
		Entity source = AddScript("ReferenceScript", "Source");
		SetEntityField(source, "Target", target);
		Entity spawner = AddScript("InstantiateScript");
		SetEntityField(spawner, "Source", source);

		m_Scene->OnScenePlay();
		RunFrames(1);

		Entity copy = { (entt::entity)GetField<uint32_t>(spawner, "CopyID"), m_Scene };
		ASSERT_TRUE(copy && m_Scene->IsEntityValid(copy));
		EXPECT_EQ((uint32_t)target, GetEntityField(copy, "Target"));
		EXPECT_EQ((uint32_t)target, GetField<uint32_t>(copy, "TargetInCreate"));
		m_Scene->OnSceneStop();
	}

	/* ======== More than one scene ======== */

	TEST_F(ScriptLifecycleTest, ScenesDoNotShareInstances)
	{
		auto otherScene = std::make_unique<Scene>();
		Entity entity = AddScript("CountingScript");
		Entity otherEntity = AddScript(otherScene.get(), "ReferenceScript");
		ASSERT_EQ((uint32_t)entity, (uint32_t)otherEntity);	// EnTT ids start at the same value in each scene

		ASSERT_NE(nullptr, GetInstance(entity));
		EXPECT_EQ("StimpiTest.CountingScript", GetInstance(entity)->GetScriptClass()->GetFullName());
		ASSERT_NE(nullptr, GetInstance(otherEntity));
		EXPECT_EQ("StimpiTest.ReferenceScript", GetInstance(otherEntity)->GetScriptClass()->GetFullName());

		otherScene.reset();
		ASSERT_NE(nullptr, GetInstance(entity));
	}

	TEST_F(ScriptLifecycleTest, ScriptCallsUseTheirOwnScene)
	{
		auto otherScene = std::make_unique<Scene>();
		m_Scene->CreateEntity("Offset");	// so that the ids differ between the scenes
		Entity finder = AddScript("FindByNameScript");
		Entity otherFinder = AddScript(otherScene.get(), "FindByNameScript");
		Entity target = otherScene->CreateEntity("OnlyInOneScene");

		m_Scene->OnScenePlay();
		otherScene->OnScenePlay();
		RunFrames(m_Scene, 1);
		RunFrames(otherScene.get(), 1);

		EXPECT_EQ(0u, GetField<uint32_t>(finder, "FoundID"));
		EXPECT_EQ((uint32_t)target, GetField<uint32_t>(otherFinder, "FoundID"));
		otherScene->OnSceneStop();
		m_Scene->OnSceneStop();
	}

	TEST_F(ScriptLifecycleTest, ReloadKeepsFieldValuesInAllScenes)
	{
		SKIP_WITHOUT_HOT_RELOAD();

		auto otherScene = std::make_unique<Scene>();
		Entity owner = AddScript(otherScene.get(), "ReferenceScript");
		Entity target = otherScene->CreateEntity("Target");
		SetEntityField(owner, "Target", target);

		ScriptRuntime::Get().ReloadAssembly();

		ASSERT_NE(nullptr, GetInstance(owner));
		EXPECT_EQ((uint32_t)target, GetEntityField(owner, "Target"));
	}

	/* ======== One domain per scene ======== */

	TEST_F(ScriptLifecycleTest, StaticsStartFreshInEachScene)
	{
		SKIP_WITHOUT_HOT_RELOAD();

		for (int i = 0; i < 2; i++)
		{
			SceneManager::Instance()->NewScene();
			m_Scene = SceneManager::Instance()->GetActiveScene();
			Entity entity = AddScript("UnorderedScript");
			m_Scene->OnScenePlay();
			RunFrames(3);
			EXPECT_EQ(3, GetField<int>(entity, "Order"));	// counted in a static variable
			m_Scene->OnSceneStop();
		}
	}

	TEST_F(ScriptLifecycleTest, StaticsAreNotSharedBetweenScenes)
	{
		SKIP_WITHOUT_HOT_RELOAD();

		auto otherScene = std::make_unique<Scene>();
		Entity entity = AddScript("UnorderedScript");
		Entity otherEntity = AddScript(otherScene.get(), "UnorderedScript");
		m_Scene->OnScenePlay();
		otherScene->OnScenePlay();
		for (int i = 0; i < 3; i++)
		{
			RunFrames(m_Scene, 1);
			RunFrames(otherScene.get(), 1);
		}

		EXPECT_EQ(3, GetField<int>(entity, "Order"));
		EXPECT_EQ(3, GetField<int>(otherEntity, "Order"));
		otherScene->OnSceneStop();
		m_Scene->OnSceneStop();
	}

	TEST_F(ScriptLifecycleTest, ClosedSceneUnloadsItsDomain)
	{
		SKIP_WITHOUT_HOT_RELOAD();

		EXPECT_EQ(nullptr, m_Scene->GetScripts()->GetDomain());	// no scripts, no domain
		uint32_t handleCount = GCHandle::GetCount();
		uint32_t domainCount = AppDomain::GetCount();

		std::weak_ptr<ScriptDomain> domain;
		for (int i = 0; i < 30; i++)
		{
			SceneManager::Instance()->NewScene();
			m_Scene = SceneManager::Instance()->GetActiveScene();
			EXPECT_TRUE(domain.expired());
			AddScript("SpawnInCreateScript");
			domain = m_Scene->GetScripts()->GetDomain();
			m_Scene->OnScenePlay();
			RunFrames(1);
			m_Scene->OnSceneStop();
		}

		SceneManager::Instance()->NewScene();
		EXPECT_EQ(handleCount, GCHandle::GetCount());
		EXPECT_EQ(domainCount, AppDomain::GetCount());	// Mono unloaded them too
	}

	TEST_F(ScriptLifecycleTest, OnlyScenesThatUseTheAssemblyAreReloaded)
	{
		SKIP_WITHOUT_HOT_RELOAD();

		auto otherScene = std::make_unique<Scene>();
		m_Scene->CreateEntity("Game").AddComponent<ScriptComponent>("Demo.DemoPlayer");
		AddScript(otherScene.get(), "CountingScript");
		std::weak_ptr<ScriptDomain> domain = m_Scene->GetScripts()->GetDomain();
		std::weak_ptr<ScriptDomain> otherDomain = otherScene->GetScripts()->GetDomain();

		ScriptRuntime::Get().ReloadAssetAssembly(GetTestAssemblyPath());
		EXPECT_FALSE(domain.expired());
		EXPECT_TRUE(otherDomain.expired());
	}
}
