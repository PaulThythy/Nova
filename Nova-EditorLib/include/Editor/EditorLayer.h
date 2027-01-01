#ifndef EDITORLAYER_H
#define EDITORLAYER_H
#include <filesystem>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "Core/Layer.h"
#include "Events/Event.h"
#include "Events/InputEvents.h"
#include "Scene/Scene.h"

namespace Nova::Editor {

    class EditorContext;

    namespace UI::Panels {
        class EditorPanel;
        class MainMenuBar;
    }

    struct EditorLayerDesc {
        /** Builds the scene opened at startup (defaults to CreateDefaultScene). Ignored with m_ProjectFile. */
        std::function<std::unique_ptr<Core::Scene::Scene>()> m_SceneFactory;
        /** `.nproj` opened at startup (its start scene is opened). */
        std::filesystem::path m_ProjectFile;
    };

    /**
     * The editor application layer: owns the EditorContext (scene, selection, editor camera,
     * renderer) and the panels, drives the frame (OnBegin / OnRender / OnEnd) and routes input.
     */
    class EditorLayer final : public Core::Layer {
    public:
        explicit EditorLayer(EditorLayerDesc desc = {});
        ~EditorLayer() override;

        void OnAttach() override;
        void OnDetach() override;
        void OnUpdate(float dt) override;
        void OnBegin() override;
        void OnRender() override;
        void OnEnd() override;
        void OnImGuiRender() override;
        void OnEvent(Core::Events::Event& e) override;

        EditorContext& GetContext() { return *m_Context; }

    private:
        bool OnKeyPressed(Core::Events::KeyPressedEvent& e);
        bool OnMouseButtonPressed(Core::Events::MouseButtonPressedEvent& e);
        bool OnMouseButtonReleased(Core::Events::MouseButtonReleasedEvent& e);
        bool OnMouseMoved(Core::Events::MouseMovedEvent& e);
        bool OnMouseScrolled(Core::Events::MouseScrolledEvent& e);

        void DrawDockSpace();
        void UpdateWindowTitle();

        EditorLayerDesc m_Desc;
        std::unique_ptr<EditorContext> m_Context;
        std::unique_ptr<UI::Panels::MainMenuBar> m_MainMenuBar;
        std::vector<std::unique_ptr<UI::Panels::EditorPanel>> m_Panels;
        std::string m_WindowTitle;
        bool m_DockLayoutInitialized = false;
        bool m_RenderingReady = false;
    };

} // namespace Nova::Editor

#endif // EDITORLAYER_H