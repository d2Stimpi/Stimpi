#pragma once

#include <filesystem>

namespace StimpiTest
{
	// The copy of Test-Scripts.dll that is loaded
	std::filesystem::path GetTestAssemblyPath();

	// Adds every C# [Test] method from Test-Scripts.dll as a GoogleTest test, named CSharp_<Class>.<Method>
	// Call after creating the ScriptRuntime and before RUN_ALL_TESTS
	void RegisterCSharpTests();
}
