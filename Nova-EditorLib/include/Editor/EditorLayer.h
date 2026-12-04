#ifndef NOVA_EDITOR_EDITORLAYER_H
#define NOVA_EDITOR_EDITORLAYER_H

#include <functional>
#include <memory>
#include <vector>

#include "Core/Layer.h"
#include "Events/Event.h"
#include "Events/InputEvents.h"
#include "Scene/Scene.h"

namespace Nova::Editor {

    class EditorContext;
    class EditorPanel;
    class MainMenuBar;

    struct EditorLayerDesc {
        /** Builds the scene opened at startup (defaults to CreateDefaultScene). */
        std::function<std::unique_ptr<Core::Scene::Scene>()> m_SceneFactory;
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

        EditorLayerDesc m_Desc;
        std::unique_ptr<EditorContext> m_Context;
        std::unique_ptr<MainMenuBar> m_MainMenuBar;
        std::vector<std::unique_ptr<EditorPanel>> m_Panels;
        bool m_DockLayoutInitialized = false;
        bool m_RenderingReady = false;
    };

} // namespace Nova::Editor

#endif // NOVA_EDITOR_EDITORLAYER_H
