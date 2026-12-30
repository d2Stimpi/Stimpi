#include "stpch.h"
#include "Stimpi/Scripting/Glue/Glue.h"

#include "Stimpi/Log.h"
#include "Stimpi/Scene/Component.h"
#include "Stimpi/Scene/EntityManager.h"
#include "Stimpi/Scene/SceneManager.h"
#include "Stimpi/Scripting/MonoUtils.h"
#include "Stimpi/Scripting/ScriptEngine.h"

#include "box2d/b2_body.h"
#include "box2d/b2_math.h"

namespace Stimpi
{
	/* ======== RigidBody2DComponent ======== */

	static bool RigidBody2DComponent_GetRigidBodyType(uint32_t entityID, int* outType)
	{
		bool hasComponent = false;
		auto scene = SceneManager::Instance()->GetActiveScene();
		ST_CORE_ASSERT(!scene);
		auto entity = scene->GetEntityByHandle((entt::entity)entityID);
		ST_CORE_ASSERT(!entity);

		hasComponent = entity.HasComponent<RigidBody2DComponent>();
		if (hasComponent)
		{
			*outType = (int)entity.GetComponent<RigidBody2DComponent>().m_Type;
		}

		return hasComponent;
	}

	static bool RigidBody2DComponent_SetRigidBodyType(uint32_t entityID, int type)
	{
		bool hasComponent = false;
		auto scene = SceneManager::Instance()->GetActiveScene();
		ST_CORE_ASSERT(!scene);
		auto entity = scene->GetEntityByHandle((entt::entity)entityID);
		ST_CORE_ASSERT(!entity);

		hasComponent = entity.HasComponent<RigidBody2DComponent>();
		if (hasComponent)
		{
			auto& rb2d = entity.GetComponent<RigidBody2DComponent>();
			rb2d.m_Type = (RigidBody2DComponent::BodyType)type;
		}

		return hasComponent;
	}

	static bool RigidBody2DComponent_GetFixedRotation(uint32_t entityID, bool* outFixedRotation)
	{
		bool hasComponent = false;
		auto scene = SceneManager::Instance()->GetActiveScene();
		ST_CORE_ASSERT(!scene);
		auto entity = scene->GetEntityByHandle((entt::entity)entityID);
		ST_CORE_ASSERT(!entity);

		hasComponent = entity.HasComponent<RigidBody2DComponent>();
		if (hasComponent)
		{
			*outFixedRotation = (int)entity.GetComponent<RigidBody2DComponent>().m_FixedRotation;
		}

		return hasComponent;
	}

	static bool RigidBody2DComponent_SetFixedRotation(uint32_t entityID, bool fixedRotation)
	{
		bool hasComponent = false;
		auto scene = SceneManager::Instance()->GetActiveScene();
		ST_CORE_ASSERT(!scene);
		auto entity = scene->GetEntityByHandle((entt::entity)entityID);
		ST_CORE_ASSERT(!entity);

		hasComponent = entity.HasComponent<RigidBody2DComponent>();
		if (hasComponent)
		{
			auto& rb2d = entity.GetComponent<RigidBody2DComponent>();
			rb2d.m_FixedRotation = fixedRotation;
		}

		return hasComponent;
	}

	static bool RigidBody2DComponent_GetTransform(uint32_t entityID, glm::vec2* outPosition, float* outAngle)
	{
		bool hasComponent = false;
		auto scene = SceneManager::Instance()->GetActiveScene();
		ST_CORE_ASSERT(!scene);
		auto entity = scene->GetEntityByHandle((entt::entity)entityID);
		ST_CORE_ASSERT(!entity);

		hasComponent = entity.HasComponent<RigidBody2DComponent>();
		if (hasComponent)
		{
			auto& rb2d = entity.GetComponent<RigidBody2DComponent>();
			b2Body* body = (b2Body*)rb2d.m_RuntimeBody;
			b2Transform transform = body->GetTransform();
			
			*outPosition = glm::vec2(transform.p.x, transform.p.y);
			*outAngle = transform.q.GetAngle();
		}

		return hasComponent;
	}

	bool RigidBody2DComponent_SetTransform(uint32_t entityID, glm::vec2* position, float angle)
	{
		bool hasComponent = false;
		auto scene = SceneManager::Instance()->GetActiveScene();
		ST_CORE_ASSERT(!scene);
		auto entity = scene->GetEntityByHandle((entt::entity)entityID);
		ST_CORE_ASSERT(!entity);

		hasComponent = entity.HasComponent<RigidBody2DComponent>();
		if (hasComponent)
		{
			EntityManager::RigidBody2D_SetTransform(entity, *position, angle);
		}

		return hasComponent;
	}

	static bool RigidBody2DComponent_InitializePhysics2DBody(uint32_t entityID)
	{
		bool hasComponent = false;
		auto scene = SceneManager::Instance()->GetActiveScene();
		ST_CORE_ASSERT(!scene);
		auto entity = scene->GetEntityByHandle((entt::entity)entityID);
		ST_CORE_ASSERT(!entity);

		hasComponent = entity.HasComponent<RigidBody2DComponent>();
		if (hasComponent)
		{
			auto& rb2d = entity.GetComponent<RigidBody2DComponent>();
			if (rb2d.m_RuntimeBody != nullptr)
			{
				scene->DestroyPhysicsBody(entity);
			}
			scene->CreatePhysicsBody(entity);
		}

		return hasComponent;
	}

	static bool RigidBody2DComponent_SetDisabled(uint32_t entityID, bool enabled)
	{
		bool hasComponent = false;
		auto scene = SceneManager::Instance()->GetActiveScene();
		ST_CORE_ASSERT(!scene);
		auto entity = scene->GetEntityByHandle((entt::entity)entityID);
		ST_CORE_ASSERT(!entity);

		hasComponent = entity.HasComponent<RigidBody2DComponent>();
		if (hasComponent)
		{
			auto& rb2d = entity.GetComponent<RigidBody2DComponent>();
			if (rb2d.m_RuntimeBody)
			{
				scene->SetPhysicsEntityState(entity, enabled);
			}
		}

		return hasComponent;
	}

	static bool RigidBody2DComponent_IsDisabled(uint32_t entityID, bool* outEnabled)
	{
		bool hasComponent = false;
		auto scene = SceneManager::Instance()->GetActiveScene();
		ST_CORE_ASSERT(!scene);
		auto entity = scene->GetEntityByHandle((entt::entity)entityID);
		ST_CORE_ASSERT(!entity);

		hasComponent = entity.HasComponent<RigidBody2DComponent>();
		if (hasComponent)
		{
			auto& rb2d = entity.GetComponent<RigidBody2DComponent>();
			if (rb2d.m_RuntimeBody)
			{
				b2Body* body = (b2Body*)rb2d.m_RuntimeBody;
				*outEnabled = body->IsEnabled();
			}
		}

		return hasComponent;
	}

	/* ======== BoxCollider2DComponent ======== */

	static bool BoxCollider2DComponent_GetShape(uint32_t entityID, int* outShape)
	{
		bool hasComponent = false;
		auto scene = SceneManager::Instance()->GetActiveScene();
		ST_CORE_ASSERT(!scene);
		auto entity = scene->GetEntityByHandle((entt::entity)entityID);
		ST_CORE_ASSERT(!entity);

		hasComponent = entity.HasComponent<BoxCollider2DComponent>();
		if (hasComponent)
		{
			auto& bc2d = entity.GetComponent<BoxCollider2DComponent>();
			*outShape = (int)bc2d.m_ColliderShape;
		}

		return hasComponent;
	}

	static bool BoxCollider2DComponent_SetShape(uint32_t entityID, int shape)
	{
		bool hasComponent = false;
		auto scene = SceneManager::Instance()->GetActiveScene();
		ST_CORE_ASSERT(!scene);
		auto entity = scene->GetEntityByHandle((entt::entity)entityID);
		ST_CORE_ASSERT(!entity);

		hasComponent = entity.HasComponent<BoxCollider2DComponent>();
		if (hasComponent)
		{
			auto& bc2d = entity.GetComponent<BoxCollider2DComponent>();
			bc2d.m_ColliderShape = (BoxCollider2DComponent::Collider2DShape)shape;
		}

		return hasComponent;
	}

	static bool BoxCollider2DComponent_GetOffset(uint32_t entityID, glm::vec2* outOffset)
	{
		bool hasComponent = false;
		auto scene = SceneManager::Instance()->GetActiveScene();
		ST_CORE_ASSERT(!scene);
		auto entity = scene->GetEntityByHandle((entt::entity)entityID);
		ST_CORE_ASSERT(!entity);

		hasComponent = entity.HasComponent<BoxCollider2DComponent>();
		if (hasComponent)
		{
			auto& bc2d = entity.GetComponent<BoxCollider2DComponent>();
			*outOffset = bc2d.m_Offset;
		}

		return hasComponent;
	}

	static bool BoxCollider2DComponent_SetOffset(uint32_t entityID, glm::vec2* offset)
	{
		bool hasComponent = false;
		auto scene = SceneManager::Instance()->GetActiveScene();
		ST_CORE_ASSERT(!scene);
		auto entity = scene->GetEntityByHandle((entt::entity)entityID);
		ST_CORE_ASSERT(!entity);

		hasComponent = entity.HasComponent<BoxCollider2DComponent>();
		if (hasComponent)
		{
			auto& bc2d = entity.GetComponent<BoxCollider2DComponent>();
			bc2d.m_Offset = *offset;
		}

		return hasComponent;
	}

	static bool BoxCollider2DComponent_GetSize(uint32_t entityID, glm::vec2* outSize)
	{
		bool hasComponent = false;
		auto scene = SceneManager::Instance()->GetActiveScene();
		ST_CORE_ASSERT(!scene);
		auto entity = scene->GetEntityByHandle((entt::entity)entityID);
		ST_CORE_ASSERT(!entity);

		hasComponent = entity.HasComponent<BoxCollider2DComponent>();
		if (hasComponent)
		{
			auto& bc2d = entity.GetComponent<BoxCollider2DComponent>();
			*outSize = bc2d.m_Size;
		}

		return hasComponent;
	}

	static bool BoxCollider2DComponent_SetSize(uint32_t entityID, glm::vec2* size)
	{
		bool hasComponent = false;
		auto scene = SceneManager::Instance()->GetActiveScene();
		ST_CORE_ASSERT(!scene);
		auto entity = scene->GetEntityByHandle((entt::entity)entityID);
		ST_CORE_ASSERT(!entity);

		hasComponent = entity.HasComponent<BoxCollider2DComponent>();
		if (hasComponent)
		{
			auto& bc2d = entity.GetComponent<BoxCollider2DComponent>();
			bc2d.m_Size = *size;
		}

		return hasComponent;
	}

	static bool BoxCollider2DComponent_GetDensity(uint32_t entityID, float* outDensity)
	{
		bool hasComponent = false;
		auto scene = SceneManager::Instance()->GetActiveScene();
		ST_CORE_ASSERT(!scene);
		auto entity = scene->GetEntityByHandle((entt::entity)entityID);
		ST_CORE_ASSERT(!entity);

		hasComponent = entity.HasComponent<BoxCollider2DComponent>();
		if (hasComponent)
		{
			auto& bc2d = entity.GetComponent<BoxCollider2DComponent>();
			*outDensity = bc2d.m_Density;
		}

		return hasComponent;
	}

	static bool BoxCollider2DComponent_SetDensity(uint32_t entityID, float density)
	{
		bool hasComponent = false;
		auto scene = SceneManager::Instance()->GetActiveScene();
		ST_CORE_ASSERT(!scene);
		auto entity = scene->GetEntityByHandle((entt::entity)entityID);
		ST_CORE_ASSERT(!entity);

		hasComponent = entity.HasComponent<BoxCollider2DComponent>();
		if (hasComponent)
		{
			auto& bc2d = entity.GetComponent<BoxCollider2DComponent>();
			bc2d.m_Density = density;
		}

		return hasComponent;
	}

	static bool BoxCollider2DComponent_GetFriction(uint32_t entityID, float* outFriction)
	{
		bool hasComponent = false;
		auto scene = SceneManager::Instance()->GetActiveScene();
		ST_CORE_ASSERT(!scene);
		auto entity = scene->GetEntityByHandle((entt::entity)entityID);
		ST_CORE_ASSERT(!entity);

		hasComponent = entity.HasComponent<BoxCollider2DComponent>();
		if (hasComponent)
		{
			auto& bc2d = entity.GetComponent<BoxCollider2DComponent>();
			*outFriction = bc2d.m_Friction;
		}

		return hasComponent;
	}

	static bool BoxCollider2DComponent_SetFriction(uint32_t entityID, float friction)
	{
		bool hasComponent = false;
		auto scene = SceneManager::Instance()->GetActiveScene();
		ST_CORE_ASSERT(!scene);
		auto entity = scene->GetEntityByHandle((entt::entity)entityID);
		ST_CORE_ASSERT(!entity);

		hasComponent = entity.HasComponent<BoxCollider2DComponent>();
		if (hasComponent)
		{
			auto& bc2d = entity.GetComponent<BoxCollider2DComponent>();
			bc2d.m_Friction = friction;
		}

		return hasComponent;
	}

	static bool BoxCollider2DComponent_GetRestitution(uint32_t entityID, float* outRestitution)
	{
		bool hasComponent = false;
		auto scene = SceneManager::Instance()->GetActiveScene();
		ST_CORE_ASSERT(!scene);
		auto entity = scene->GetEntityByHandle((entt::entity)entityID);
		ST_CORE_ASSERT(!entity);

		hasComponent = entity.HasComponent<BoxCollider2DComponent>();
		if (hasComponent)
		{
			auto& bc2d = entity.GetComponent<BoxCollider2DComponent>();
			*outRestitution = bc2d.m_Restitution;
		}

		return hasComponent;
	}

	static bool BoxCollider2DComponent_SetRestitution(uint32_t entityID, float restitution)
	{
		bool hasComponent = false;
		auto scene = SceneManager::Instance()->GetActiveScene();
		ST_CORE_ASSERT(!scene);
		auto entity = scene->GetEntityByHandle((entt::entity)entityID);
		ST_CORE_ASSERT(!entity);

		hasComponent = entity.HasComponent<BoxCollider2DComponent>();
		if (hasComponent)
		{
			auto& bc2d = entity.GetComponent<BoxCollider2DComponent>();
			bc2d.m_Restitution = restitution;
		}

		return hasComponent;
	}

	static bool BoxCollider2DComponent_GetRestitutionThreshold(uint32_t entityID, float* outRestitutionThreshold)
	{
		bool hasComponent = false;
		auto scene = SceneManager::Instance()->GetActiveScene();
		ST_CORE_ASSERT(!scene);
		auto entity = scene->GetEntityByHandle((entt::entity)entityID);
		ST_CORE_ASSERT(!entity);

		hasComponent = entity.HasComponent<BoxCollider2DComponent>();
		if (hasComponent)
		{
			auto& bc2d = entity.GetComponent<BoxCollider2DComponent>();
			*outRestitutionThreshold = bc2d.m_RestitutionThreshold;
		}

		return hasComponent;
	}

	static bool BoxCollider2DComponent_SetRestitutionThreshold(uint32_t entityID, float restitutionThreshold)
	{
		bool hasComponent = false;
		auto scene = SceneManager::Instance()->GetActiveScene();
		ST_CORE_ASSERT(!scene);
		auto entity = scene->GetEntityByHandle((entt::entity)entityID);
		ST_CORE_ASSERT(!entity);

		hasComponent = entity.HasComponent<BoxCollider2DComponent>();
		if (hasComponent)
		{
			auto& bc2d = entity.GetComponent<BoxCollider2DComponent>();
			bc2d.m_RestitutionThreshold = restitutionThreshold;
		}

		return hasComponent;
	}

	static bool BoxCollider2DComponent_GetGroupIndex(uint32_t entityID, int16_t* outGroupIndex)
	{
		bool hasComponent = false;
		auto scene = SceneManager::Instance()->GetActiveScene();
		ST_CORE_ASSERT(!scene);
		auto entity = scene->GetEntityByHandle((entt::entity)entityID);
		ST_CORE_ASSERT(!entity);

		hasComponent = entity.HasComponent<BoxCollider2DComponent>();
		if (hasComponent)
		{
			auto& bc2d = entity.GetComponent<BoxCollider2DComponent>();
			*outGroupIndex = bc2d.m_GroupIndex;
		}

		return hasComponent;
	}

	static bool BoxCollider2DComponent_SetGroupIndex(uint32_t entityID, int16_t groupIndex)
	{
		bool hasComponent = false;
		auto scene = SceneManager::Instance()->GetActiveScene();
		ST_CORE_ASSERT(!scene);
		auto entity = scene->GetEntityByHandle((entt::entity)entityID);
		ST_CORE_ASSERT(!entity);

		hasComponent = entity.HasComponent<BoxCollider2DComponent>();
		if (hasComponent)
		{
			auto& bc2d = entity.GetComponent<BoxCollider2DComponent>();
			bc2d.m_GroupIndex = groupIndex;
		}

		return hasComponent;
	}

	/* ======== Physics ======== */

	// TODO: move under RigidBody2D section
	static bool Physics_ApplyForce(uint32_t entityID, glm::vec2* force, glm::vec2* point, bool wake)
	{
		bool hasComponent = false;
		auto scene = SceneManager::Instance()->GetActiveScene();
		ST_CORE_ASSERT(!scene);
		auto entity = scene->GetEntityByHandle((entt::entity)entityID);
		ST_CORE_ASSERT(!entity);

		hasComponent = entity.HasComponent<RigidBody2DComponent>();
		if (hasComponent)
		{
			auto& rb2d = entity.GetComponent<RigidBody2DComponent>();
			b2Body* body = (b2Body*)rb2d.m_RuntimeBody;
			body->ApplyForce({ force->x, force->y }, { point->x, point->y }, wake);
		}

		return hasComponent;
	}

	// TODO: move under RigidBody2D section
	static bool Physics_ApplyForceCenter(uint32_t entityID, glm::vec2* force, bool wake)
	{
		bool hasComponent = false;
		auto scene = SceneManager::Instance()->GetActiveScene();
		ST_CORE_ASSERT(!scene);
		auto entity = scene->GetEntityByHandle((entt::entity)entityID);
		ST_CORE_ASSERT(!entity);

		hasComponent = entity.HasComponent<RigidBody2DComponent>();
		if (hasComponent)
		{
			auto& rb2d = entity.GetComponent<RigidBody2DComponent>();
			b2Body* body = (b2Body*)rb2d.m_RuntimeBody;
			body->ApplyForceToCenter({ force->x, force->y }, wake);
		}

		return hasComponent;
	}

	// TODO: move under RigidBody2D section
	static bool Physics_ApplyLinearImpulse(uint32_t entityID, glm::vec2* impulse, glm::vec2* point, bool wake)
	{
		bool hasComponent = false;
		auto scene = SceneManager::Instance()->GetActiveScene();
		ST_CORE_ASSERT(!scene);
		auto entity = scene->GetEntityByHandle((entt::entity)entityID);
		ST_CORE_ASSERT(!entity);

		hasComponent = entity.HasComponent<RigidBody2DComponent>();
		if (hasComponent)
		{
			auto& rb2d = entity.GetComponent<RigidBody2DComponent>();
			b2Body* body = (b2Body*)rb2d.m_RuntimeBody;
			body->ApplyLinearImpulse({ impulse->x, impulse->y }, { point->x, point->y }, wake);
		}

		return hasComponent;
	}

	// TODO: move under RigidBody2D section
	static bool Physics_ApplyLinearImpulseCenter(uint32_t entityID, glm::vec2* impulse, bool wake)
	{
		bool hasComponent = false;
		auto scene = SceneManager::Instance()->GetActiveScene();
		ST_CORE_ASSERT(!scene);
		auto entity = scene->GetEntityByHandle((entt::entity)entityID);
		ST_CORE_ASSERT(!entity);

		hasComponent = entity.HasComponent<RigidBody2DComponent>();
		if (hasComponent)
		{
			auto& rb2d = entity.GetComponent<RigidBody2DComponent>();
			b2Body* body = (b2Body*)rb2d.m_RuntimeBody;
			body->ApplyLinearImpulseToCenter({ impulse->x, impulse->y }, wake);
		}

		return hasComponent;
	}

	static bool Physics_GetLinearVelocity(uint32_t entityID, glm::vec2* velocity)
	{
		bool hasComponent = false;
		auto scene = SceneManager::Instance()->GetActiveScene();
		ST_CORE_ASSERT(!scene);
		auto entity = scene->GetEntityByHandle((entt::entity)entityID);
		ST_CORE_ASSERT(!entity);

		hasComponent = entity.HasComponent<RigidBody2DComponent>();
		if (hasComponent)
		{
			auto& rb2d = entity.GetComponent<RigidBody2DComponent>();
			b2Body* body = (b2Body*)rb2d.m_RuntimeBody;
			auto& value = body->GetLinearVelocity();
			*velocity = { value.x, value.y };
		}

		return hasComponent;
	}

	static bool Physics_SetLinearVelocity(uint32_t entityID, glm::vec2* velocity)
	{
		bool hasComponent = false;
		auto scene = SceneManager::Instance()->GetActiveScene();
		ST_CORE_ASSERT(!scene);
		auto entity = scene->GetEntityByHandle((entt::entity)entityID);
		ST_CORE_ASSERT(!entity);

		hasComponent = entity.HasComponent<RigidBody2DComponent>();
		if (hasComponent)
		{
			auto& rb2d = entity.GetComponent<RigidBody2DComponent>();
			b2Body* body = (b2Body*)rb2d.m_RuntimeBody;
			if (body)
				body->SetLinearVelocity({velocity->x, velocity->y});
		}

		return hasComponent;
	}

	/* ======== Collision ======== */

	static bool Collision_GetImpactVelocity(uint32_t entityID, uint32_t otherID, glm::vec2* velocity)
	{
		auto scene = SceneManager::Instance()->GetActiveScene();
		ST_CORE_ASSERT(!scene);

		Collision* collision = Physics::FindCollision(entityID, otherID);
		if (collision)
		{
			*velocity = collision->m_ImpactVelocity;
			return true;
		}

		return false;
	}

	static MonoArray* Collision_GetContacts(uint32_t entityID, uint32_t otherID)
	{
		auto scene = SceneManager::Instance()->GetActiveScene();
		ST_CORE_ASSERT(!scene);

		//Collision* collision = Physics::FindCollision(entityID, otherID);
		Collision* collision = Physics::GetActiveCollision();
		if (collision)
		{
			MonoType* monoType = mono_reflection_type_from_name("Stimpi.Contact", ScriptEngine::GetCoreAssemblyImage());
			if (monoType)
			{
				uint32_t size = collision->m_Contacts.size();
				MonoClass* klass = mono_class_from_mono_type(monoType); // C# - ContactPoint struct
				MonoArray* monoArray = mono_array_new(ScriptEngine::GetAppDomain(), klass, size);
				ScopedGCHandle arrayHandle(monoArray);
				MonoReflectionType* monoReflectionType = mono_type_get_object(ScriptEngine::GetAppDomain(), monoType);
				uint32_t i = 0;
				for (auto& contact : collision->m_Contacts)
				{
					MonoObject* object = mono_object_new(ScriptEngine::GetAppDomain(), mono_class_from_mono_type(monoType));
					ScopedGCHandle objectHandle(object);
					mono_runtime_object_init(object);
					MonoClassField* point1Field = mono_class_get_field_from_name(klass, "Point");
					mono_field_set_value(object, point1Field, &contact.m_Point);
					MonoClassField* pointImpactVelocty = mono_class_get_field_from_name(klass, "ImpactVelocty");
					mono_field_set_value(object, pointImpactVelocty, &contact.m_ImpactVelocity);
					mono_array_setref(monoArray, i++, object);
				}
				return monoArray;
			}
		}
		else
		{
			ST_CORE_WARN("Collision_GetContacts: Collision not found. IDs {} and {}", entityID, otherID);
		}

		return nullptr;
	}

	void RegisterPhysicsGlue()
	{
		ST_ADD_INTERNAL_CALL(RigidBody2DComponent_GetRigidBodyType);
		ST_ADD_INTERNAL_CALL(RigidBody2DComponent_SetRigidBodyType);
		ST_ADD_INTERNAL_CALL(RigidBody2DComponent_GetFixedRotation);
		ST_ADD_INTERNAL_CALL(RigidBody2DComponent_SetFixedRotation);
		ST_ADD_INTERNAL_CALL(RigidBody2DComponent_GetTransform);
		ST_ADD_INTERNAL_CALL(RigidBody2DComponent_SetTransform);
		ST_ADD_INTERNAL_CALL(RigidBody2DComponent_InitializePhysics2DBody);
		ST_ADD_INTERNAL_CALL(RigidBody2DComponent_SetDisabled);
		ST_ADD_INTERNAL_CALL(RigidBody2DComponent_IsDisabled);

		ST_ADD_INTERNAL_CALL(BoxCollider2DComponent_GetShape);
		ST_ADD_INTERNAL_CALL(BoxCollider2DComponent_SetShape);
		ST_ADD_INTERNAL_CALL(BoxCollider2DComponent_GetOffset);
		ST_ADD_INTERNAL_CALL(BoxCollider2DComponent_SetOffset);
		ST_ADD_INTERNAL_CALL(BoxCollider2DComponent_GetSize);
		ST_ADD_INTERNAL_CALL(BoxCollider2DComponent_SetSize);
		ST_ADD_INTERNAL_CALL(BoxCollider2DComponent_GetDensity);
		ST_ADD_INTERNAL_CALL(BoxCollider2DComponent_SetDensity);
		ST_ADD_INTERNAL_CALL(BoxCollider2DComponent_GetFriction);
		ST_ADD_INTERNAL_CALL(BoxCollider2DComponent_SetFriction);
		ST_ADD_INTERNAL_CALL(BoxCollider2DComponent_GetRestitution);
		ST_ADD_INTERNAL_CALL(BoxCollider2DComponent_SetRestitution);
		ST_ADD_INTERNAL_CALL(BoxCollider2DComponent_GetRestitutionThreshold);
		ST_ADD_INTERNAL_CALL(BoxCollider2DComponent_SetRestitutionThreshold);
		ST_ADD_INTERNAL_CALL(BoxCollider2DComponent_GetGroupIndex);
		ST_ADD_INTERNAL_CALL(BoxCollider2DComponent_SetGroupIndex);

		ST_ADD_INTERNAL_CALL(Physics_ApplyForce);
		ST_ADD_INTERNAL_CALL(Physics_ApplyForceCenter);
		ST_ADD_INTERNAL_CALL(Physics_ApplyLinearImpulse);
		ST_ADD_INTERNAL_CALL(Physics_ApplyLinearImpulseCenter);
		ST_ADD_INTERNAL_CALL(Physics_GetLinearVelocity);
		ST_ADD_INTERNAL_CALL(Physics_SetLinearVelocity);

		ST_ADD_INTERNAL_CALL(Collision_GetImpactVelocity);
		ST_ADD_INTERNAL_CALL(Collision_GetContacts);
	}
}
