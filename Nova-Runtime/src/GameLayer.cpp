#include "GameLayer.h"

#include <algorithm>

#include "imgui.h"

#include "Asset/AssetManager.h"
#include "Asset/Assets/MeshAsset.h"
#include "Core/Application.h"
#include "Core/Log.h"
#include "Core/Window.h"
#include "Math/Light.h"
#include "Scene/Components/CameraComponent.h"
#include "Scene/Components/LightComponent.h"
#include "Scene/Components/MeshComponent.h"
#include "Scene/Components/MeshRendererComponent.h"
#include "Scene/Components/TransformComponent.h"

namespace Nova::Runtime {

    using namespace Core::Scene::Components;
    using Core::Asset::AssetManager;
    using Core::Asset::Assets::MeshAsset;
    using Core::Asset::Assets::MeshAssetDesc;

    namespace {

        entt::entity AddPrimitive(Core::Scene::Scene& scene, const char* name, const char* uri,
                                  const glm::vec3& translation, const glm::vec3& scale, const glm::vec3& color) {
            auto mesh = AssetManager::Get().Acquire<MeshAsset>(uri, MeshAssetDesc{ .m_AABBTreeDepth = 1 });
            AssetManager::Get().Load(mesh);

            auto& registry = scene.GetRegistry();
            const entt::entity entity = scene.CreateEntity(name);
            registry.emplace<TransformComponent>(entity, translation, glm::vec3(0.0f), scale);
            Core::Renderer::RHI::MaterialGPU material{};
            material.m_BaseColor = color;
            registry.emplace<MeshRendererComponent>(entity, material);
            registry.emplace<MeshComponent>(entity, mesh);
            return entity;
        }

    } // namespace

    GameLayer::~GameLayer() = default;

    void GameLayer::OnAttach() {
        auto& window = Core::Application::Get().GetWindow();
        int width = 1280;
        int height = 720;
        window.GetWindowSize(width, height);
        m_Size = { static_cast<uint32_t>(std::max(width, 1)), static_cast<uint32_t>(std::max(height, 1)) };

        Core::Renderer::RHI::RHI_SwapchainDesc swapDesc{};
        swapDesc.m_Window = window.GetSDLWindow();
        swapDesc.m_PreferredPresentMode = Core::Renderer::RHI::RHI_PresentMode::Default;
        m_Renderer = Core::Renderer::RHI::IRenderer::Create(window.GetGraphicsAPI(), swapDesc);
        if (!m_Renderer || !m_SceneRenderer.Initialize(*m_Renderer, { .m_Width = m_Size.x, .m_Height = m_Size.y })) {
            NOVA_LOG_ERROR("[Runtime] Rendering initialization failed.");
            m_Renderer.reset();
            return;
        }

        m_Scene = std::make_unique<Core::Scene::Scene>("Game");
        auto& registry = m_Scene->GetRegistry();

        const entt::entity cameraEntity = m_Scene->CreateEntity("Camera");
        registry.emplace<CameraComponent>(cameraEntity, std::make_shared<Core::Math::Camera>(
            glm::vec3(6.0f, 4.0f, 6.0f), glm::vec3(0.0f, 0.5f, 0.0f), glm::vec3(0.0f, 1.0f, 0.0f),
            45.0f, static_cast<float>(m_Size.x) / static_cast<float>(m_Size.y), 0.1f, 1000.0f), true);
        m_Scene->SetMainCamera(cameraEntity);

        AddPrimitive(*m_Scene, "Ground", "Engine://Primitives/Plane", glm::vec3(0.0f), glm::vec3(10.0f), glm::vec3(0.8f));
        m_Spinner = AddPrimitive(*m_Scene, "Spinner", "Engine://Primitives/Torus",
            glm::vec3(0.0f, 1.0f, 0.0f), glm::vec3(1.5f), glm::vec3(1.0f, 0.5f, 0.0f));
        AddPrimitive(*m_Scene, "Cube", "Engine://Primitives/Cube",
            glm::vec3(2.0f, 0.5f, -1.0f), glm::vec3(1.0f), glm::vec3(0.2f, 0.6f, 1.0f));

        const entt::entity sun = m_Scene->CreateEntity("Sun");
        registry.emplace<TransformComponent>(sun,
            glm::vec3(0.0f, 8.0f, 0.0f), glm::vec3(0.0f, 0.0f, glm::radians(-119.0f)), glm::vec3(1.0f));
        auto light = std::make_shared<Core::Math::Light>();
        light->m_Type = Core::Math::LightType::Directional;
        light->m_Intensity = 3.0f;
        light->m_LightShadow = true;
        registry.emplace<LightComponent>(sun, light);
    }

    void GameLayer::OnDetach() {
        m_SceneRenderer.Shutdown();
        if (m_Renderer) {
            m_Renderer->Destroy();
            m_Renderer.reset();
        }
        m_Scene.reset();
    }

    void GameLayer::OnUpdate(float dt) {
        m_DeltaTime = dt;
        m_ElapsedTime += dt;

        if (m_Scene && m_Spinner != entt::null) {
            if (auto* tc = m_Scene->GetRegistry().try_get<TransformComponent>(m_Spinner))
                tc->m_Rotation = glm::vec3(glm::radians(30.0f), m_ElapsedTime, 0.0f);
        }
    }

    Core::Math::Camera* GameLayer::GetMainCamera() {
        if (!m_Scene)
            return nullptr;
        auto* cc = m_Scene->GetRegistry().try_get<CameraComponent>(m_Scene->GetMainCamera());
        return cc ? cc->m_Camera.get() : nullptr;
    }

    void GameLayer::OnBegin() {
        if (!m_Renderer)
            return;

        ApplyPendingResize();
        m_Renderer->BeginFrame();
        if (Core::Math::Camera* camera = GetMainCamera())
            m_SceneRenderer.PrepareFrame(*m_Scene, *camera, { m_ElapsedTime, m_DeltaTime });
    }

    void GameLayer::OnRender() {
        if (m_Renderer)
            m_Renderer->RenderFrame();
    }

    void GameLayer::OnEnd() {
        if (m_Renderer)
            m_Renderer->EndFrame();
    }

    void GameLayer::OnImGuiRender() {
        if (!m_Renderer)
            return;

        // The scene is rendered offscreen; ImGui presents it full-window in the swapchain pass.
        if (void* texture = m_Renderer->GetTextureImGuiID(m_SceneRenderer.GetSceneColor())) {
            const ImGuiViewport* viewport = ImGui::GetMainViewport();
            ImGui::GetBackgroundDrawList()->AddImage(
                texture, viewport->Pos, ImVec2(viewport->Pos.x + viewport->Size.x, viewport->Pos.y + viewport->Size.y));
        }
    }

    void GameLayer::OnEvent(Core::Events::Event& e) {
        Core::Events::EventDispatcher dispatcher(e);
        dispatcher.Dispatch<Core::Events::WindowResizeEvent>([this](Core::Events::WindowResizeEvent& ev) {
            return OnWindowResized(ev);
        });
    }

    bool GameLayer::OnWindowResized(Core::Events::WindowResizeEvent& e) {
        if (e.GetWidth() > 0 && e.GetHeight() > 0) {
            m_PendingSize = { static_cast<uint32_t>(e.GetWidth()), static_cast<uint32_t>(e.GetHeight()) };
            m_ResizePending = true;
        }
        return false;
    }

    void GameLayer::ApplyPendingResize() {
        if (!m_ResizePending)
            return;
        m_ResizePending = false;
        if (m_PendingSize == m_Size)
            return;

        m_Size = m_PendingSize;
        m_SceneRenderer.Resize(m_Size.x, m_Size.y);
        if (Core::Math::Camera* camera = GetMainCamera())
            camera->m_AspectRatio = static_cast<float>(m_Size.x) / static_cast<float>(m_Size.y);
    }

} // namespace Nova::Runtime