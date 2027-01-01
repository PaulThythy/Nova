#include "GameLayer.h"

#include <algorithm>

#include "imgui.h"

#include "Core/Application.h"
#include "Core/Log.h"
#include "Core/Window.h"
#include "Scene/Components/CameraComponent.h"
#include "Scene/SceneSerializer.h"

namespace Nova::Runtime {

    using namespace Core::Scene::Components;

    GameLayer::~GameLayer() = default;

    void GameLayer::OnAttach() {
        // The game has no ImGui windows to remember: do not drop an imgui.ini next to the player's game.
        ImGui::GetIO().IniFilename = nullptr;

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
        if (m_StartScene.empty())
            NOVA_LOG_ERROR("[Runtime] The project has no start scene.");
        else if (!Core::Scene::SceneSerializer(*m_Scene).Deserialize(m_StartScene))
            NOVA_LOG_ERROR(("[Runtime] Failed to load the start scene " + m_StartScene.string()).c_str());

        if (!GetMainCamera())
            NOVA_LOG_WARN("[Runtime] The start scene has no main camera: rendering from a default camera.");
        UpdateCameraAspectRatios();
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
    }

    Core::Math::Camera* GameLayer::GetMainCamera() {
        if (!m_Scene)
            return nullptr;
        auto* cc = m_Scene->GetRegistry().try_get<CameraComponent>(m_Scene->GetMainCamera());
        return cc ? cc->m_Camera.get() : nullptr;
    }

    Core::Math::Camera& GameLayer::GetRenderCamera() {
        Core::Math::Camera* camera = GetMainCamera();
        return camera ? *camera : m_FallbackCamera;
    }

    void GameLayer::OnBegin() {
        if (!m_Renderer)
            return;

        ApplyPendingResize();
        m_Renderer->BeginFrame();
        m_SceneRenderer.PrepareFrame(*m_Scene, GetRenderCamera(), { m_ElapsedTime, m_DeltaTime });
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
        UpdateCameraAspectRatios();
    }

    void GameLayer::UpdateCameraAspectRatios() {
        if (!m_Scene || m_Size.y == 0)
            return;
        const float aspect = static_cast<float>(m_Size.x) / static_cast<float>(m_Size.y);
        m_FallbackCamera.m_AspectRatio = aspect;
        for (auto [entity, cc] : m_Scene->GetRegistry().view<CameraComponent>().each()) {
            if (cc.m_Camera)
                cc.m_Camera->m_AspectRatio = aspect;
        }
    }

} // namespace Nova::Runtime