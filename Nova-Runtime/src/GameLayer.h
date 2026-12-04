#ifndef NOVA_RUNTIME_GAMELAYER_H
#define NOVA_RUNTIME_GAMELAYER_H

#include <memory>

#include <entt/entt.hpp>
#include <glm/glm.hpp>

#include "Core/Layer.h"
#include "Events/ApplicationEvents.h"
#include "Events/Event.h"
#include "Renderer/RHI/RHI_Renderer.h"
#include "Renderer/SceneRenderer/SceneRenderer.h"
#include "Scene/Scene.h"

namespace Nova::Runtime {

    /** Standalone game: owns the scene and renders it full-window through the scene's main camera. */
    class GameLayer final : public Core::Layer {
    public:
        GameLayer() : Layer("GameLayer") {}
        ~GameLayer() override;

        void OnAttach() override;
        void OnDetach() override;
        void OnUpdate(float dt) override;
        void OnBegin() override;
        void OnRender() override;
        void OnEnd() override;
        void OnImGuiRender() override;
        void OnEvent(Core::Events::Event& e) override;

    private:
        bool OnWindowResized(Core::Events::WindowResizeEvent& e);
        void ApplyPendingResize();
        Core::Math::Camera* GetMainCamera();

        std::unique_ptr<Core::Renderer::RHI::IRenderer> m_Renderer;
        Core::Renderer::SceneRenderer m_SceneRenderer;
        std::unique_ptr<Core::Scene::Scene> m_Scene;

        entt::entity m_Spinner{ entt::null };
        float m_ElapsedTime = 0.0f;
        float m_DeltaTime = 0.0f;

        glm::uvec2 m_Size{ 0, 0 };
        glm::uvec2 m_PendingSize{ 0, 0 };
        bool m_ResizePending = false;
    };

} // namespace Nova::Runtime

#endif // NOVA_RUNTIME_GAMELAYER_H
