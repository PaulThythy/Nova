#include "Editor/EditorScenes.h"

#include <algorithm>
#include <array>
#include <random>
#include <string>

#include <glm/glm.hpp>
#include <glm/gtc/constants.hpp>

#include "Asset/AssetManager.h"
#include "Asset/Assets/MeshAsset.h"
#include "Math/Camera.h"
#include "Math/Light.h"
#include "Renderer/RHI/RHI_ShaderUniforms.h"
#include "Scene/Components/CameraComponent.h"
#include "Scene/Components/LightComponent.h"
#include "Scene/Components/MeshComponent.h"
#include "Scene/Components/MeshRendererComponent.h"
#include "Scene/Components/TransformComponent.h"

namespace Nova::Editor {

    using namespace Core::Scene::Components;
    using Core::Asset::AssetHandle;
    using Core::Asset::AssetManager;
    using Core::Asset::Assets::MeshAsset;
    using Core::Asset::Assets::MeshAssetDesc;
    using Core::Math::Camera;
    using Core::Math::Light;
    using Core::Math::LightType;
    using Core::Scene::Scene;

    namespace {

        AssetHandle<MeshAsset> LoadMesh(const char* uri) {
            auto handle = AssetManager::Get().Acquire<MeshAsset>(uri, MeshAssetDesc{ .m_AABBTreeDepth = 1 });
            AssetManager::Get().Load(handle);
            return handle;
        }

        void AddMainCamera(Scene& scene, const glm::vec3& position) {
            auto camera = std::make_shared<Camera>(
                position, glm::vec3(0.0f), glm::vec3(0.0f, 1.0f, 0.0f),
                45.0f, 16.0f / 9.0f, 0.1f, 10000.0f, true);

            const entt::entity entity = scene.CreateEntity("Camera");
            scene.GetRegistry().emplace<CameraComponent>(entity, camera, true);
            scene.SetMainCamera(entity);
        }

        entt::entity AddMesh(Scene& scene, const std::string& name, const AssetHandle<MeshAsset>& mesh,
                             const glm::vec3& translation, const glm::vec3& rotation, const glm::vec3& scale,
                             const glm::vec3& baseColor = glm::vec3(1.0f)) {
            auto& registry = scene.GetRegistry();
            const entt::entity entity = scene.CreateEntity(name);
            registry.emplace<TransformComponent>(entity, translation, rotation, scale);

            Core::Renderer::RHI::MaterialGPU material{};
            material.m_BaseColor = baseColor;
            registry.emplace<MeshRendererComponent>(entity, material);
            registry.emplace<MeshComponent>(entity, mesh);
            return entity;
        }

        void AddDirectionalLight(Scene& scene, const glm::vec3& position) {
            const entt::entity entity = scene.CreateEntity("DirectionalLight");
            scene.GetRegistry().emplace<TransformComponent>(entity,
                position, glm::vec3(0.0f, 0.0f, glm::radians(-119.0f)), glm::vec3(1.0f));

            // Direction follows TransformComponent::m_Rotation (local +X axis).
            auto light = std::make_shared<Light>();
            light->m_Type = LightType::Directional;
            light->m_Color = glm::vec3(1.0f);
            light->m_Intensity = 3.0f;
            light->m_LightShadow = true;
            light->m_ShadowBiasConstant = 0.5f;
            light->m_ShadowBiasSlope = 1.0f;
            light->m_ShadowNormalBias = -0.05f;
            scene.GetRegistry().emplace<LightComponent>(entity, light);
        }

    } // namespace

    std::unique_ptr<Scene> CreateStarterScene(const std::string& name) {
        auto scene = std::make_unique<Scene>(name);
        AddMainCamera(*scene, glm::vec3(6.0f, 4.0f, 6.0f));
        AddMesh(*scene, "Ground", LoadMesh("Engine://Primitives/Plane"),
            glm::vec3(0.0f), glm::vec3(0.0f), glm::vec3(10.0f), glm::vec3(0.8f));
        AddMesh(*scene, "Cube", LoadMesh("Engine://Primitives/Cube"),
            glm::vec3(0.0f, 0.5f, 0.0f), glm::vec3(0.0f), glm::vec3(1.0f), glm::vec3(0.2f, 0.6f, 1.0f));
        AddDirectionalLight(*scene, glm::vec3(0.0f, 8.0f, 0.0f));
        return scene;
    }

    std::unique_ptr<Scene> CreateDefaultScene() {
        auto scene = std::make_unique<Scene>("Scene_test");
        AddMainCamera(*scene, glm::vec3(5.0f, 5.0f, 5.0f));

        AddMesh(*scene, "Suzanne", LoadMesh("Samples://Meshes/suzanne.obj"),
            glm::vec3(3.5f, 0.40f, -2.5f), glm::vec3(glm::radians(-39.5f), 0.0f, 0.0f), glm::vec3(1.0f),
            glm::vec3(1.0f, 0.0f, 0.0f));
        AddMesh(*scene, "Dragon", LoadMesh("Samples://Meshes/dragon.obj"),
            glm::vec3(-3.7f, -0.6f, 0.4f), glm::vec3(0.0f, glm::radians(80.0f), 0.0f), glm::vec3(12.0f),
            glm::vec3(1.0f, 0.0f, 1.0f));

        const entt::entity cube = AddMesh(*scene, "Cube", LoadMesh("Engine://Primitives/Cube"),
            glm::vec3(0.0f, 0.5f, 0.0f), glm::vec3(0.0f), glm::vec3(1.0f), glm::vec3(0.0f, 1.0f, 0.0f));
        const entt::entity torus = AddMesh(*scene, "Torus", LoadMesh("Engine://Primitives/Torus"),
            glm::vec3(2.0f, 0.25f, 1.0f), glm::vec3(0.0f), glm::vec3(1.0f), glm::vec3(1.0f, 0.5f, 0.0f));
        const entt::entity sphere = AddMesh(*scene, "Sphere", LoadMesh("Engine://Primitives/Sphere"),
            glm::vec3(0.0f, 0.5f, -1.5f), glm::vec3(0.0f), glm::vec3(1.0f), glm::vec3(0.0f, 0.0f, 1.0f));
        scene->ParentEntity(torus, cube);
        scene->ParentEntity(cube, sphere);

        AddMesh(*scene, "Plane", LoadMesh("Engine://Primitives/Plane"),
            glm::vec3(0.0f), glm::vec3(0.0f), glm::vec3(10.0f));

        AddDirectionalLight(*scene, glm::vec3(0.0f, 8.0f, 0.0f));

        {
            const entt::entity entity = scene->CreateEntity("SpotLight");
            scene->GetRegistry().emplace<TransformComponent>(entity,
                glm::vec3(5.0f, 1.5f, 0.0f),
                glm::vec3(glm::radians(180.0f), glm::radians(-25.0f), glm::radians(180.0f)),
                glm::vec3(1.0f));

            // Spot beam follows TransformComponent::m_Rotation (local +X axis).
            auto spot = std::make_shared<Light>();
            spot->m_Type = LightType::Spot;
            spot->m_Color = glm::vec3(1.0f);
            spot->m_Intensity = 8.0f;
            spot->m_Range = 20.0f;
            spot->m_InnerCone = 15.0f;
            spot->m_OuterCone = 30.0f;
            spot->m_LightShadow = true;
            spot->m_ShadowBiasConstant = 0.2f;
            spot->m_ShadowBiasSlope = 0.4f;
            spot->m_ShadowNormalBias = -0.50f;
            scene->GetRegistry().emplace<LightComponent>(entity, spot);
        }

        return scene;
    }

    std::unique_ptr<Scene> CreateStressTestScene(int objectCount) {
        auto scene = std::make_unique<Scene>("StressTest");
        AddMainCamera(*scene, glm::vec3(45.0f, 35.0f, 45.0f));
        AddDirectionalLight(*scene, glm::vec3(0.0f, 20.0f, 0.0f));

        AddMesh(*scene, "Ground", LoadMesh("Engine://Primitives/Plane"),
            glm::vec3(0.0f), glm::vec3(0.0f), glm::vec3(100.0f, 1.0f, 100.0f), glm::vec3(0.35f, 0.37f, 0.40f));

        struct PrimitiveInfo {
            const char* m_AssetPath;
            const char* m_NamePrefix;
            float m_HalfHeight; // distance from local origin to bottom at scale 1
        };

        // Defaults match RHI_Mesh factories (cube/sphere/cyl halfExtent|radius 0.5, torus minor 0.2,
        // capsule height 1 + two hemispheres of radius 0.5 → half-height 1).
        static constexpr std::array<PrimitiveInfo, 5> kPrimitives{{
            { "Engine://Primitives/Cube",     "Cube",     0.5f },
            { "Engine://Primitives/Sphere",   "Sphere",   0.5f },
            { "Engine://Primitives/Torus",    "Torus",    0.2f },
            { "Engine://Primitives/Cylinder", "Cylinder", 0.5f },
            { "Engine://Primitives/Capsule",  "Capsule",  1.0f },
        }};

        std::array<AssetHandle<MeshAsset>, kPrimitives.size()> meshes{};
        for (size_t i = 0; i < kPrimitives.size(); ++i)
            meshes[i] = LoadMesh(kPrimitives[i].m_AssetPath);

        std::mt19937 rng(42u);
        std::uniform_int_distribution<int> typeDist(0, static_cast<int>(kPrimitives.size()) - 1);
        std::uniform_real_distribution<float> posDist(-100.0f, 100.0f);
        std::uniform_real_distribution<float> yawDist(0.0f, glm::two_pi<float>());
        std::uniform_real_distribution<float> scaleDist(0.4f, 1.8f);
        std::uniform_real_distribution<float> colorDist(0.15f, 1.0f);

        for (int i = 0; i < std::max(objectCount, 0); ++i) {
            const auto type = static_cast<size_t>(typeDist(rng));
            const PrimitiveInfo& info = kPrimitives[type];
            const float scale = scaleDist(rng);
            // Evaluation order of function arguments is unspecified: draw the random values first
            // so the scene stays deterministic across compilers.
            const float x = posDist(rng);
            const float z = posDist(rng);
            const float yaw = yawDist(rng);
            const float r = colorDist(rng);
            const float g = colorDist(rng);
            const float b = colorDist(rng);

            AddMesh(*scene, std::string(info.m_NamePrefix) + "_" + std::to_string(i), meshes[type],
                glm::vec3(x, info.m_HalfHeight * scale, z), glm::vec3(0.0f, yaw, 0.0f), glm::vec3(scale),
                glm::vec3(r, g, b));
        }

        return scene;
    }

} // namespace Nova::Editor