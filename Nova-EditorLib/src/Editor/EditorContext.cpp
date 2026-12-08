#include "Editor/EditorContext.h"

#include <cmath>
#include <filesystem>
#include <string>

#include "Asset/AssetManager.h"
#include "Asset/Assets/MeshAsset.h"
#include "Core/Log.h"
#include "Scene/Components/CameraComponent.h"
#include "Scene/Components/MeshComponent.h"
#include "Scene/Components/NameComponent.h"
#include "Scene/SceneQueries.h"

namespace Nova::Editor {

    using Core::Asset::AssetHandle;
    using Core::Asset::AssetManager;
    using Core::Asset::Assets::TextureAsset;
    namespace Components = Core::Scene::Components;

    EditorContext::EditorContext()
        : m_Scene(std::make_unique<Core::Scene::Scene>("Untitled")) {
        m_EditorCamera.m_LookFrom = { 5.0f, 5.0f, 5.0f };
        m_EditorCamera.m_LookAt = { 0.0f, 0.0f, 0.0f };
        m_EditorCamera.m_FarPlane = 10000.0f;
        m_CameraController.SetNavigationFromCamera(m_EditorCamera);
        m_RenderExtension.SetSelection(&m_Selection);
    }

    EditorContext::~EditorContext() {
        ShutdownRendering();
    }

    // -------------------------------------------------------------------------
    // Scene
    // -------------------------------------------------------------------------

    void EditorContext::SetScene(std::unique_ptr<Core::Scene::Scene> scene) {
        if (!scene)
            return;
        ClearFocus();
        m_Scene = std::move(scene);
        UpdateCameraAspectRatios();
    }

    void EditorContext::RequestPlay() {
        if (m_SceneState == SceneState::Play)
            return;
        m_SceneState = SceneState::Play;
        m_CameraController.CancelInput();
        m_RenderExtension.SetEnabled(false);
        NOVA_LOG_DEBUG("[Editor] Play");
    }

    void EditorContext::RequestStop() {
        if (m_SceneState == SceneState::Edit)
            return;
        m_SceneState = SceneState::Edit;
        m_RenderExtension.SetEnabled(true);
        NOVA_LOG_DEBUG("[Editor] Stop");
    }

    // -------------------------------------------------------------------------
    // Selection / focus
    // -------------------------------------------------------------------------

    void EditorContext::PickAtViewportUV(float u, float v, bool addToSelection) {
        m_Selection.PickAtViewportUV(*m_Scene, m_EditorCamera, u, v, addToSelection);
    }

    void EditorContext::FocusAtViewportUV(float u, float v) {
        const entt::entity entity = Core::Scene::PickEntity(*m_Scene, m_EditorCamera, u, v);
        if (entity != entt::null)
            FocusEntity(entity);
    }

    void EditorContext::FocusEntity(entt::entity entity) {
        if (entity == entt::null)
            return;

        auto& registry = m_Scene->GetRegistry();

        // TODO: support focusing lights (and other non-mesh entities).
        const auto* mc = registry.try_get<Components::MeshComponent>(entity);
        if (!mc)
            return;

        Core::Math::AABB worldAabb{};
        if (!Core::Scene::ComputeEntityWorldAABB(*m_Scene, entity, worldAabb))
            return;

        FocusInfo info;
        info.m_Entity = entity;
        info.m_Name = "unnamed";
        if (const auto* nc = registry.try_get<Components::NameComponent>(entity))
            info.m_Name = nc->m_Name;

        if (auto meshAsset = AssetManager::Get().GetAsset(mc->m_Mesh); meshAsset && meshAsset->IsLoaded()) {
            if (auto cpuMesh = meshAsset->GetCPUMesh())
                info.m_TriangleCount = cpuMesh->GetIndexCount() / 3;
        }

        info.m_AabbCenter = worldAabb.GetCenter();
        info.m_AabbExtents = worldAabb.GetExtents();

        m_Selection.SetFocused(info);
        m_CameraController.BeginOrbitFocus(info.m_AabbCenter, info.m_AabbExtents, m_EditorCamera);
    }

    void EditorContext::ClearFocus() {
        m_Selection.Clear();
        m_CameraController.ExitOrbitMode(m_EditorCamera);
    }

    // -------------------------------------------------------------------------
    // Cameras / viewport
    // -------------------------------------------------------------------------

    Core::Math::Camera& EditorContext::GetActiveCamera() {
        if (m_SceneState == SceneState::Play) {
            const entt::entity mainCamera = m_Scene->GetMainCamera();
            auto& registry = m_Scene->GetRegistry();
            if (registry.valid(mainCamera)) {
                if (auto* cc = registry.try_get<Components::CameraComponent>(mainCamera); cc && cc->m_Camera)
                    return *cc->m_Camera;
            }
        }
        return m_EditorCamera;
    }

    void EditorContext::SetGizmoDragging(bool dragging) {
        if (m_Gizmo.m_Dragging && !dragging)
            m_Gizmo.m_BlockViewportPick = true;
        m_Gizmo.m_Dragging = dragging;
    }

    void EditorContext::RequestViewportResize(float width, float height) {
        const long newW = std::lround(width);
        const long newH = std::lround(height);
        if (newW <= 0 || newH <= 0)
            return;

        const glm::vec2 size{ static_cast<float>(newW), static_cast<float>(newH) };
        if (m_ViewportResizePending ? size == m_PendingViewportSize : size == m_Viewport.m_Size)
            return;

        m_PendingViewportSize = size;
        m_ViewportResizePending = true;
    }

    void EditorContext::ApplyPendingViewportResize() {
        if (!m_ViewportResizePending)
            return;
        m_ViewportResizePending = false;

        if (m_PendingViewportSize == m_Viewport.m_Size)
            return;

        m_Viewport.m_Size = m_PendingViewportSize;
        if (m_SceneRenderer.IsInitialized()) {
            m_SceneRenderer.Resize(
                static_cast<uint32_t>(m_Viewport.m_Size.x),
                static_cast<uint32_t>(m_Viewport.m_Size.y));
        }
        UpdateCameraAspectRatios();
    }

    void EditorContext::UpdateCameraAspectRatios() {
        if (m_Viewport.m_Size.x <= 0.0f || m_Viewport.m_Size.y <= 0.0f)
            return;

        const float aspect = m_Viewport.m_Size.x / m_Viewport.m_Size.y;
        m_EditorCamera.m_AspectRatio = aspect;

        auto& registry = m_Scene->GetRegistry();
        for (auto [entity, cc] : registry.view<Components::CameraComponent>().each()) {
            if (cc.m_Camera)
                cc.m_Camera->m_AspectRatio = aspect;
        }
    }

    // -------------------------------------------------------------------------
    // Rendering
    // -------------------------------------------------------------------------

    bool EditorContext::InitializeRendering(Core::GraphicsAPI api, SDL_Window* window, uint32_t width, uint32_t height) {
        Core::Renderer::RHI::RHI_SwapchainDesc swapDesc{};
        swapDesc.m_Window = window;
        swapDesc.m_FramesInFlight = 3;
        swapDesc.m_CreateSurface = true;
        swapDesc.m_EnableSwapchain = true;
        swapDesc.m_PreferredPresentMode = Core::Renderer::RHI::RHI_PresentMode::Default;
        m_Renderer = Core::Renderer::RHI::IRenderer::Create(api, swapDesc);
        if (!m_Renderer) {
            NOVA_LOG_ERROR("[Editor] Failed to create the renderer.");
            return false;
        }

        m_Viewport.m_Size = { static_cast<float>(width), static_cast<float>(height) };
        UpdateCameraAspectRatios();

        Core::Renderer::SceneRendererDesc desc;
        desc.m_Width = width;
        desc.m_Height = height;
        desc.m_Extensions = { &m_RenderExtension };
        if (!m_SceneRenderer.Initialize(*m_Renderer, desc))
            return false;

        LoadIcons();
        return true;
    }

    void EditorContext::ShutdownRendering() {
        for (auto& icon : m_Icons)
            icon = {};
        m_SceneRenderer.Shutdown();
        if (m_Renderer) {
            m_Renderer->Destroy();
            m_Renderer.reset();
        }
    }

    void EditorContext::LoadIcons() {
        auto load = [this](const std::filesystem::path& uri) -> AssetHandle<TextureAsset> {
            auto handle = AssetManager::Get().Acquire<TextureAsset>(uri);
            auto asset = AssetManager::Get().Load(handle) ? AssetManager::Get().GetAsset(handle) : nullptr;
            if (!asset || !m_Renderer->GetOrUploadTexture(asset->GetCPUTexture())) {
                NOVA_LOG_WARN(("Failed to load editor icon: " + uri.generic_string()).c_str());
                return {};
            }
            return handle;
        };

        m_Icons[static_cast<size_t>(EditorIcon::Play)] = load("Editor://Icons/play-6-48.png");
        m_Icons[static_cast<size_t>(EditorIcon::Stop)] = load("Editor://Icons/pause-48.png");
    }

    void* EditorContext::GetIconImGuiID(EditorIcon icon) const {
        if (!m_Renderer || icon >= EditorIcon::Count)
            return nullptr;
        auto asset = AssetManager::Get().GetAsset(m_Icons[static_cast<size_t>(icon)]);
        return asset ? m_Renderer->GetTextureImGuiID(asset->GetCPUTexture()) : nullptr;
    }

} // namespace Nova::Editor