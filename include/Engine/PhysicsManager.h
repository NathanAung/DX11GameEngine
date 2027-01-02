#pragma once

// Jolt core
#include <Jolt/Jolt.h>
#include <Jolt/RegisterTypes.h>
#include <Jolt/Core/Factory.h>
#include <Jolt/Core/TempAllocator.h>
#include <Jolt/Core/JobSystemThreadPool.h>

// Physics system
#include <Jolt/Physics/PhysicsSettings.h>
#include <Jolt/Physics/PhysicsSystem.h>
#include <Jolt/Physics/Collision/Shape/BoxShape.h>
#include <Jolt/Physics/Collision/Shape/SphereShape.h>
#include <Jolt/Physics/Collision/Shape/CapsuleShape.h>
#include <Jolt/Physics/Collision/Shape/Shape.h> // JPH::ShapeRefC
#include <Jolt/Physics/Body/BodyCreationSettings.h>
#include <Jolt/Physics/Body/BodyActivationListener.h>
#include <Jolt/Physics/Body/MotionType.h>

#include "Engine/MathUtils.h"
#include "Engine/Scene.h"
#include <entt/entt.hpp>
#include <mutex>
#include <vector>

// for cache
#include <unordered_map>

// PhysicsManager handles Jolt initialization, update, and rigidbody creation/removal

namespace Layers {
    // Object layers
    constexpr JPH::ObjectLayer NON_MOVING = 0;
    constexpr JPH::ObjectLayer MOVING     = 1;
    constexpr JPH::ObjectLayer NUM_LAYERS = 2;
}

namespace BroadPhaseLayers {
    // Broadphase layers
    static const JPH::BroadPhaseLayer NON_MOVING(0);
    static const JPH::BroadPhaseLayer MOVING(1);
    static const JPH::uint NUM_LAYERS = 2;
}

// Broad phase layer interface
class BPLayerInterfaceImpl final : public JPH::BroadPhaseLayerInterface {
public:
    BPLayerInterfaceImpl() = default;

    // Map object layer -> broadphase layer
    JPH::BroadPhaseLayer GetBroadPhaseLayer(JPH::ObjectLayer inLayer) const override {
        switch (inLayer) {
        case Layers::NON_MOVING: return BroadPhaseLayers::NON_MOVING;
        case Layers::MOVING:     return BroadPhaseLayers::MOVING;
        default:                 return BroadPhaseLayers::MOVING;
        }
    }

#if defined(JPH_EXTERNAL_PROFILE) && JPH_EXTERNAL_PROFILE == JPH_EXTERNAL_PROFILE_COUNTERS
    // Optional: return a name for profiling
    const char* GetBroadPhaseLayerName(JPH::BroadPhaseLayer inLayer) const override {
        switch (inLayer.GetValue()) {
        case 0: return "NON_MOVING";
        case 1: return "MOVING";
        default: return "UNKNOWN";
        }
    }
#endif

	// Number of broadphase layers (some jolt builds require this)
    virtual uint32_t GetNumBroadPhaseLayers() const override {
        return BroadPhaseLayers::NUM_LAYERS;
    }
};

// Filter: object layer vs broadphase layer
class ObjectVsBroadPhaseLayerFilterImpl final : public JPH::ObjectVsBroadPhaseLayerFilter {
public:
    bool ShouldCollide(JPH::ObjectLayer inLayer1, JPH::BroadPhaseLayer inLayer2) const override {
        // Simple rules:
        // Static (NON_MOVING) should collide with MOVING
        // Dynamic (MOVING) collides with NON_MOVING and MOVING
        if (inLayer1 == Layers::NON_MOVING)
            return inLayer2 == BroadPhaseLayers::MOVING;
        if (inLayer1 == Layers::MOVING)
            return (inLayer2 == BroadPhaseLayers::NON_MOVING) || (inLayer2 == BroadPhaseLayers::MOVING);
        return true;
    }
};

// Filter: object layer vs object layer
class ObjectLayerPairFilterImpl final : public JPH::ObjectLayerPairFilter {
public:
    bool ShouldCollide(JPH::ObjectLayer inLayer1, JPH::ObjectLayer inLayer2) const override {
        // Static hits Dynamic
        // Dynamic hits Dynamic
        // Static ignores Static
        if (inLayer1 == Layers::NON_MOVING && inLayer2 == Layers::NON_MOVING) return false;
        return true;
    }
};

namespace Engine {

// Forward declarations
struct TransformComponent;
struct RigidBodyComponent;
class MeshManager;

// Detailed raycast result returned by CastRayHit
struct RayHit
{
    entt::entity entity = entt::null;
    DirectX::XMFLOAT3 point{ 0.0f, 0.0f, 0.0f };
    DirectX::XMFLOAT3 normal{ 0.0f, 1.0f, 0.0f };
    float distance = 0.0f;
    bool hit = false;
};

// Contact Listener to route collisions back to Lua
class PhysicsContactListener : public JPH::ContactListener {
public:
	// Constructor takes a pointer to the scene for callback routing
    PhysicsContactListener(Scene* scene) : m_scene(scene) {}

	// Called after detecting a collision between a body pair, but before calling OnContactAdded and before adding the contact constraint.
    virtual JPH::ValidateResult OnContactValidate(const JPH::Body& body1, const JPH::Body& body2, JPH::RVec3Arg baseOffset, const JPH::CollideShapeResult& collisionResult) override {
        return JPH::ValidateResult::AcceptAllContactsForThisBodyPair;
    }

	// Called whenever a new contact point is detected.
    virtual void OnContactAdded(const JPH::Body& body1, const JPH::Body& body2, const JPH::ContactManifold& manifold, JPH::ContactSettings& ioSettings) override;
	// Called whenever a contact point persists between frames.
    virtual void OnContactPersisted(const JPH::Body& body1, const JPH::Body& body2, const JPH::ContactManifold& manifold, JPH::ContactSettings& ioSettings) override {}
	// Called whenever a contact point is removed (e.g., bodies separate or go to sleep).
    virtual void OnContactRemoved(const JPH::SubShapeIDPair& subShapePair) override;

    // Executes all queued events on the main thread
    void FlushEvents();

private:
    Scene* m_scene = nullptr;

    // Thread-safe queue for deferred execution
    struct CollisionEvent {
        JPH::BodyID body1;
        JPH::BodyID body2;
		bool isEnter;       // true for OnCollisionEnter, false for OnCollisionExit
    };

	std::mutex m_eventMutex;                    // Mutex to protect access to the event queue
	std::vector<CollisionEvent> m_eventQueue;   // Queue of collision events to be processed on the main thread

    // Helper to safely invoke Lua callbacks
    void FireCollisionEvent(entt::entity targetEntity, entt::entity otherEntity, const std::string& functionName);
};

class PhysicsManager {
public:
	// Initialize Jolt physics system
    bool Initialize(Scene* scene);
	// Shutdown and cleanup
    void Shutdown();
	// Update physics simulation
    void Update(float deltaTime);

	// Access physics system for advanced usage
    JPH::PhysicsSystem* GetSystem() const { return m_physicsSystem; }
	// Access body interface for body manipulation
    JPH::BodyInterface& GetBodyInterface();

    // ECS bridge: create/remove bodies from components
	// Create the base shape first, then apply scaling and create body
    JPH::BodyID CreateRigidBody(entt::entity entity, const TransformComponent& tc, const RigidBodyComponent& rbc, const MeshManager& meshManager);
    
	// Remove body by ID
    void RemoveRigidBody(JPH::BodyID bodyID);

	// Raycast and return hit entity (or null if no hit)
    entt::entity CastRay(const Engine::Math::Ray& ray, entt::registry& registry);

    // Raycast and return hit details (entity, world point, surface normal, distance)
    RayHit CastRayHit(const Engine::Math::Ray& ray, entt::registry& registry);

    // Overlap queries returning all entities whose rigid bodies intersect the given shape
    std::vector<entt::entity> OverlapSphere(const DirectX::XMFLOAT3& center, float radius, entt::registry& registry);
    std::vector<entt::entity> OverlapBox(const DirectX::XMFLOAT3& center, const DirectX::XMFLOAT3& halfExtent, entt::registry& registry);

    // Teleport a body to match the current TransformComponent, and rebuild it if scale changed
    void ResetBodyTransform(const TransformComponent& tc, RigidBodyComponent& rbc, const MeshManager& meshManager);

private:
    // Helper: build the correct Jolt collision shape using RigidBodyComponent + Transform scale
    JPH::ShapeRefC CreatePhysicsShape(const TransformComponent& tc, const RigidBodyComponent& rbc, const MeshManager& meshManager);

private:
	JPH::TempAllocatorImpl* m_tempAllocator = nullptr;                  // for per-frame temporary allocations
	JPH::JobSystemThreadPool* m_jobSystem = nullptr;                    // for multithreading
	JPH::PhysicsSystem* m_physicsSystem = nullptr;                      // main physics system
	BPLayerInterfaceImpl* m_bpLayerInterface = nullptr;                 // broadphase layer interface
	ObjectVsBroadPhaseLayerFilterImpl* m_objVsBpLayerFilter = nullptr;  // object vs broadphase layer filter
	ObjectLayerPairFilterImpl* m_objLayerPairFilter = nullptr;          // object layer pair filter
	PhysicsContactListener* m_contactListener = nullptr;                // contact listener for collision events

    // Cache convex hull shapes per meshID to avoid rebuilding each time
    std::unordered_map<int, JPH::ShapeRefC> m_meshShapeCache;
};

}