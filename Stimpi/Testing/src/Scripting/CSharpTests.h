#pragma once

namespace StimpiTest
{
	// Adds every C# [Test] method from Test-Scripts.dll as a GoogleTest test, named CSharp_<Class>.<Method>
	// Call after ScriptEngine::Init and before RUN_ALL_TESTS
	void RegisterCSharpTests();
}
