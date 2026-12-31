#pragma once

#include "Stimpi/Scene/Entity.h"

#include "mono/metadata/appdomain.h"
#include "mono/metadata/class.h"
#include "mono/metadata/loader.h"
#include "mono/metadata/object.h"
#include "mono/metadata/reflection.h"
#include "mono/utils/mono-publib.h"

#include <glm/glm.hpp>

// The C++ side of Stimpi-ScriptCore/Source/InternalCalls.cs. Each file in this folder registers its own functions.
// Name and signature have to match the C# declaration.
#define ST_ADD_INTERNAL_CALL(Name)	mono_add_internal_call("Stimpi.InternalCalls::" #Name, (const void*)Name);

namespace Stimpi
{
	void RegisterEntityGlue();
	void RegisterRenderingGlue();
	void RegisterPhysicsGlue();
	void RegisterInputGlue();
	void RegisterContainersGlue();

	/* Used by more than one glue file */

	// Creates C# Entity[] from the list of entities
	MonoArray* CreateEntityArray(const std::vector<Entity>& entities);
	bool RigidBody2DComponent_SetTransform(uint32_t entityID, glm::vec2* position, float angle);
}
