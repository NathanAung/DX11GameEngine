#pragma once
#include <entt/entt.hpp>
#include <string>
#include "Engine/AssetManager.h"
#include "Engine/Scene.h"
#include "Engine/Components.h"
#include "Engine/PhysicsManager.h"
#include "Engine/AudioManager.h"

// ScriptEntity is a wrapper around an EnTT entity that provides convenient access to components and scene context for scripting purposes. 
// It allows Lua scripts to interact with entities without needing direct access to the registry or scene internals.

namespace Engine
{
    class ScriptEntity
    {
    public:
		// Constructor takes an EnTT entity and a pointer to the scene for context
        ScriptEntity(entt::entity entity, Scene* scene)
            : m_entity(entity), m_scene(scene)
        {
        }

		// Accessor for the TransformComponent, which is commonly used for position/rotation/scale
        TransformComponent& GetTransform()
        {
            return m_scene->registry.get<TransformComponent>(m_entity);
        }

		// Accessor for the NameComponent, returns the name or "Unknown" if not present
        std::string GetName()
        {
            if (m_scene->registry.all_of<NameComponent>(m_entity))
            {
                return m_scene->registry.get<NameComponent>(m_entity).name;
            }
            return "Unknown";
        }

        // --- ACTIVATION API ---

        bool IsActive()
        {
            if (m_scene && m_scene->registry.all_of<NameComponent>(m_entity)) {
                return m_scene->registry.get<NameComponent>(m_entity).isActive;
            }
            return false;
        }

        void SetActive(bool active)
        {
            if (m_scene && m_scene->registry.all_of<NameComponent>(m_entity)) {
                m_scene->registry.get<NameComponent>(m_entity).isActive = active;
            }
        }

        void SetActiveRecursive(bool active)
        {
            if (m_scene) {
                SetActiveRecursiveInternal(m_scene, m_entity, active);
            }
        }

        // --- HIERARCHY API ---

        // Maps directly to the engine's intrusive linked-list parenting system
        void SetParent(ScriptEntity parentEntity)
        {
            if (m_scene) {
                // We can access the private m_entity of the passed ScriptEntity because we are in the same class scope
                m_scene->ParentEntity(m_entity, parentEntity.m_entity);
            }
        }

        // --- COMPONENT SAFETY CHECKS ---

        bool HasMesh() { return m_scene && m_scene->registry.all_of<MeshRendererComponent>(m_entity); }
        bool HasRigidBody() { return m_scene && m_scene->registry.all_of<RigidBodyComponent>(m_entity); }
        bool HasLight() { return m_scene && m_scene->registry.all_of<LightComponent>(m_entity); }
        bool HasAudio() { return m_scene && m_scene->registry.all_of<AudioComponent>(m_entity); }
        bool HasScript() { return m_scene && m_scene->registry.all_of<LuaScriptComponent>(m_entity); }

		// --- DIRECTIONAL VECTORS ---

        // Method to get the forward direction vector (+Z rotated by the entity's quaternion)
        DirectX::XMFLOAT3 GetForwardVector()
        {
            if (m_scene && m_scene->registry.all_of<TransformComponent>(m_entity)) {
                auto& tc = m_scene->registry.get<TransformComponent>(m_entity);
                DirectX::XMVECTOR q = DirectX::XMLoadFloat4(&tc.rotation);
                DirectX::XMVECTOR forward = DirectX::XMVector3Rotate(DirectX::XMVectorSet(0.0f, 0.0f, 1.0f, 0.0f), DirectX::XMQuaternionNormalize(q));

                DirectX::XMFLOAT3 fwd{};
                DirectX::XMStoreFloat3(&fwd, forward);
                return fwd;
            }
            return DirectX::XMFLOAT3(0.0f, 0.0f, 1.0f); // Default forward
        }

        // Method to get the right direction vector (+X rotated by the entity's quaternion)
        DirectX::XMFLOAT3 GetRightVector()
        {
            if (m_scene && m_scene->registry.all_of<TransformComponent>(m_entity)) {
                auto& tc = m_scene->registry.get<TransformComponent>(m_entity);
                DirectX::XMVECTOR q = DirectX::XMLoadFloat4(&tc.rotation);

                // +X is the base right vector in a Left-Handed coordinate system
                DirectX::XMVECTOR right = DirectX::XMVector3Rotate(DirectX::XMVectorSet(1.0f, 0.0f, 0.0f, 0.0f), DirectX::XMQuaternionNormalize(q));

                DirectX::XMFLOAT3 r{};
                DirectX::XMStoreFloat3(&r, right);
                return r;
            }
            return DirectX::XMFLOAT3(1.0f, 0.0f, 0.0f); // Default right
        }


		// --- ENTITY INSTANTIATION AND DESTRUCTION API --- 

        ScriptEntity Instantiate(const std::string& name)
        {
            if (m_scene) return ScriptEntity(m_scene->CreateEntity(name), m_scene);
            return ScriptEntity(entt::null, nullptr);
        }

        ScriptEntity InstantiateCube(const std::string& name)
        {
            if (m_scene) return ScriptEntity(m_scene->CreateCube(name), m_scene);
            return ScriptEntity(entt::null, nullptr);
        }

        ScriptEntity InstantiateSphere(const std::string& name)
        {
            if (m_scene) return ScriptEntity(m_scene->CreateSphere(name), m_scene);
            return ScriptEntity(entt::null, nullptr);
        }

        void Destroy(float delay = 0.0f)
        {
            if (m_scene) m_scene->SubmitForDestruction(m_entity, delay);
        }

		// --- COMPONENT ADDITION API ---

        void AddMeshRenderer(MeshType type)
        {
            if (m_scene && m_scene->registry.valid(m_entity)) {
                auto& mr = m_scene->registry.get_or_emplace<MeshRendererComponent>(m_entity);

                if (type == MeshType::Cube) mr.meshID = m_scene->GetCubeMeshID();
                else if (type == MeshType::Sphere) mr.meshID = m_scene->GetSphereMeshID();
                else if (type == MeshType::Capsule) mr.meshID = m_scene->GetCapsuleMeshID();
				else if (type == MeshType::Custom) mr.meshID = 0; // Custom mesh will be set later

                mr.matType = MaterialType::LitColor;
            }
        }

        void AddRigidBody(RBShape shape, RBMotion motion, float size, float mass, float restitution)
        {
            if (m_scene && m_scene->registry.valid(m_entity)) {
                auto& rb = m_scene->registry.get_or_emplace<RigidBodyComponent>(m_entity);
                rb.shape = shape;
                rb.motionType = motion;
                rb.mass = mass;
                rb.restitution = restitution;

                // Map the 'size' parameter appropriately based on the selected shape
                if (shape == RBShape::Sphere) {
                    rb.radius = size;
                }
                else if (shape == RBShape::Box) {
                    rb.halfExtent = { size, size, size };
                }
                else if (shape == RBShape::Capsule) {
                    rb.radius = size;
                    rb.height = size * 2.0f; // Calculate a sensible default height based on radius
                }
                else if (shape == RBShape::Mesh) {
                    // For mesh colliders, we can set a default scale multiplier based on the 'size' parameter
                    rb.colliderScale = { size, size, size };
				}

                // If it already had a body, remove it so Jolt generates a fresh one next frame
                if (!rb.bodyID.IsInvalid() && m_scene->GetPhysicsManager()) {
                    m_scene->GetPhysicsManager()->RemoveRigidBody(rb.bodyID);
                }
                rb.bodyID = JPH::BodyID();
                rb.bodyCreated = false;
            }
        }

        void AddAudioComponent(const std::string& filepath, bool is3D, bool loop, bool playOnCreate)
        {
            if (m_scene && m_scene->registry.valid(m_entity)) {
                auto& ac = m_scene->registry.get_or_emplace<AudioComponent>(m_entity);

                // Translate the human-readable string into a UUID 
                if (m_scene->GetAssetManager()) {
                    ac.audioID = m_scene->GetAssetManager()->ImportAsset(filepath, Engine::AssetType::Audio);
                }

                ac.is3D = is3D;
                ac.loop = loop;
                ac.playOnCreate = playOnCreate;
            }
        }

        void AddLuaScript(const std::string& filepath)
        {
            if (m_scene && m_scene->registry.valid(m_entity)) {
                auto& scriptComp = m_scene->registry.get_or_emplace<LuaScriptComponent>(m_entity);
                ScriptInstance newScript;
                newScript.filepath = filepath;
                scriptComp.scripts.push_back(newScript);
            }
        }

        void AddSpriteRenderer()
        {
            if (m_scene && m_scene->registry.valid(m_entity)) {
                auto& sr = m_scene->registry.get_or_emplace<SpriteRendererComponent>(m_entity);
            }
		}

        void AddTextRenderer()
        {
            if (m_scene && m_scene->registry.valid(m_entity)) {
                auto& tr = m_scene->registry.get_or_emplace<TextRendererComponent>(m_entity);
            }
		}

        // --- RENDERING & ASSET MUTATION API ---

        void SetMesh(const std::string& filepath)
        {
            if (m_scene && m_scene->registry.all_of<MeshRendererComponent>(m_entity)) {
                auto& mr = m_scene->registry.get<MeshRendererComponent>(m_entity);
                if (m_scene->GetAssetManager()) {
                    mr.meshID = m_scene->GetAssetManager()->ImportAsset(filepath, Engine::AssetType::ModelFile);
                }
            }
        }

        void SetAlbedo(const std::string& filepath)
        {
            if (m_scene && m_scene->registry.all_of<MeshRendererComponent>(m_entity)) {
                auto& mr = m_scene->registry.get<MeshRendererComponent>(m_entity);
                if (m_scene->GetAssetManager()) {
                    mr.albedoMapID = m_scene->GetAssetManager()->ImportAsset(filepath, Engine::AssetType::Texture);
                    mr.matType = MaterialType::Textured; // Automatically switch to textured mode
                }
            }
        }

        void SetNormal(const std::string& filepath)
        {
            if (m_scene && m_scene->registry.all_of<MeshRendererComponent>(m_entity)) {
                auto& mr = m_scene->registry.get<MeshRendererComponent>(m_entity);
                if (m_scene->GetAssetManager()) {
                    mr.normalMapID = m_scene->GetAssetManager()->ImportAsset(filepath, Engine::AssetType::Texture);
                    mr.matType = MaterialType::Textured;
                }
            }
        }

        void SetORM(const std::string& filepath)
        {
            if (m_scene && m_scene->registry.all_of<MeshRendererComponent>(m_entity)) {
                auto& mr = m_scene->registry.get<MeshRendererComponent>(m_entity);
                if (m_scene->GetAssetManager()) {
                    mr.ormMapID = m_scene->GetAssetManager()->ImportAsset(filepath, Engine::AssetType::Texture);
                    mr.matType = MaterialType::Textured;
                }
            }
        }

        void SetBaseColor(float r, float g, float b, float a)
        {
            if (m_scene && m_scene->registry.all_of<MeshRendererComponent>(m_entity)) {
                auto& mr = m_scene->registry.get<MeshRendererComponent>(m_entity);
                mr.baseColor = DirectX::XMFLOAT4(r, g, b, a);
            }
        }

        void SetRoughness(float roughness)
        {
            if (m_scene && m_scene->registry.all_of<MeshRendererComponent>(m_entity)) {
                auto& mr = m_scene->registry.get<MeshRendererComponent>(m_entity);
                mr.roughness = std::max(0.0f, std::min(roughness, 1.0f));
            }
        }

        void SetMetallic(float metallic)
        {
            if (m_scene && m_scene->registry.all_of<MeshRendererComponent>(m_entity)) {
                auto& mr = m_scene->registry.get<MeshRendererComponent>(m_entity);
                mr.metallic = std::max(0.0f, std::min(metallic, 1.0f));
            }
        }

        // --- LIGHTING API ---

        void SetLightColor(float r, float g, float b)
        {
            if (m_scene && m_scene->registry.all_of<LightComponent>(m_entity)) {
                auto& lc = m_scene->registry.get<LightComponent>(m_entity);
                lc.color = DirectX::XMFLOAT3(r, g, b);
            }
        }

        void SetLightIntensity(float intensity)
        {
            if (m_scene && m_scene->registry.all_of<LightComponent>(m_entity)) {
                auto& lc = m_scene->registry.get<LightComponent>(m_entity);
                lc.intensity = intensity;
            }
        }

        // --- UI SPRITE API ---

        void SetSprite(const std::string& filepath)
        {
            if (m_scene && m_scene->registry.all_of<SpriteRendererComponent>(m_entity)) {
                auto& sr = m_scene->registry.get<SpriteRendererComponent>(m_entity);
                if (m_scene->GetAssetManager()) {
                    sr.textureID = m_scene->GetAssetManager()->ImportAsset(filepath, Engine::AssetType::Texture);
                }
            }
        }

        void SetSpriteTint(float r, float g, float b, float a)
        {
            if (m_scene && m_scene->registry.all_of<SpriteRendererComponent>(m_entity)) {
                auto& sr = m_scene->registry.get<SpriteRendererComponent>(m_entity);
                sr.tintColor = DirectX::XMFLOAT4(r, g, b, a);
            }
        }

        // --- UI TEXT API ---

        void SetText(const std::string& text)
        {
            if (m_scene && m_scene->registry.all_of<TextRendererComponent>(m_entity)) {
                auto& tr = m_scene->registry.get<TextRendererComponent>(m_entity);
                tr.text = text;
            }
        }

        void SetTextColor(float r, float g, float b, float a)
        {
            if (m_scene && m_scene->registry.all_of<TextRendererComponent>(m_entity)) {
                auto& tr = m_scene->registry.get<TextRendererComponent>(m_entity);
                tr.color = DirectX::XMFLOAT4(r, g, b, a);
            }
        }

        void SetTextPosition(float x, float y)
        {
            if (m_scene && m_scene->registry.all_of<TextRendererComponent>(m_entity)) {
                auto& tr = m_scene->registry.get<TextRendererComponent>(m_entity);
                tr.position = DirectX::XMFLOAT2(x, y);
            }
		}

        void SetFont(const std::string& filepath, float size)
        {
            if (m_scene && m_scene->registry.all_of<TextRendererComponent>(m_entity)) {
                auto& tr = m_scene->registry.get<TextRendererComponent>(m_entity);
                tr.fontSize = size;
                if (m_scene->GetAssetManager()) {
                    // Append the virtual size tag so the JIT compiler knows how to bake it
                    std::string virtualPath = filepath + "?size=" + std::to_string((int)size);
                    tr.fontID = m_scene->GetAssetManager()->ImportAsset(virtualPath, Engine::AssetType::Font);
                }
            }
        }

        // --- PHYSICS API --- 

        // Method to apply a linear impulse to the entity's rigid body, if it has one
        void ApplyLinearImpulse(float x, float y, float z)
        {
            if (m_scene && m_scene->GetPhysicsManager() && m_scene->registry.all_of<RigidBodyComponent>(m_entity)) {
                auto& rb = m_scene->registry.get<RigidBodyComponent>(m_entity);
                if (!rb.bodyID.IsInvalid()) {
                    m_scene->GetPhysicsManager()->GetBodyInterface().AddImpulse(rb.bodyID, JPH::Vec3(x, y, z));
                }
            }
        }

        // Method to forcefully set the linear velocity of the entity
        void SetLinearVelocity(float x, float y, float z)
        {
            if (m_scene && m_scene->GetPhysicsManager() && m_scene->registry.all_of<RigidBodyComponent>(m_entity)) {
                auto& rb = m_scene->registry.get<RigidBodyComponent>(m_entity);
                if (!rb.bodyID.IsInvalid()) {
                    // Activate the body in case it went to sleep
                    m_scene->GetPhysicsManager()->GetBodyInterface().SetLinearVelocity(rb.bodyID, JPH::Vec3(x, y, z));
                }
            }
        }

        // Method to read the current linear velocity
        DirectX::XMFLOAT3 GetLinearVelocity()
        {
            if (m_scene && m_scene->GetPhysicsManager() && m_scene->registry.all_of<RigidBodyComponent>(m_entity)) {
                auto& rb = m_scene->registry.get<RigidBodyComponent>(m_entity);
                if (!rb.bodyID.IsInvalid()) {
                    JPH::Vec3 vel = m_scene->GetPhysicsManager()->GetBodyInterface().GetLinearVelocity(rb.bodyID);
                    return DirectX::XMFLOAT3(vel.GetX(), vel.GetY(), vel.GetZ());
                }
            }
            return DirectX::XMFLOAT3(0.0f, 0.0f, 0.0f);
        }

        // Instantly move the entity (and its Jolt rigid body, if any) while clearing momentum
        void Teleport(float x, float y, float z)
        {
            if (!m_scene || !m_scene->registry.valid(m_entity) || !m_scene->registry.all_of<TransformComponent>(m_entity))
                return;

            auto& tc = m_scene->registry.get<TransformComponent>(m_entity);
            tc.position = DirectX::XMFLOAT3(x, y, z);
            tc.isDirty = true;

            if (!m_scene->GetPhysicsManager() || !m_scene->registry.all_of<RigidBodyComponent>(m_entity))
                return;

            auto& rb = m_scene->registry.get<RigidBodyComponent>(m_entity);
            if (rb.bodyID.IsInvalid())
                return;

            // Compute world position by walking up the parent chain so parented entities teleport cleanly
            DirectX::XMVECTOR worldPos = DirectX::XMVectorSet(x, y, z, 1.0f);
            entt::entity current = m_entity;
            while (m_scene->registry.all_of<RelationshipComponent>(current))
            {
                entt::entity parent = m_scene->registry.get<RelationshipComponent>(current).parent;
                if (parent == entt::null || !m_scene->registry.valid(parent) || !m_scene->registry.all_of<TransformComponent>(parent))
                    break;

                const auto& ptc = m_scene->registry.get<TransformComponent>(parent);
                DirectX::XMMATRIX parentLocal =
                    DirectX::XMMatrixScaling(ptc.scale.x, ptc.scale.y, ptc.scale.z) *
                    DirectX::XMMatrixRotationQuaternion(DirectX::XMLoadFloat4(&ptc.rotation)) *
                    DirectX::XMMatrixTranslation(ptc.position.x, ptc.position.y, ptc.position.z);
                worldPos = DirectX::XMVector3TransformCoord(worldPos, parentLocal);
                current = parent;
            }

            DirectX::XMFLOAT3 wp{};
            DirectX::XMStoreFloat3(&wp, worldPos);

            JPH::BodyInterface& bi = m_scene->GetPhysicsManager()->GetBodyInterface();
            bi.SetPositionAndRotation(rb.bodyID, JPH::RVec3(wp.x, wp.y, wp.z), bi.GetRotation(rb.bodyID), JPH::EActivation::Activate);
            if (rb.motionType == RBMotion::Dynamic)
            {
                bi.SetLinearAndAngularVelocity(rb.bodyID, JPH::Vec3::sZero(), JPH::Vec3::sZero());
            }
        }

        


		// --- AUDIO API --- 

        void PlayAudio()
        {
            if (m_scene && m_scene->registry.valid(m_entity) && m_scene->registry.all_of<AudioComponent>(m_entity)) {
                auto& ac = m_scene->registry.get<AudioComponent>(m_entity);
                if (m_scene->GetAudioManager() && ac.soundHandle) {
                    // Force restart if already playing
                    if (ac.isPlaying) m_scene->GetAudioManager()->StopAudio(ac.soundHandle);
                    m_scene->GetAudioManager()->PlayAudio(ac.soundHandle);
                    ac.isPlaying = true;
                }
                else if (!ac.soundHandle && ac.audioID != 0 && m_scene->GetAudioManager() && m_scene->GetAssetManager()) {
                    // Load and play immediately if not loaded yet (Pass AssetManager for UUID lookup)
                    ac.soundHandle = m_scene->GetAudioManager()->LoadSound(ac.audioID, *m_scene->GetAssetManager(), ac.is3D, ac.loop);
                    if (ac.soundHandle) {
                        m_scene->GetAudioManager()->PlayAudio(ac.soundHandle);
                        ac.isPlaying = true;
                    }
                }
            }
        }

        void StopAudio()
        {
            if (m_scene && m_scene->registry.valid(m_entity) && m_scene->registry.all_of<AudioComponent>(m_entity)) {
                auto& ac = m_scene->registry.get<AudioComponent>(m_entity);
                if (m_scene->GetAudioManager() && ac.soundHandle && ac.isPlaying) {
                    m_scene->GetAudioManager()->StopAudio(ac.soundHandle);
                    ac.isPlaying = false;
                }
            }
        }

        void SetAudioVolume(float volume)
        {
            if (m_scene && m_scene->registry.valid(m_entity) && m_scene->registry.all_of<AudioComponent>(m_entity)) {
                auto& ac = m_scene->registry.get<AudioComponent>(m_entity);
                // Clamp mathematically to prevent script errors pushing negative volumes
                ac.volume = std::max(0.0f, std::min(volume, 1.0f));
            }
        }

        void SetAudioDistance(float minDistance, float maxDistance)
        {
            if (m_scene && m_scene->registry.valid(m_entity) && m_scene->registry.all_of<AudioComponent>(m_entity)) {
                auto& ac = m_scene->registry.get<AudioComponent>(m_entity);
                ac.minDistance = std::max(0.0f, minDistance);
                ac.maxDistance = std::max(ac.minDistance, maxDistance);
                if (m_scene->GetAudioManager() && ac.soundHandle && ac.is3D) {
                    m_scene->GetAudioManager()->SetAudioAttenuation(ac.soundHandle, ac.minDistance, ac.maxDistance);
                }
            }
        }

    private:
        static void SetActiveRecursiveInternal(Scene* scene, entt::entity entity, bool active)
        {
            if (!scene || entity == entt::null || !scene->registry.valid(entity))
                return;

            if (scene->registry.all_of<NameComponent>(entity)) {
                scene->registry.get<NameComponent>(entity).isActive = active;
            }

            if (scene->registry.all_of<RelationshipComponent>(entity)) {
                entt::entity child = scene->registry.get<RelationshipComponent>(entity).firstChild;
                while (child != entt::null && scene->registry.valid(child)) {
                    entt::entity next = scene->registry.all_of<RelationshipComponent>(child)
                        ? scene->registry.get<RelationshipComponent>(child).nextSibling
                        : entt::null;
                    SetActiveRecursiveInternal(scene, child, active);
                    child = next;
                }
            }
        }

		entt::entity m_entity;  // The EnTT entity ID that this ScriptEntity wraps
		Scene* m_scene;         // Pointer to the scene for accessing the registry and physics manager
    };
}