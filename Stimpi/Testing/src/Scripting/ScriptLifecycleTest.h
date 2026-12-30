#pragma once

#include "Stimpi/Scene/Component.h"
#include "Stimpi/Scene/Scene.h"

#include <gtest/gtest.h>

using namespace Stimpi;

namespace StimpiTest
{
	// Runs the scripts in Test-Scripts/Source/Scripts in a real scene
	class ScriptLifecycleTest : public testing::Test
	{
	public:
		void SetUp() override;

	protected:
		static Entity AddScript(Scene* scene, const std::string& className, const std::string& name = "Scripted");
		Entity AddScript(const std::string& className, const std::string& name = "Scripted") { return AddScript(m_Scene, className, name); }

		static std::shared_ptr<ScriptInstance> GetInstance(Entity entity);

		// Reads a public field of the entity's script, fails the test if there is no such field
		template <typename T>
		static T GetField(Entity entity, const std::string& fieldName)
		{
			T value{};
			auto instance = GetInstance(entity);
			auto field = instance ? instance->GetFieldByName(fieldName) : nullptr;
			if (field)
				field->GetValue(&value);
			else
				ADD_FAILURE() << "No script field " << fieldName << " on entity " << (uint32_t)entity;
			return value;
		}

		static void SetEntityField(Entity entity, const std::string& fieldName, Entity value);
		static uint32_t GetEntityField(Entity entity, const std::string& fieldName);

		// Saves the active scene and loads it again, as the Editor does on Play and Stop
		void SaveScene();
		void LoadScene();

		static void RunFrames(Scene* scene, int count);
		void RunFrames(int count) { RunFrames(m_Scene, count); }

		static int CountByScript(Scene* scene, const std::string& className);

	protected:
		Scene* m_Scene = nullptr;	// the active scene
	};
}
