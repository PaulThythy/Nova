#ifndef GAMELAYER_H
#define GAMELAYER_H
#include <filesystem>
#include <memory>

#include <glm/glm.hpp>

#include "Core/Layer.h"
#include "Events/ApplicationEvents.h"
#include "Events/Event.h"
#include "Math/Camera.h"
#include "Renderer/RHI/RHI_Renderer.h"
#include "Scene/SceneRenderer/SceneRenderer.h"
#include "Scene/Scene.h"

namespace Nova::Runtime {

    /**
     * Standalone game: loads the serialized start scene (from the active asset pack in a shipped
     * game, from the project files otherwise) and renders it full-window through its main camera.
     */
    class GameLayer final : public Core::Layer {
    public:
        explicit GameLayer(std::filesystem::path startScene)
            : Layer("GameLayer"), m_StartScene(std::move(startScene)) {}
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
        void UpdateCameraAspectRatios();
        Core::Math::Camera* GetMainCamera();
        Core::Math::Camera& GetRenderCamera();

        std::filesystem::path m_StartScene;
        // Used when the scene has no main camera: the render graph expects a prepared frame every frame.
        Core::Math::Camera m_FallbackCamera;

        std::unique_ptr<Core::Renderer::RHI::IRenderer> m_Renderer;
        Core::Renderer::SceneRenderer m_SceneRenderer;
        std::unique_ptr<Core::Scene::Scene> m_Scene;

        float m_ElapsedTime = 0.0f;
        float m_DeltaTime = 0.0f;

        glm::uvec2 m_Size{ 0, 0 };
        glm::uvec2 m_PendingSize{ 0, 0 };
        bool m_ResizePending = false;
    };

} // namespace Nova::Runtime

#endif // GAMELAYER_H