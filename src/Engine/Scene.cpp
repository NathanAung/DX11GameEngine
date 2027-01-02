#include <DirectXMath.h>
#include "Engine/Scene.h"
#include "Engine/Components.h"
#include "Engine/AssetManager.h"
#include "Engine/PhysicsManager.h"
#include "Engine/InputManager.h"
#include "Engine/AudioManager.h"
#include "Engine/ScriptEntity.h"
#include "Engine/Systems.h"
#include "Engine/MathUtils.h"
#include "Engine/Renderer.h"
#include "Engine/MeshManager.h"
#include <algorithm>
#include <cmath>
#include <filesystem>

using namespace DirectX;

namespace Engine
{
    entt::entity Scene::CreateEntity(const std::string& name)
    {
        entt::entity e = registry.create();

        static uint64_t s_NextID = 1;
        registry.emplace<IDComponent>(e, IDComponent{ s_NextID++ });
        registry.emplace<NameComponent>(e, NameComponent{ name });
        registry.emplace<TransformComponent>(e, TransformComponent{});

        return e;
    }


    entt::entity Scene::CreateSampleEntity(const std::string& name)
    {
        entt::entity e = CreateEntity(name);

		// Add MeshRendererComponent
        registry.emplace<MeshRendererComponent>(e, MeshRendererComponent{});

		// Position at z = 5 looking toward -Z in LH space
        auto& tf = registry.get<TransformComponent>(e);
        tf.position = DirectX::XMFLOAT3{ 0.0f, 0.0f, 5.0f };
		// rotate 90 degrees around Y to face -Z
        /*XMVECTOR qy = XMQuaternionRotationAxis(XMVectorSet(0,0,1,0), XM_PIDIV2);
		XMStoreFloat4(&tf.rotation, qy);*/
		tf.scale = DirectX::XMFLOAT3{ 0.1f, 0.1f, 0.1f };   // temporary scale down since model is huge
        tf.isDirty = true;

        return e;
    }


    void Scene::SetDefaultAssets(UUID shaderID, UUID debugShaderID, UUID skyboxShaderID, UUID spriteShaderID, UUID cubeID, UUID sphereID, UUID capsuleID, UUID quadMeshID) {
        m_defaultShaderID = shaderID;
        m_debugShaderID = debugShaderID;
        m_skyboxShaderID = skyboxShaderID;
        m_cubeMeshID = cubeID;
        m_sphereMeshID = sphereID;
        m_capsuleMeshID = capsuleID;
        m_quadMeshID = quadMeshID;
        m_spriteShaderID = spriteShaderID;
    }


    entt::entity Scene::CreateCube(const std::string& name) {
        entt::entity e = CreateEntity(name);
        auto& mesh = registry.emplace<MeshRendererComponent>(e);
        mesh.meshID = m_cubeMeshID;
        return e;
    }


    entt::entity Scene::CreateSphere(const std::string& name) {
        entt::entity e = CreateEntity(name);
        auto& mesh = registry.emplace<MeshRendererComponent>(e);
        mesh.meshID = m_sphereMeshID;
        return e;
    }


    entt::entity Scene::CreateCapsule(const std::string& name) {
        entt::entity e = CreateEntity(name);
        auto& mesh = registry.emplace<MeshRendererComponent>(e);
        mesh.meshID = m_capsuleMeshID;
        return e;
    }


    entt::entity Scene::CreateEditorCamera(const std::string& name, unsigned width, unsigned height)
    {
        entt::entity e = CreateEntity(name);

        // Position at z = -5 looking toward +Z in LH space
        auto& tf = registry.get<TransformComponent>(e);
        tf.position = DirectX::XMFLOAT3{ 0.0f, 0.0f, -10.0f };
        tf.rotation = DirectX::XMFLOAT4{ 0.0f, 0.0f, 0.0f, 1.0f };
        tf.scale    = DirectX::XMFLOAT3{ 1.0f, 1.0f, 1.0f };
        tf.isDirty = true;

        // Attach camera, viewport, editor cam control
        registry.emplace<CameraComponent>(e, CameraComponent{});
        registry.emplace<ViewportComponent>(e, ViewportComponent{ width, height });
        registry.emplace<EditorCamControlComponent>(e, EditorCamControlComponent{});
        if (m_activeRenderCamera == entt::null)
            m_activeRenderCamera = e;
        return e;
    }


    entt::entity Scene::CreateGameCamera(const std::string& name, unsigned width, unsigned height)
    {
        entt::entity e = CreateEntity(name);

        // Position at z = -5 looking toward +Z in LH space
        auto& tf = registry.get<TransformComponent>(e);
        tf.position = DirectX::XMFLOAT3{ 0.0f, 0.0f, -10.0f };
        tf.rotation = DirectX::XMFLOAT4{ 0.0f, 0.0f, 0.0f, 1.0f };
        tf.scale    = DirectX::XMFLOAT3{ 1.0f, 1.0f, 1.0f };
        tf.isDirty = true;

        // Attach camera and viewport
        registry.emplace<CameraComponent>(e, CameraComponent{});
        registry.emplace<ViewportComponent>(e, ViewportComponent{ width, height });
        
        return e;
	}


    entt::entity Scene::CreateDirectionalLight(const char* name)
    {
        entt::entity e = CreateEntity(name);

        // Direction from Transform's rotation (identity then pitch down)
        auto& tc = registry.get<TransformComponent>(e);
        // pitch down by ~45 degrees around X
        XMVECTOR qx = XMQuaternionRotationAxis(XMVectorSet(1,0,0,0), XM_PIDIV4);
        XMStoreFloat4(&tc.rotation, qx);
        tc.position = XMFLOAT3(0, 0, 0);
        tc.isDirty = true;

        // White light, intensity 5.0
        LightComponent lc{};
        lc.color = XMFLOAT3(1.0f, 1.0f, 1.0f);
        lc.intensity = 5.0f;
        lc.type = LightType::Directional;
        registry.emplace<LightComponent>(e, lc);

        return e;
    }


    entt::entity Scene::CreatePointLight(const char* name,
                                         const DirectX::XMFLOAT3& position,
                                         const DirectX::XMFLOAT3& color,
                                         float intensity,
                                         float range)
    {
        entt::entity e = CreateEntity(name);

        auto& tc = registry.get<TransformComponent>(e);
        tc.position = position;
        tc.rotation = XMFLOAT4{ 0.0f, 0.0f, 0.0f, 1.0f };
        tc.scale    = XMFLOAT3{ 1.0f, 1.0f, 1.0f };
        tc.isDirty = true;

        LightComponent lc{};
        lc.color     = color;
        lc.intensity = intensity;
        lc.type      = LightType::Point;
        lc.range     = range;
        // spotAngle unused for point
        registry.emplace<LightComponent>(e, lc);

        return e;
    }


    entt::entity Scene::CreateSpotLight(const char* name,
                                        const DirectX::XMFLOAT3& position,
                                        const DirectX::XMFLOAT3& direction, // world-space forward
                                        const DirectX::XMFLOAT3& color,
                                        float intensity,
                                        float range,
                                        float spotAngleRadians)
    {
        entt::entity e = CreateEntity(name);

        // Build a quaternion that aligns +Z with desired direction (LH)
        // Compute basis from forward and world up
        XMVECTOR fwd = XMVector3Normalize(XMLoadFloat3(&direction));
        XMVECTOR worldUp = XMVectorSet(0, 1, 0, 0);
        // Handle degenerate up direction by adjusting if needed
        XMVECTOR right = XMVector3Normalize(XMVector3Cross(worldUp, fwd));
        XMVECTOR up = XMVector3Normalize(XMVector3Cross(fwd, right));

		// Create rotation matrix
        XMMATRIX basis;
        basis.r[0] = XMVectorSet(XMVectorGetX(right), XMVectorGetY(right), XMVectorGetZ(right), 0.0f);
        basis.r[1] = XMVectorSet(XMVectorGetX(up),    XMVectorGetY(up),    XMVectorGetZ(up),    0.0f);
        basis.r[2] = XMVectorSet(XMVectorGetX(fwd),   XMVectorGetY(fwd),   XMVectorGetZ(fwd),   0.0f);
        basis.r[3] = XMVectorSet(0, 0, 0, 1);

		// Convert to quaternion
        XMVECTOR q = XMQuaternionRotationMatrix(basis);
        q = XMQuaternionNormalize(q);

        auto& tc = registry.get<TransformComponent>(e);
        tc.position = position;
        XMStoreFloat4(&tc.rotation, q);
        tc.scale = XMFLOAT3{ 1.0f, 1.0f, 1.0f };
        tc.isDirty = true;

        LightComponent lc{};
        lc.color     = color;
        lc.intensity = intensity;
        lc.type      = LightType::Spot;
        lc.range     = range;
        lc.spotAngle = spotAngleRadians;
        registry.emplace<LightComponent>(e, lc);

        return e;
    }


    void Scene::UnparentEntity(entt::entity child)
    {
        if (!registry.valid(child) || !registry.all_of<RelationshipComponent>(child)) return;
        auto& childRel = registry.get<RelationshipComponent>(child);
        if (childRel.parent == entt::null) return; // Already a root

        auto& parentRel = registry.get<RelationshipComponent>(childRel.parent);

        // Remove from parent's child list
        if (parentRel.firstChild == child) {
            parentRel.firstChild = childRel.nextSibling;
        }

        // Repair sibling chain
        if (childRel.prevSibling != entt::null) {
            registry.get<RelationshipComponent>(childRel.prevSibling).nextSibling = childRel.nextSibling;
        }
        if (childRel.nextSibling != entt::null) {
            registry.get<RelationshipComponent>(childRel.nextSibling).prevSibling = childRel.prevSibling;
        }

        // Preserve World Transform
        if (registry.all_of<TransformComponent>(child)) {
            auto& tc = registry.get<TransformComponent>(child);
            DirectX::XMMATRIX world = DirectX::XMLoadFloat4x4(&tc.worldMatrix);
            DirectX::XMVECTOR s, r, t;
            DirectX::XMMatrixDecompose(&s, &r, &t, world);
            DirectX::XMStoreFloat3(&tc.scale, s);
            DirectX::XMStoreFloat4(&tc.rotation, r);
            DirectX::XMStoreFloat3(&tc.position, t);
            tc.isDirty = true;
        }

        // Clear child's links
        childRel.parent = entt::null;
        childRel.prevSibling = entt::null;
        childRel.nextSibling = entt::null;

        // Force matrix recalculation
        if (registry.all_of<TransformComponent>(child)) registry.get<TransformComponent>(child).isDirty = true;
    }

    void Scene::ParentEntity(entt::entity child, entt::entity parent)
    {
        if (child == parent || !registry.valid(child) || !registry.valid(parent)) return;

        // Check for cycles (is the new parent actually a descendant of the child?)
        entt::entity ancestor = parent;
        while (ancestor != entt::null) {
            if (ancestor == child) return; // Cycle detected, abort!
            if (!registry.all_of<RelationshipComponent>(ancestor)) break;
            ancestor = registry.get<RelationshipComponent>(ancestor).parent;
        }

        // Unparent from current parent
        UnparentEntity(child);

        // Convert World to Local relative to new parent
        if (registry.all_of<TransformComponent>(child) && registry.all_of<TransformComponent>(parent)) {
            auto& childTc = registry.get<TransformComponent>(child);
            auto& parentTc = registry.get<TransformComponent>(parent);

            DirectX::XMMATRIX childWorld = DirectX::XMLoadFloat4x4(&childTc.worldMatrix);
            DirectX::XMMATRIX parentWorld = DirectX::XMLoadFloat4x4(&parentTc.worldMatrix);

            DirectX::XMVECTOR det;
            DirectX::XMMATRIX parentInv = DirectX::XMMatrixInverse(&det, parentWorld);

            // New Local = Child World * Inverse(Parent World)
            DirectX::XMMATRIX newLocal = childWorld * parentInv;

            DirectX::XMVECTOR s, r, t;
            DirectX::XMMatrixDecompose(&s, &r, &t, newLocal);
            DirectX::XMStoreFloat3(&childTc.scale, s);
            DirectX::XMStoreFloat4(&childTc.rotation, r);
            DirectX::XMStoreFloat3(&childTc.position, t);
            childTc.isDirty = true;
        }

        // 3. Ensure both have RelationshipComponents
        auto& childRel = registry.get_or_emplace<RelationshipComponent>(child);
        auto& parentRel = registry.get_or_emplace<RelationshipComponent>(parent);

        // 4. Attach to new parent
        childRel.parent = parent;
        if (parentRel.firstChild == entt::null) {
            parentRel.firstChild = child;
        } else {
            // Find the last sibling and append
            entt::entity current = parentRel.firstChild;
            while (registry.get<RelationshipComponent>(current).nextSibling != entt::null) {
                current = registry.get<RelationshipComponent>(current).nextSibling;
            }
            registry.get<RelationshipComponent>(current).nextSibling = child;
            childRel.prevSibling = current;
        }

        // Force matrix recalculation
        if (registry.all_of<TransformComponent>(child)) registry.get<TransformComponent>(child).isDirty = true;
    }


    void Scene::DestroyEntity(entt::entity entity, Engine::PhysicsManager& physicsManager)
    {
        if (!registry.valid(entity)) return;

        // Cascade delete to all children
        if (registry.all_of<RelationshipComponent>(entity)) {
            auto& rel = registry.get<RelationshipComponent>(entity);
            entt::entity currentChild = rel.firstChild;
            while (currentChild != entt::null) {
                // Cache the next sibling before destroying the current child!
                entt::entity next = registry.get<RelationshipComponent>(currentChild).nextSibling;

                // Recursively destroy the child
                DestroyEntity(currentChild, physicsManager);

                currentChild = next;
            }
        }

        // Unparent this entity so its parent cleanly removes it from the linked list
        UnparentEntity(entity);

        // Existing Physics Cleanup
        if (registry.all_of<RigidBodyComponent>(entity)) {
            auto& rbc = registry.get<RigidBodyComponent>(entity);
            physicsManager.RemoveRigidBody(rbc.bodyID);
        }

        // Trigger Lua OnDestroy callbacks before the entity is deleted
        if (registry.all_of<LuaScriptComponent>(entity)) {
            auto& lsc = registry.get<LuaScriptComponent>(entity);
            for (auto& script : lsc.scripts) {
                if (script.isInitialized && script.OnDestroy.valid()) {
                    sol::protected_function destroyFunc = script.OnDestroy;
                    auto result = destroyFunc();
                    if (!result.valid()) {
                        sol::error err = result;
                        std::fprintf(stderr, "Lua Destroy Error in %s: %s\n", script.filepath.c_str(), err.what());
                    }
                }
            }
        }

        // Destroy the entity
        registry.destroy(entity);
    }


    void Scene::CopyToBackup()
    {
		// Clear backup registry and copy all entities and core components from main registry
        m_backupRegistry.clear();
        for (auto entity : registry.view<entt::entity>())
        {
            // Create the exact same entity ID in the backup registry
            auto copy = m_backupRegistry.create(entity);

            // Copy all core components if they exist
            if (registry.all_of<IDComponent>(entity)) m_backupRegistry.emplace<IDComponent>(copy, registry.get<IDComponent>(entity));
            if (registry.all_of<NameComponent>(entity)) m_backupRegistry.emplace<NameComponent>(copy, registry.get<NameComponent>(entity));
            if (registry.all_of<TransformComponent>(entity)) m_backupRegistry.emplace<TransformComponent>(copy, registry.get<TransformComponent>(entity));
            if (registry.all_of<RigidBodyComponent>(entity)) m_backupRegistry.emplace<RigidBodyComponent>(copy, registry.get<RigidBodyComponent>(entity));
            if (registry.all_of<MeshRendererComponent>(entity)) m_backupRegistry.emplace<MeshRendererComponent>(copy, registry.get<MeshRendererComponent>(entity));
            if (registry.all_of<LightComponent>(entity)) m_backupRegistry.emplace<LightComponent>(copy, registry.get<LightComponent>(entity));
            if (registry.all_of<CameraComponent>(entity)) m_backupRegistry.emplace<CameraComponent>(copy, registry.get<CameraComponent>(entity));
            if (registry.all_of<ViewportComponent>(entity)) m_backupRegistry.emplace<ViewportComponent>(copy, registry.get<ViewportComponent>(entity));
            if (registry.all_of<EditorCamControlComponent>(entity)) m_backupRegistry.emplace<EditorCamControlComponent>(copy, registry.get<EditorCamControlComponent>(entity));
            if (registry.all_of<RelationshipComponent>(entity)) m_backupRegistry.emplace<RelationshipComponent>(copy, registry.get<RelationshipComponent>(entity));
			if (registry.all_of<LuaScriptComponent>(entity)) m_backupRegistry.emplace<LuaScriptComponent>(copy, registry.get<LuaScriptComponent>(entity));
            if (registry.all_of<AudioComponent>(entity)) m_backupRegistry.emplace<AudioComponent>(copy, registry.get<AudioComponent>(entity));
            if (registry.all_of<SpriteRendererComponent>(entity)) m_backupRegistry.emplace<SpriteRendererComponent>(copy, registry.get<SpriteRendererComponent>(entity));
            if (registry.all_of<TextRendererComponent>(entity)) m_backupRegistry.emplace<TextRendererComponent>(copy, registry.get<TextRendererComponent>(entity));
        }
    }


    void Scene::RestoreFromBackup(Engine::PhysicsManager& physicsManager)
    {
        // Completely destroy all current Jolt bodies before resetting the registry
        auto physView = registry.view<RigidBodyComponent>();
        for (auto entity : physView)
        {
            physicsManager.RemoveRigidBody(physView.get<RigidBodyComponent>(entity).bodyID);
        }

        // Destroy all active audio handles before resetting
        auto audioView = registry.view<AudioComponent>();
        for (auto entity : audioView) {
            if (m_audioManager) {
                auto& ac = audioView.get<AudioComponent>(entity);
                if (ac.soundHandle) m_audioManager->DestroyAudio(ac.soundHandle);
            }
        }

		// Clear main registry and copy all entities and core components from backup registry
        registry.clear();
        for (auto entity : m_backupRegistry.view<entt::entity>())
        {
            auto restored = registry.create(entity);
            // Manually copy all core components back from the backup
            if (m_backupRegistry.all_of<IDComponent>(entity)) registry.emplace<IDComponent>(restored, m_backupRegistry.get<IDComponent>(entity));
            if (m_backupRegistry.all_of<NameComponent>(entity)) registry.emplace<NameComponent>(restored, m_backupRegistry.get<NameComponent>(entity));
            if (m_backupRegistry.all_of<TransformComponent>(entity)) registry.emplace<TransformComponent>(restored, m_backupRegistry.get<TransformComponent>(entity));
            if (m_backupRegistry.all_of<RigidBodyComponent>(entity)) 
            {
                auto rb = m_backupRegistry.get<RigidBodyComponent>(entity);
                // Invalidate the runtime state so Jolt creates a fresh body next frame
                rb.bodyID = JPH::BodyID();
                rb.bodyCreated = false;
                registry.emplace<RigidBodyComponent>(restored, rb);
            }
            if (m_backupRegistry.all_of<MeshRendererComponent>(entity)) registry.emplace<MeshRendererComponent>(restored, m_backupRegistry.get<MeshRendererComponent>(entity));
            if (m_backupRegistry.all_of<LightComponent>(entity)) registry.emplace<LightComponent>(restored, m_backupRegistry.get<LightComponent>(entity));
            if (m_backupRegistry.all_of<CameraComponent>(entity)) registry.emplace<CameraComponent>(restored, m_backupRegistry.get<CameraComponent>(entity));
            if (m_backupRegistry.all_of<ViewportComponent>(entity)) registry.emplace<ViewportComponent>(restored, m_backupRegistry.get<ViewportComponent>(entity));
            if (m_backupRegistry.all_of<EditorCamControlComponent>(entity)) registry.emplace<EditorCamControlComponent>(restored, m_backupRegistry.get<EditorCamControlComponent>(entity));
            if (m_backupRegistry.all_of<RelationshipComponent>(entity)) registry.emplace<RelationshipComponent>(restored, m_backupRegistry.get<RelationshipComponent>(entity));
			if (m_backupRegistry.all_of<LuaScriptComponent>(entity)) registry.emplace<LuaScriptComponent>(restored, m_backupRegistry.get<LuaScriptComponent>(entity));
            if (m_backupRegistry.all_of<AudioComponent>(entity)) {
                auto ac = m_backupRegistry.get<AudioComponent>(entity);
                // Reset runtime handle so it dynamically reloads a fresh copy on Play
                ac.soundHandle = nullptr;
                ac.isPlaying = false;
                ac.hasAutoPlayed = false;
                registry.emplace<AudioComponent>(restored, ac);
            }
            if (m_backupRegistry.all_of<SpriteRendererComponent>(entity)) registry.emplace<SpriteRendererComponent>(restored, m_backupRegistry.get<SpriteRendererComponent>(entity));
            if (m_backupRegistry.all_of<TextRendererComponent>(entity)) registry.emplace<TextRendererComponent>(restored, m_backupRegistry.get<TextRendererComponent>(entity));
        }

        // NOTE: Bodies are rebuilt by PhysicsSystem on the next frame from restored ECS state.
    }


    void Scene::SubmitForDestruction(entt::entity entity, float delay)
    {
        // Add to queue if not already queued
        for (const auto& pair : m_entitiesToDestroy) {
            if (pair.first == entity) return;
        }
        m_entitiesToDestroy.push_back({ entity, delay });
    }

    void Scene::ProcessDestructionQueue(Engine::PhysicsManager& physicsManager, float deltaTime)
    {
        // Iterate backward so we can safely erase elements while looping
        for (int i = (int)m_entitiesToDestroy.size() - 1; i >= 0; --i)
        {
            m_entitiesToDestroy[i].second -= deltaTime;

            // If the timer hits zero, destroy the entity and remove it from the queue
            if (m_entitiesToDestroy[i].second <= 0.0f)
            {
                DestroyEntity(m_entitiesToDestroy[i].first, physicsManager);
                m_entitiesToDestroy.erase(m_entitiesToDestroy.begin() + i);
            }
        }
    }


    void Scene::InitializeLuaBindings(Engine::InputManager* inputManager, Engine::PhysicsManager* physicsManager)
    {
        m_physicsManager = physicsManager;

		// Open basic Lua libraries
        m_lua.open_libraries(sol::lib::base, sol::lib::math, sol::lib::table, sol::lib::string);

        // Bind DirectX::XMFLOAT3 as Vector3
        m_lua.new_usertype<DirectX::XMFLOAT3>("Vector3",
            sol::constructors<DirectX::XMFLOAT3(), DirectX::XMFLOAT3(float, float, float)>(),
            "x", &DirectX::XMFLOAT3::x,
            "y", &DirectX::XMFLOAT3::y,
            "z", &DirectX::XMFLOAT3::z
        );

        // Bind TransformComponent
        m_lua.new_usertype<TransformComponent>("TransformComponent",
			// Expose position and scale as properties that mark the component dirty when set
            "position", sol::property(
                [](TransformComponent& tc) -> DirectX::XMFLOAT3 { return tc.position; },
                [](TransformComponent& tc, const DirectX::XMFLOAT3& pos) { tc.position = pos; tc.isDirty = true; }
            ),
            "scale", sol::property(
                [](TransformComponent& tc) -> DirectX::XMFLOAT3 { return tc.scale; },
                [](TransformComponent& tc, const DirectX::XMFLOAT3& scl) { tc.scale = scl; tc.isDirty = true; }
            ),
			// Alternatively, expose explicit setter methods for position and scale
            "SetPosition", [](TransformComponent& tc, float x, float y, float z) {
                tc.position = DirectX::XMFLOAT3(x, y, z);
                tc.isDirty = true;
            },
            "SetScale", [](TransformComponent& tc, float x, float y, float z) {
                tc.scale = DirectX::XMFLOAT3(x, y, z);
                tc.isDirty = true;
            },
            "SetEulerRotation", [](TransformComponent& tc, float pitchDeg, float yawDeg, float rollDeg) {
                tc.rotation = Engine::Math::EulerDegreesToQuaternion(DirectX::XMFLOAT3(pitchDeg, yawDeg, rollDeg));
                tc.isDirty = true;
            },
            "GetEulerRotation", [](const TransformComponent& tc) -> DirectX::XMFLOAT3 {
                return Engine::Math::QuaternionToEulerDegrees(tc.rotation);
            }
        );

        // Bind Component Enums
        m_lua.new_enum<Engine::MeshType>("MeshType", {
            { "Cube", Engine::MeshType::Cube },
            { "Sphere", Engine::MeshType::Sphere },
            { "Capsule", Engine::MeshType::Capsule },
            { "Custom", Engine::MeshType::Custom }
        });

        m_lua.new_enum<Engine::RBShape>("RBShape", {
            { "Box", Engine::RBShape::Box },
            { "Sphere", Engine::RBShape::Sphere },
            { "Capsule", Engine::RBShape::Capsule },
            { "Mesh", Engine::RBShape::Mesh }
        });

        m_lua.new_enum<Engine::RBMotion>("RBMotion", {
            { "Static", Engine::RBMotion::Static },
            { "Dynamic", Engine::RBMotion::Dynamic }
        });

        // Bind ScriptEntity wrapper
        m_lua.new_usertype<ScriptEntity>("Entity",
            sol::constructors<ScriptEntity(entt::entity, Engine::Scene*)>(),
            "GetTransform", &ScriptEntity::GetTransform,
            "GetName", &ScriptEntity::GetName,
            "GetForwardVector", &ScriptEntity::GetForwardVector,
            "GetRightVector", &ScriptEntity::GetRightVector,
            "ApplyLinearImpulse", &ScriptEntity::ApplyLinearImpulse,
            "SetLinearVelocity", &ScriptEntity::SetLinearVelocity,
            "GetLinearVelocity", &ScriptEntity::GetLinearVelocity,
            "Teleport", &ScriptEntity::Teleport,
            "Instantiate", &ScriptEntity::Instantiate,
            "InstantiateCube", &ScriptEntity::InstantiateCube,
            "InstantiateSphere", &ScriptEntity::InstantiateSphere,
            "Destroy", sol::overload(
                [](ScriptEntity& self) { self.Destroy(0.0f); },
                [](ScriptEntity& self, float delay) { self.Destroy(delay); }
            ),
            "AddMeshRenderer", &ScriptEntity::AddMeshRenderer,
            "AddRigidBody", &ScriptEntity::AddRigidBody,
            "AddLuaScript", &ScriptEntity::AddLuaScript,
            "AddAudioComponent", &ScriptEntity::AddAudioComponent,
            "PlayAudio", &ScriptEntity::PlayAudio,
            "StopAudio", &ScriptEntity::StopAudio,
            "SetAudioVolume", &ScriptEntity::SetAudioVolume,
            "SetAudioDistance", &ScriptEntity::SetAudioDistance,
            "IsActive", &ScriptEntity::IsActive,
            "SetActive", &ScriptEntity::SetActive,
            "SetActiveRecursive", &ScriptEntity::SetActiveRecursive,
            "SetParent", &ScriptEntity::SetParent,
            "HasMesh", &ScriptEntity::HasMesh,
            "HasRigidBody", &ScriptEntity::HasRigidBody,
            "HasLight", &ScriptEntity::HasLight,
            "HasAudio", &ScriptEntity::HasAudio,
            "HasScript", &ScriptEntity::HasScript,
            "SetMesh", &ScriptEntity::SetMesh,
            "SetAlbedo", &ScriptEntity::SetAlbedo,
            "SetNormal", &ScriptEntity::SetNormal,
            "SetORM", &ScriptEntity::SetORM,
            "SetBaseColor", &ScriptEntity::SetBaseColor,
            "SetRoughness", &ScriptEntity::SetRoughness,
            "SetMetallic", &ScriptEntity::SetMetallic,
            "SetLightColor", &ScriptEntity::SetLightColor,
            "SetLightIntensity", &ScriptEntity::SetLightIntensity,
            "SetSprite", &ScriptEntity::SetSprite,
            "SetSpriteTint", &ScriptEntity::SetSpriteTint,
            "SetText", &ScriptEntity::SetText,
            "SetTextColor", &ScriptEntity::SetTextColor,
            "SetTextPosition", &ScriptEntity::SetTextPosition,
            "SetFont", &ScriptEntity::SetFont,
			"AddSpriteRenderer", &ScriptEntity::AddSpriteRenderer,
			"AddTextRenderer", &ScriptEntity::AddTextRenderer
        );

        // Expose Engine::Key Enum 
        m_lua.new_enum<Engine::Key>("Key", {
            { "A", Engine::Key::A }, { "B", Engine::Key::B }, { "C", Engine::Key::C }, { "D", Engine::Key::D },
            { "E", Engine::Key::E }, { "F", Engine::Key::F }, { "G", Engine::Key::G }, { "H", Engine::Key::H },
            { "I", Engine::Key::I }, { "J", Engine::Key::J }, { "K", Engine::Key::K }, { "L", Engine::Key::L },
            { "M", Engine::Key::M }, { "N", Engine::Key::N }, { "O", Engine::Key::O }, { "P", Engine::Key::P },
            { "Q", Engine::Key::Q }, { "R", Engine::Key::R }, { "S", Engine::Key::S }, { "T", Engine::Key::T },
            { "U", Engine::Key::U }, { "V", Engine::Key::V }, { "W", Engine::Key::W }, { "X", Engine::Key::X },
            { "Y", Engine::Key::Y }, { "Z", Engine::Key::Z },
            { "Num0", Engine::Key::Num0 }, { "Num1", Engine::Key::Num1 }, { "Num2", Engine::Key::Num2 },
            { "Num3", Engine::Key::Num3 }, { "Num4", Engine::Key::Num4 }, { "Num5", Engine::Key::Num5 },
            { "Num6", Engine::Key::Num6 }, { "Num7", Engine::Key::Num7 }, { "Num8", Engine::Key::Num8 },
            { "Num9", Engine::Key::Num9 },
            { "Up", Engine::Key::Up }, { "Down", Engine::Key::Down }, { "Left", Engine::Key::Left }, { "Right", Engine::Key::Right },
            { "Space", Engine::Key::Space }, { "Escape", Engine::Key::Escape }, { "Enter", Engine::Key::Enter },
            { "Tab", Engine::Key::Tab }, { "Backspace", Engine::Key::Backspace },
            { "LShift", Engine::Key::LShift }, { "RShift", Engine::Key::RShift },
            { "LControl", Engine::Key::LControl }, { "RControl", Engine::Key::RControl },
            { "LAlt", Engine::Key::LAlt }, { "RAlt", Engine::Key::RAlt }
            });

        // Bind InputManager
        m_lua.new_usertype<Engine::InputManager>("InputManager",
            "IsKeyDown", &Engine::InputManager::IsKeyDown,
            "IsKeyPressed", &Engine::InputManager::IsKeyPressed,
            "IsKeyReleased", &Engine::InputManager::IsKeyReleased
        );

        // Register Global Input Pointer
        m_lua["Input"] = inputManager;

        // Global Physics Table
        sol::table physicsTable = m_lua.create_named_table("Physics");

        // Expose CastRay(originX, originY, originZ, dirX, dirY, dirZ)
        physicsTable["CastRay"] = [this, physicsManager](float ox, float oy, float oz, float dx, float dy, float dz) -> sol::object
            {
                Engine::Math::Ray ray;
                ray.origin = DirectX::XMFLOAT3(ox, oy, oz);
                ray.direction = DirectX::XMFLOAT3(dx, dy, dz);

                entt::entity hit = this->CastRay(ray, *physicsManager);

                if (hit != entt::null) {
                    // Wrap the raw entity ID into a ScriptEntity and return it to Lua
                    return sol::make_object(this->m_lua, ScriptEntity(hit, this));
                }

                // Return 'nil' if the ray hit nothing
                return sol::make_object(this->m_lua, sol::nil);
            };

        // Expose CastRayHit(originX, originY, originZ, dirX, dirY, dirZ) -> { entity, point, normal, distance } | nil
        physicsTable["CastRayHit"] = [this, physicsManager](float ox, float oy, float oz, float dx, float dy, float dz) -> sol::object
            {
                if (!physicsManager) {
                    return sol::make_object(this->m_lua, sol::nil);
                }

                Engine::Math::Ray ray;
                ray.origin = DirectX::XMFLOAT3(ox, oy, oz);
                ray.direction = DirectX::XMFLOAT3(dx, dy, dz);

                Engine::RayHit hit = physicsManager->CastRayHit(ray, this->registry);
                if (hit.hit) {
                    sol::table result = this->m_lua.create_table();
                    result["entity"] = ScriptEntity(hit.entity, this);
                    result["point"] = hit.point;
                    result["normal"] = hit.normal;
                    result["distance"] = hit.distance;
                    return result;
                }

                // OBB fallback for non-rigid-body entities (matches CastRay behavior)
                DirectX::XMVECTOR dirVec = DirectX::XMLoadFloat3(&ray.direction);
                float dirLenSq = DirectX::XMVectorGetX(DirectX::XMVector3LengthSq(dirVec));
                if (dirLenSq <= 1e-12f) {
                    return sol::make_object(this->m_lua, sol::nil);
                }
                dirVec = DirectX::XMVector3Normalize(dirVec);
                DirectX::XMStoreFloat3(&ray.direction, dirVec);

                float closestDistance = FLT_MAX;
                entt::entity hitEntity = entt::null;
                auto view = this->registry.view<Engine::TransformComponent>();
                for (auto entity : view)
                {
                    if (this->registry.all_of<Engine::RigidBodyComponent>(entity)) continue;
                    if (entity == this->m_activeRenderCamera) continue;
                    if (this->registry.all_of<Engine::NameComponent>(entity) &&
                        !this->registry.get<Engine::NameComponent>(entity).isActive) continue;

                    const auto& tc = view.get<Engine::TransformComponent>(entity);
                    float dist = 0.0f;
                    if (Engine::Math::RayIntersectsOBB(ray, tc.position, tc.scale, tc.rotation, dist) && dist < closestDistance) {
                        closestDistance = dist;
                        hitEntity = entity;
                    }
                }

                if (hitEntity != entt::null) {
                    DirectX::XMVECTOR originVec = DirectX::XMLoadFloat3(&ray.origin);
                    DirectX::XMVECTOR hitPosVec = DirectX::XMVectorAdd(originVec, DirectX::XMVectorScale(dirVec, closestDistance));
                    DirectX::XMFLOAT3 hitPos{};
                    DirectX::XMStoreFloat3(&hitPos, hitPosVec);

                    // Approximate surface normal from the closest local OBB face
                    const auto& tc = this->registry.get<Engine::TransformComponent>(hitEntity);
                    DirectX::XMVECTOR rotQ = DirectX::XMQuaternionNormalize(DirectX::XMLoadFloat4(&tc.rotation));
                    DirectX::XMVECTOR localPos = DirectX::XMVector3Rotate(
                        DirectX::XMVectorSubtract(hitPosVec, DirectX::XMLoadFloat3(&tc.position)),
                        DirectX::XMQuaternionInverse(rotQ)
                    );
                    DirectX::XMFLOAT3 lp{};
                    DirectX::XMStoreFloat3(&lp, localPos);
                    float nx = fabsf(lp.x) / std::max(fabsf(tc.scale.x) * 0.5f, 1e-5f);
                    float ny = fabsf(lp.y) / std::max(fabsf(tc.scale.y) * 0.5f, 1e-5f);
                    float nz = fabsf(lp.z) / std::max(fabsf(tc.scale.z) * 0.5f, 1e-5f);
                    DirectX::XMVECTOR localNormal = DirectX::XMVectorSet(0.0f, 1.0f, 0.0f, 0.0f);
                    if (nx >= ny && nx >= nz)
                        localNormal = DirectX::XMVectorSet(lp.x >= 0.0f ? 1.0f : -1.0f, 0.0f, 0.0f, 0.0f);
                    else if (ny >= nx && ny >= nz)
                        localNormal = DirectX::XMVectorSet(0.0f, lp.y >= 0.0f ? 1.0f : -1.0f, 0.0f, 0.0f);
                    else
                        localNormal = DirectX::XMVectorSet(0.0f, 0.0f, lp.z >= 0.0f ? 1.0f : -1.0f, 0.0f);

                    DirectX::XMFLOAT3 worldNormal{};
                    DirectX::XMStoreFloat3(&worldNormal, DirectX::XMVector3Rotate(localNormal, rotQ));

                    sol::table result = this->m_lua.create_table();
                    result["entity"] = ScriptEntity(hitEntity, this);
                    result["point"] = hitPos;
                    result["normal"] = worldNormal;
                    result["distance"] = closestDistance;
                    return result;
                }

                return sol::make_object(this->m_lua, sol::nil);
            };

        // Expose OverlapSphere(cx, cy, cz, radius) -> { Entity, ... }
        physicsTable["OverlapSphere"] = [this, physicsManager](float cx, float cy, float cz, float radius) -> sol::table
            {
                sol::table result = this->m_lua.create_table();
                if (!physicsManager) return result;

                auto hits = physicsManager->OverlapSphere(DirectX::XMFLOAT3(cx, cy, cz), radius, this->registry);
                for (size_t i = 0; i < hits.size(); ++i) {
                    result[i + 1] = ScriptEntity(hits[i], this);
                }
                return result;
            };

        // Expose OverlapBox(cx, cy, cz, hx, hy, hz) -> { Entity, ... }
        physicsTable["OverlapBox"] = [this, physicsManager](float cx, float cy, float cz, float hx, float hy, float hz) -> sol::table
            {
                sol::table result = this->m_lua.create_table();
                if (!physicsManager) return result;

                auto hits = physicsManager->OverlapBox(DirectX::XMFLOAT3(cx, cy, cz), DirectX::XMFLOAT3(hx, hy, hz), this->registry);
                for (size_t i = 0; i < hits.size(); ++i) {
                    result[i + 1] = ScriptEntity(hits[i], this);
                }
                return result;
            };

        // Global Scene Table
        sol::table sceneTable = m_lua.create_named_table("Scene");

        // Expose FindEntityByName
        sceneTable["FindEntityByName"] = [this](const std::string& name) -> sol::object
            {
                entt::entity found = this->FindEntityByName(name);
                if (found != entt::null) {
                    return sol::make_object(this->m_lua, ScriptEntity(found, this));
                }
                return sol::make_object(this->m_lua, sol::nil);
            };

        // Global Time Table
        sol::table timeTable = m_lua.create_named_table("Time");
		timeTable["deltaTime"] = 0.0f;  // This will be updated each frame in the Scene::Update method

        // Global Game Table
        sol::table gameTable = m_lua.create_named_table("Game");
		gameTable["Restart"] = [this]() { this->m_requestRestart = true; }; // Request a restart of the current scene
		gameTable["Quit"] = [this]() { this->m_requestQuit = true; };       // Request the application to quit
    }


    void Scene::Clear(Engine::PhysicsManager& physicsManager)
    {
        // Destroy all Jolt bodies
        auto physView = registry.view<RigidBodyComponent>();
        for (auto entity : physView) {
            auto& rb = physView.get<RigidBodyComponent>(entity);
            if (!rb.bodyID.IsInvalid()) {
                physicsManager.RemoveRigidBody(rb.bodyID);
            }
        }

        // Destroy all active Audio handles
        auto audioView = registry.view<AudioComponent>();
        for (auto entity : audioView) {
            if (m_audioManager) {
                auto& ac = audioView.get<AudioComponent>(entity);
                if (ac.soundHandle) {
                    m_audioManager->DestroyAudio(ac.soundHandle);
                }
            }
        }

        // Wipe the EnTT registry and reset states
        registry.clear();
        m_entitiesToDestroy.clear();
        m_activeRenderCamera = entt::null;
        m_currentScenePath = "";
    }


    void Scene::GenerateDefaultSetup(Engine::PhysicsManager& physicsManager)
    {
        // Completely clear the current scene and physics bodies
        Clear(physicsManager);

        // Create the Editor Camera (Required for the Editor UI to function)
        CreateEditorCamera("Editor Camera", 1280, 720);

        // Create a default Game Camera
        CreateGameCamera("Main Camera", 1280, 720);

        // Create a default Directional Light
        CreateDirectionalLight("Sun Light");

        // Create a default Ground Plane
        entt::entity ground = CreateEntity("Ground");

        auto& tc = registry.get<Engine::TransformComponent>(ground);
        tc.position = DirectX::XMFLOAT3(0.0f, -5.0f, 0.0f);
        tc.scale = DirectX::XMFLOAT3(20.0f, 0.1f, 20.0f);

        Engine::RigidBodyComponent rb{};
        rb.shape = Engine::RBShape::Box;
        rb.motionType = Engine::RBMotion::Static;
        registry.emplace<Engine::RigidBodyComponent>(ground, rb);

        // Safely assign the dynamically fetched Cube UUID
        Engine::MeshRendererComponent rend{};
        rend.meshID = GetCubeMeshID();
        rend.roughness = 0.1f;
        rend.metallic = 0.2f;
        registry.emplace<Engine::MeshRendererComponent>(ground, rend);
    }


    void Scene::StartPlayMode()
    {
        // Snapshot the scene before simulation starts
        CopyToBackup();
        Engine::ScriptSystemInit(*this);

        // Switch to Game Camera
        auto camView = registry.view<Engine::CameraComponent>();
        for (auto entity : camView)
        {
            if (!registry.all_of<Engine::EditorCamControlComponent>(entity) && registry.get<NameComponent>(entity).isActive)
            {
                m_activeRenderCamera = entity;
                break;
            }
        }
    }


    void Scene::StopPlayMode(entt::entity editorCameraFallback, Engine::PhysicsManager& physicsManager)
    {
        Engine::ScriptSystemShutdown(*this);
        Engine::ScriptSystemShutdown(*this);

        // Restore the original scene state and reset all physics bodies
        RestoreFromBackup(physicsManager);

        // Revert to Editor Camera
        m_activeRenderCamera = editorCameraFallback;
    }


    entt::entity Scene::CastRay(const Engine::Math::Ray& ray, Engine::PhysicsManager& physicsManager)
    {
        // Try Physics Manager first
        entt::entity hitEntity = physicsManager.CastRay(ray, registry);

        // FALLBACK: If physics didn't hit anything, test mathematical bounding boxes
        if (hitEntity == entt::null)
        {
            float closestDistance = FLT_MAX;
            auto view = registry.view<Engine::TransformComponent>();

            for (auto entity : view)
            {
                // Skip entities that have a RigidBody (physics already tested them and missed)
                if (registry.all_of<Engine::RigidBodyComponent>(entity)) continue;

                // Skip the camera we are currently looking through to prevent self-intersection
                if (entity == m_activeRenderCamera) continue;

                // Skip inactive entities
                if (registry.all_of<Engine::NameComponent>(entity)) {
                    if (!registry.get<Engine::NameComponent>(entity).isActive) continue;
                }

                auto& tc = view.get<Engine::TransformComponent>(entity);
                float distance = 0.0f;

                // Use the new MathUtils helper
                if (Engine::Math::RayIntersectsOBB(ray, tc.position, tc.scale, tc.rotation, distance))
                {
                    if (distance < closestDistance)
                    {
                        closestDistance = distance;
                        hitEntity = entity;
                    }
                }
            }
        }

        return hitEntity;
    }


    entt::entity Scene::InstantiateModel(const std::string& filepath, Engine::Renderer& renderer, Engine::MeshManager& meshManager)
    {
        if (!m_assetManager) return entt::null;

        // Trigger the MeshManager to parse the file via Assimp.
        // This will return an array of UUIDs representing the separated sub-meshes.
        std::vector<Engine::UUID> loadedMeshes = meshManager.LoadModel(renderer.GetDevice(), *m_assetManager, filepath);

        if (loadedMeshes.empty()) return entt::null;

        // Create the Parent Entity
        // We extract the filename (e.g., "model") to name the parent logically.
        std::string modelName = std::filesystem::path(filepath).stem().string();
        entt::entity parentEntity = CreateEntity(modelName);

        // Iterate through all discovered sub-meshes and generate children
        for (size_t i = 0; i < loadedMeshes.size(); ++i)
        {
            // Name the child dynamically (e.g., "model_mesh_0")
            std::string childName = modelName + "_mesh_" + std::to_string(i);
            entt::entity childEntity = CreateEntity(childName);

            // Attach a MeshRenderer to the child and assign the specific sub-mesh UUID
            auto& mr = registry.emplace<MeshRendererComponent>(childEntity);
            mr.meshID = loadedMeshes[i];

            // Set a default material so it renders visibly
            mr.matType = MaterialType::LitColor;
            mr.baseColor = DirectX::XMFLOAT4(0.8f, 0.8f, 0.8f, 1.0f);

            // Snap the child to the parent hierarchy
            ParentEntity(childEntity, parentEntity);
        }

        return parentEntity;
    }


    entt::entity Scene::FindEntityByName(const std::string& name)
    {
        auto view = registry.view<NameComponent>();
        for (auto entity : view)
        {
            if (view.get<NameComponent>(entity).name == name)
            {
                return entity;
            }
        }
        return entt::null;
    }
}