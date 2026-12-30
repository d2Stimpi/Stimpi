#pragma once

#include <filesystem>

namespace StimpiTest
{
	// Adds every C# [Test] method from Test-Scripts.dll as a GoogleTest test, named CSharp_<Class>.<Method>
	// The copy of Test-Scripts.dll that is loaded
	std::filesystem::path GetTestAssemblyPath();

	// Call after ScriptEngine::Init and before RUN_ALL_TESTS
	void RegisterCSharpTests();
}
