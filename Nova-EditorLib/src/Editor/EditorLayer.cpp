#include "Editor/EditorLayer.h"

#include <SDL3/SDL.h>

#include "imgui.h"
#include "imgui_internal.h"

#include "Core/Application.h"
#include "Core/Log.h"
#include "Core/Window.h"
#include "Editor/EditorContext.h"
#include "Editor/EditorScenes.h"
#include "Editor/UI/Panels/AssetBrowserPanel.h"
#include "Editor/UI/Panels/HierarchyPanel.h"
#include "Editor/UI/Panels/InspectorPanel.h"
#include "Editor/UI/Panels/MainMenuBar.h"
#include "Editor/UI/Panels/ViewportPanel.h"

namespace Nova::Editor {

    using namespace Core::Events;
    using UI::Panels::AssetBrowserPanel;
    using UI::Panels::HierarchyPanel;
    using UI::Panels::InspectorPanel;
    using UI::Panels::MainMenuBar;
    using UI::Panels::ViewportPanel;

    EditorLayer::EditorLayer(EditorLayerDesc desc)
        : Layer("EditorLayer"), m_Desc(std::move(desc)) {}

    EditorLayer::~EditorLayer() = default;

    void EditorLayer::OnAttach() {
        m_Context = std::make_unique<EditorContext>();
        m_MainMenuBar = std::make_unique<MainMenuBar>();

        m_Panels.push_back(std::make_unique<ViewportPanel>());
        m_Panels.push_back(std::make_unique<HierarchyPanel>());
        m_Panels.push_back(std::make_unique<InspectorPanel>());
        m_Panels.push_back(std::make_unique<AssetBrowserPanel>());

        auto& window = Core::Application::Get().GetWindow();
        int width = 1280;
        int height = 720;
        window.GetWindowSize(width, height);
        if (width <= 0 || height <= 0) {
            width = 1280;
            height = 720;
        }

        m_RenderingReady = m_Context->InitializeRendering(
            window.GetGraphicsAPI(), window.GetSDLWindow(),
            static_cast<uint32_t>(width), static_cast<uint32_t>(height));
        if (!m_RenderingReady)
            NOVA_LOG_ERROR("[Editor] Rendering initialization failed.");

        if (m_Desc.m_ProjectFile.empty() || !m_Context->OpenProject(m_Desc.m_ProjectFile))
            m_Context->SetScene(m_Desc.m_SceneFactory ? m_Desc.m_SceneFactory() : CreateDefaultScene());
    }

    void EditorLayer::OnDetach() {
        m_Panels.clear();
        m_MainMenuBar.reset();
        if (m_Context)
            m_Context->ShutdownRendering();
        m_Context.reset();
        m_RenderingReady = false;
    }

    void EditorLayer::OnUpdate(float dt) {
        m_Context->m_DeltaTime = dt;
        m_Context->m_ElapsedTime += dt;

        m_Context->GetSelection().RemoveInvalid(m_Context->GetScene());
        if (!m_Context->IsPlaying())
            m_Context->GetCameraController().Update(dt, m_Context->GetEditorCamera());
    }

    void EditorLayer::OnBegin() {
        if (!m_RenderingReady)
            return;

        m_Context->ApplyPendingViewportResize();

        auto* renderer = m_Context->GetRenderer();
        renderer->BeginFrame();
        m_Context->GetSceneRenderer().PrepareFrame(
            m_Context->GetScene(),
            m_Context->GetActiveCamera(),
            { m_Context->GetElapsedTime(), m_Context->GetDeltaTime() });
    }

    void EditorLayer::OnRender() {
        if (m_RenderingReady)
            m_Context->GetRenderer()->RenderFrame();
    }

    void EditorLayer::OnEnd() {
        if (m_RenderingReady)
            m_Context->GetRenderer()->EndFrame();
    }

    void EditorLayer::OnImGuiRender() {
        m_MainMenuBar->OnImGuiRender(*m_Context, m_Panels);
        DrawDockSpace();
        for (const auto& panel : m_Panels)
            panel->OnImGuiRender(*m_Context);
        m_Context->GetFileDialogs().OnImGuiRender();
        UpdateWindowTitle();
    }

    void EditorLayer::UpdateWindowTitle() {
        std::string title = m_Context->GetWindowTitle();
        if (title == m_WindowTitle)
            return;
        m_WindowTitle = std::move(title);
        SDL_SetWindowTitle(Core::Application::Get().GetWindow().GetSDLWindow(), m_WindowTitle.c_str());
    }

    void EditorLayer::DrawDockSpace() {
        ImGuiViewport* viewport = ImGui::GetMainViewport();
        ImGui::SetNextWindowPos(viewport->WorkPos);
        ImGui::SetNextWindowSize(viewport->WorkSize);
        ImGui::SetNextWindowViewport(viewport->ID);

        ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));

        const ImGuiWindowFlags hostFlags =
            ImGuiWindowFlags_NoTitleBar |
            ImGuiWindowFlags_NoCollapse |
            ImGuiWindowFlags_NoResize |
            ImGuiWindowFlags_NoMove |
            ImGuiWindowFlags_NoBringToFrontOnFocus |
            ImGuiWindowFlags_NoNavFocus |
            ImGuiWindowFlags_NoDocking;

        ImGui::Begin("Nova Editor", nullptr, hostFlags);
        ImGui::PopStyleVar(3);

        const ImGuiID dockspaceId = ImGui::GetID("NovaDockspace");
        ImGui::DockSpace(dockspaceId, ImVec2(0.0f, 0.0f), ImGuiDockNodeFlags_PassthruCentralNode);

        if (!m_DockLayoutInitialized) {
            m_DockLayoutInitialized = true;

            ImGui::DockBuilderRemoveNode(dockspaceId);
            ImGui::DockBuilderAddNode(dockspaceId, ImGuiDockNodeFlags_None);
            ImGui::DockBuilderSetNodeSize(dockspaceId, viewport->Size);

            ImGuiID dockDown = 0;
            ImGuiID dockCenter = 0;
            ImGui::DockBuilderSplitNode(dockspaceId, ImGuiDir_Down, 0.19f, &dockDown, &dockCenter);

            ImGuiID dockRight = 0;
            ImGuiID dockLeft = 0;
            ImGui::DockBuilderSplitNode(dockCenter, ImGuiDir_Right, 0.27f, &dockRight, &dockLeft);

            ImGuiID dockRightTop = 0;
            ImGuiID dockRightBottom = 0;
            ImGui::DockBuilderSplitNode(dockRight, ImGuiDir_Up, 0.50f, &dockRightTop, &dockRightBottom);

            ImGui::DockBuilderDockWindow(ViewportPanel::kName, dockLeft);
            ImGui::DockBuilderDockWindow(HierarchyPanel::kName, dockRightTop);
            ImGui::DockBuilderDockWindow(InspectorPanel::kName, dockRightBottom);
            ImGui::DockBuilderDockWindow(AssetBrowserPanel::kName, dockDown);

            ImGui::DockBuilderFinish(dockspaceId);
        }

        ImGui::End();
    }

    void EditorLayer::OnEvent(Event& e) {
        EventDispatcher dispatcher(e);
        dispatcher.Dispatch<KeyPressedEvent>([this](KeyPressedEvent& ev) { return OnKeyPressed(ev); });
        dispatcher.Dispatch<MouseButtonPressedEvent>([this](MouseButtonPressedEvent& ev) { return OnMouseButtonPressed(ev); });
        dispatcher.Dispatch<MouseButtonReleasedEvent>([this](MouseButtonReleasedEvent& ev) { return OnMouseButtonReleased(ev); });
        dispatcher.Dispatch<MouseMovedEvent>([this](MouseMovedEvent& ev) { return OnMouseMoved(ev); });
        dispatcher.Dispatch<MouseScrolledEvent>([this](MouseScrolledEvent& ev) { return OnMouseScrolled(ev); });
    }

    bool EditorLayer::OnKeyPressed(KeyPressedEvent& e) {
        if (e.IsRepeat() || ImGui::GetIO().WantTextInput)
            return false;

        const SDL_Keymod mods = SDL_GetModState();
        if (mods & SDL_KMOD_CTRL) {
            const bool shift = (mods & SDL_KMOD_SHIFT) != 0;
            switch (e.GetKeyCode()) {
            case SDLK_N: shift ? m_Context->PromptNewProject() : m_Context->NewScene(); return true;
            case SDLK_O: shift ? m_Context->PromptOpenProject() : m_Context->PromptOpenScene(); return true;
            case SDLK_S: shift ? m_Context->PromptSaveSceneAs() : m_Context->SaveScene(); return true;
            case SDLK_B: m_Context->PromptBuildProject(); return true;
            default: break;
            }
        }

        if (m_Context->IsPlaying())
            return false;

        if (e.GetKeyCode() == SDLK_ESCAPE) {
            m_Context->ClearFocus();
            return true;
        }
        return false;
    }

    bool EditorLayer::OnMouseButtonPressed(MouseButtonPressedEvent& e) {
        if (m_Context->IsPlaying())
            return false;
        return m_Context->GetCameraController().OnMouseButtonPressed(e, m_Context->GetViewport().m_Hovered);
    }

    bool EditorLayer::OnMouseButtonReleased(MouseButtonReleasedEvent& e) {
        return m_Context->GetCameraController().OnMouseButtonReleased(e);
    }

    bool EditorLayer::OnMouseMoved(MouseMovedEvent& e) {
        if (m_Context->IsPlaying())
            return false;
        return m_Context->GetCameraController().OnMouseMoved(e, m_Context->GetEditorCamera());
    }

    bool EditorLayer::OnMouseScrolled(MouseScrolledEvent& e) {
        if (m_Context->IsPlaying())
            return false;
        const EditorViewportState& viewport = m_Context->GetViewport();
        return m_Context->GetCameraController().OnMouseScrolled(
            e, viewport.m_Hovered, m_Context->GetEditorCamera(), viewport.m_CursorUV.x, viewport.m_CursorUV.y);
    }

} // namespace Nova::Editor