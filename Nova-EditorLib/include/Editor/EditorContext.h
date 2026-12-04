#ifndef NOVA_EDITOR_EDITORCONTEXT_H
#define NOVA_EDITOR_EDITORCONTEXT_H

#include <memory>

#include <entt/entt.hpp>
#include <glm/glm.hpp>

#include "Asset/AssetHandle.h"
#include "Asset/Assets/TextureAsset.h"
#include "Editor/EditorCameraController.h"
#include "Editor/EditorRenderExtension.h"
#include "Editor/EditorSelection.h"
#include "Math/Camera.h"
#include "Renderer/RHI/RHI_Renderer.h"
#include "Renderer/SceneRenderer/SceneRenderer.h"
#include "Scene/Scene.h"

namespace Nova::Editor {

    enum class SceneState {
        Edit = 0,
        Play
    };

    enum class GizmoOperation {
        Translate = 0,
        Rotate,
        Scale,
        Universal,
    };

    enum class GizmoSpace {
        Local = 0,
        World,
    };

    enum class EditorIcon {
        Play = 0,
        Stop,
        Count
    };

    /** Viewport state written by the viewport panel, read by input handling and rendering. */
    struct EditorViewportState {
        glm::vec2 m_Size{ 0.0f, 0.0f };
        bool m_Hovered = false;
        /** Cursor UV in [0,1], (0,0) = top-left of the rendered image. */
        glm::vec2 m_CursorUV{ 0.5f, 0.5f };
    };

    struct EditorGizmoState {
        GizmoOperation m_Operation = GizmoOperation::Translate;
        GizmoSpace m_Space = GizmoSpace::Local;
        bool m_Dragging = false;
        /** Set when a gizmo drag ends so the mouse release is not treated as a viewport pick. */
        bool m_BlockViewportPick = false;
    };

    /**
     * Everything the editor panels share: the edited scene, selection, editor camera, renderer
     * and editor actions. Owned by EditorLayer and passed by reference to every panel.
     */
    class EditorContext {
    public:
        EditorContext();
        ~EditorContext();

        EditorContext(const EditorContext&) = delete;
        EditorContext& operator=(const EditorContext&) = delete;

        // --- Scene ---------------------------------------------------------
        Core::Scene::Scene& GetScene() { return *m_Scene; }
        const Core::Scene::Scene& GetScene() const { return *m_Scene; }
        /** Replace the edited scene (clears the selection). */
        void SetScene(std::unique_ptr<Core::Scene::Scene> scene);

        SceneState GetSceneState() const { return m_SceneState; }
        bool IsPlaying() const { return m_SceneState == SceneState::Play; }
        void RequestPlay();
        void RequestStop();

        // --- Selection / focus ---------------------------------------------
        EditorSelection& GetSelection() { return m_Selection; }
        const EditorSelection& GetSelection() const { return m_Selection; }

        void PickAtViewportUV(float u, float v, bool addToSelection = false);
        void FocusAtViewportUV(float u, float v);
        /** Select + orbit the editor camera around a mesh entity. */
        void FocusEntity(entt::entity entity);
        void ClearFocus();

        // --- Cameras -------------------------------------------------------
        Core::Math::Camera& GetEditorCamera() { return m_EditorCamera; }
        EditorCameraController& GetCameraController() { return m_CameraController; }
        void SyncCameraControllerFromCamera() { m_CameraController.SyncFromCamera(m_EditorCamera); }

        /** Scene main camera while playing (when it exists), editor camera otherwise. */
        Core::Math::Camera& GetActiveCamera();

        // --- Viewport / gizmo ----------------------------------------------
        EditorViewportState& GetViewport() { return m_Viewport; }
        const EditorViewportState& GetViewport() const { return m_Viewport; }
        EditorGizmoState& GetGizmo() { return m_Gizmo; }
        const EditorGizmoState& GetGizmo() const { return m_Gizmo; }

        void SetGizmoDragging(bool dragging);

        /** Deferred to the start of the next frame (render targets cannot change mid-frame). */
        void RequestViewportResize(float width, float height);
        void ApplyPendingViewportResize();

        // --- Rendering -----------------------------------------------------
        Core::Renderer::RHI::IRenderer* GetRenderer() const { return m_Renderer.get(); }
        Core::Renderer::SceneRenderer& GetSceneRenderer() { return m_SceneRenderer; }
        const Core::Renderer::SceneRenderer& GetSceneRenderer() const { return m_SceneRenderer; }
        EditorRenderExtension& GetRenderExtension() { return m_RenderExtension; }
        const EditorRenderExtension& GetRenderExtension() const { return m_RenderExtension; }

        void* GetIconImGuiID(EditorIcon icon) const;

        // --- Frame stats ---------------------------------------------------
        float GetDeltaTime() const { return m_DeltaTime; }
        float GetElapsedTime() const { return m_ElapsedTime; }

    private:
        friend class EditorLayer;

        bool InitializeRendering(Core::GraphicsAPI api, SDL_Window* window, uint32_t width, uint32_t height);
        void ShutdownRendering();
        void LoadIcons();
        void UpdateCameraAspectRatios();

        std::unique_ptr<Core::Scene::Scene> m_Scene;
        SceneState m_SceneState = SceneState::Edit;

        EditorSelection m_Selection;
        Core::Math::Camera m_EditorCamera;
        EditorCameraController m_CameraController;

        EditorViewportState m_Viewport;
        EditorGizmoState m_Gizmo;
        glm::vec2 m_PendingViewportSize{ 0.0f, 0.0f };
        bool m_ViewportResizePending = false;

        std::unique_ptr<Core::Renderer::RHI::IRenderer> m_Renderer;
        Core::Renderer::SceneRenderer m_SceneRenderer;
        EditorRenderExtension m_RenderExtension;

        Core::Asset::AssetHandle<Core::Asset::Assets::TextureAsset> m_Icons[static_cast<size_t>(EditorIcon::Count)];

        float m_DeltaTime = 0.0f;
        float m_ElapsedTime = 0.0f;
    };

} // namespace Nova::Editor

#endif // NOVA_EDITOR_EDITORCONTEXT_H
