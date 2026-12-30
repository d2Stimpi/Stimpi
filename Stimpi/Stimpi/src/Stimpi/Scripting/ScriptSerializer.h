#pragma once

#include "Stimpi/Core/Core.h"
#include "Stimpi/Scripting/ScriptInstance.h"
#include "Stimpi/Scripting/ScriptObject.h"

#include <yaml-cpp/yaml.h>

namespace Stimpi
{
	class ST_API ScriptSeriaizer
	{
	public:
		static void RegisterSirializableTypes();

		// scene: the scene that owns the script instance. Entity references are saved as the
		// target's UUIDComponent value and resolved back to a handle in this scene on load.
		static void SerializeScriptField(YAML::Emitter& out, Scene* scene, ScriptObject* ownerObj, ScriptField* field);
		static void DeserializeScriptField(const YAML::Node& node, Scene* scene, ScriptObject* ownerObj, ScriptField* field);

		// All fields of a script instance. The ones that no longer exist in the class are skipped when loading
		static std::shared_ptr<const YAML::Node> SerializeFields(ScriptInstance& instance);
		static void DeserializeFields(const YAML::Node& fields, ScriptInstance& instance);

		// Scene loading creates entities in file order, so a referenced entity may not exist yet when a
		// field is read. Between Begin and Resolve, unresolved references are queued instead of dropped.
		// Resolve sets them once every entity exists and warns about any target that is still missing.
		static void BeginDeferredEntityReferences();
		static void ResolveDeferredEntityReferences();

		static std::string FieldTypeToString(FieldType type);
		static FieldType StringToFieldType(std::string type);
	};

	// TODO: Track potential scene load fails. Handle what the destructor does when the load fails. 
	// Currently this is harmless, because it only sets IDs on objects that still exist and warns about the rest.
	class ST_API DefferedEntityReferencesScope
	{
	public:
		DefferedEntityReferencesScope() { ScriptSeriaizer::BeginDeferredEntityReferences(); }
		~DefferedEntityReferencesScope() { ScriptSeriaizer::ResolveDeferredEntityReferences(); }

		DefferedEntityReferencesScope(const DefferedEntityReferencesScope&) = delete;
		DefferedEntityReferencesScope& operator=(const DefferedEntityReferencesScope&) = delete;
		DefferedEntityReferencesScope(DefferedEntityReferencesScope&&) = delete;
		DefferedEntityReferencesScope& operator=(DefferedEntityReferencesScope&&) = delete;
	};
}