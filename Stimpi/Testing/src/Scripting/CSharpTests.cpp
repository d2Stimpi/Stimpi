#include "stpch.h"
#include "Scripting/CSharpTests.h"

#include "Stimpi/Scene/Scene.h"
#include "Stimpi/Scene/SceneManager.h"
#include "Stimpi/Scripting/SceneScripts.h"
#include "Stimpi/Scripting/MonoUtils.h"
#include "Stimpi/Scripting/ScriptClass.h"
#include "Stimpi/Scripting/ScriptDomain.h"
#include "Stimpi/Scripting/ScriptRuntime.h"
#include "Stimpi/Scripting/ScriptScope.h"

#include <SDL.h>
#include <gtest/gtest.h>

using namespace Stimpi;

namespace StimpiTest
{
	static const char* s_TestAssemblyName = "Test-Scripts.dll";

	static std::string s_LoadError;

	std::filesystem::path GetTestAssemblyPath()
	{
		return std::filesystem::weakly_canonical(std::filesystem::temp_directory_path()) / "StimpiTests" / s_TestAssemblyName;
	}

	// Uses the domain of the current ScriptScope
	static bool InvokeTestRunner(const std::string& method, int parameterCount, void** params, std::string& result)
	{
		ScriptClass testRunner("StimpiTest", "TestRunner", ScriptScope::GetDomain().GetAssembly(GetTestAssemblyPath()));
		return testRunner.InvokeMethod(nullptr, testRunner.GetMethod(method, parameterCount), params, result);
	}

	/* Internal calls, declared in Test-Scripts/Source/Framework/TestScene.cs */

	static uint32_t TestScene_CreateEntity(MonoString* name)
	{
		return ScriptScope::GetScene()->CreateEntity(MonoUtils::MonoStringToUTF8(name));
	}

	/* Tests */

	// Fails if there are no C# tests to run, otherwise they would be missing without anyone noticing
	class CSharpSetupTest : public testing::Test
	{
	public:
		void TestBody() override { EXPECT_EQ("", s_LoadError); }
	};

	class CSharpTest : public testing::Test
	{
	public:
		CSharpTest(const std::string& testName) : m_TestName(testName) {}

		// Give each test an empty scene
		void SetUp() override
		{
			SceneManager::Instance()->NewScene();
		}

		void TestBody() override
		{
			SceneManager::Instance()->GetActiveScene()->GetScripts()->CreateDomain();
			ScriptScope scope(SceneManager::Instance()->GetActiveScene());
			void* params[] = { ScriptScope::GetDomain().CreateString(m_TestName) };
			std::string error;
			ASSERT_TRUE(InvokeTestRunner("Run", 1, params, error)) << "TestRunner.Run failed";
			if (!error.empty())
				ADD_FAILURE() << error;
		}

	private:
		std::string m_TestName;
	};

	// Returns "Class.Method" names, sets s_LoadError if there are none
	static std::vector<std::string> LoadTestNames()
	{
		// The assembly is built next to the Testing executable
		char* basePath = SDL_GetBasePath();
		std::filesystem::path assemblyPath = std::filesystem::path(basePath) / s_TestAssemblyName;
		SDL_free(basePath);

		if (!std::filesystem::exists(assemblyPath))
		{
			s_LoadError = "Missing " + assemblyPath.string() + ", build the Test-Scripts project";
			return {};
		}

		// Reload tests change the file, so they need their own copy
		std::error_code error;
		std::filesystem::create_directories(GetTestAssemblyPath().parent_path(), error);
		std::filesystem::copy_file(assemblyPath, GetTestAssemblyPath(), std::filesystem::copy_options::overwrite_existing, error);

		// Also has the entity scripts used by ScriptLifecycleTest
		if (error || !ScriptRuntime::Get().AddScriptAssembly(GetTestAssemblyPath()))
		{
			s_LoadError = "Failed to load " + GetTestAssemblyPath().string() + " " + error.message();
			return {};
		}

		MonoUtils::AddInternalCall("StimpiTest.TestScene::TestScene_CreateEntity", (const void*)TestScene_CreateEntity);

		auto toolDomain = ScriptRuntime::Get().GetToolDomain();
		ScriptScope scope(toolDomain.get());
		std::string allNames;
		if (!InvokeTestRunner("GetTestNames", 0, nullptr, allNames))
		{
			s_LoadError = "TestRunner.GetTestNames failed";
			return {};
		}

		std::vector<std::string> names;
		std::istringstream stream(allNames);
		for (std::string name; std::getline(stream, name);)
			names.push_back(name);

		if (names.empty())
			s_LoadError = "No [Test] methods found in " + assemblyPath.string();

		return names;
	}

	void RegisterCSharpTests()
	{
		std::vector<std::string> names = LoadTestNames();

		testing::RegisterTest("CSharp_Setup", "TestScriptsLoaded", nullptr, nullptr, __FILE__, __LINE__,
			[]() -> CSharpSetupTest* { return new CSharpSetupTest(); });

		for (const auto& name : names)
		{
			size_t separator = name.find('.');
			std::string suiteName = "CSharp_" + name.substr(0, separator);
			std::string testName = name.substr(separator + 1);
			testing::RegisterTest(suiteName.c_str(), testName.c_str(), nullptr, nullptr, __FILE__, __LINE__,
				[name]() -> CSharpTest* { return new CSharpTest(name); });
		}
	}
}
