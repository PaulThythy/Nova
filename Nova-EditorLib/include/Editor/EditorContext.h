#ifndef EDITORCONTEXT_H
#define EDITORCONTEXT_H
#include <filesystem>
#include <memory>
#include <span>
#include <string>

#include <entt/entt.hpp>
#include <glm/glm.hpp>

#include "Asset/AssetHandle.h"
#include "Asset/Assets/MeshAsset.h"
#include "Asset/Assets/TextureAsset.h"
#include "Editor/EditorCameraController.h"
#include "Editor/EditorRenderExtension.h"
#include "Editor/EditorSelection.h"
#include "Editor/FileDialogs.h"
#include "Editor/GameBuildSettings.h"
#include "Math/Camera.h"
#include "Math/Light.h"
#include "Renderer/RHI/RHI_Renderer.h"
#include "Scene/SceneRenderer/SceneRenderer.h"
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
        /** Replace the edited scene (clears the selection). `path` is where it is saved (may be empty). */
        void SetScene(std::unique_ptr<Core::Scene::Scene> scene, std::filesystem::path path = {});
        /** File of the edited scene: `Project://...` inside the project, empty when never saved. */
        const std::filesystem::path& GetScenePath() const { return m_ScenePath; }

        void NewScene();
        bool OpenScene(const std::filesystem::path& path);
        /** Saves to GetScenePath(), or asks for a file when the scene was never saved. */
        void SaveScene();
        bool SaveSceneAs(const std::filesystem::path& path);
        /** Adds an entity rendering the mesh at `path` (virtual path or file). */
        entt::entity AddMeshEntity(const std::filesystem::path& path);
        /**
         * Adds an engine primitive under `parent` (root when null / invalid).
         * No-op while playing.
         */
        entt::entity CreatePrimitiveEntity(Core::Asset::Assets::MeshPrimitive primitive,
            entt::entity parent = entt::null);
        /** Adds a light under `parent` (root when null / invalid). No-op while playing. */
        entt::entity CreateLightEntity(Core::Math::LightType type, entt::entity parent = entt::null);
        /**
         * Destroys the given entities (and their children). Skips the root and main camera.
         * When both a parent and a child are listed, only the parent is destroyed. No-op while playing.
         */
        void DeleteEntities(std::span<const entt::entity> entities);

        /** Play snapshots the scene; Stop restores it, so play-mode changes never leak into the saved scene. */
        SceneState GetSceneState() const { return m_SceneState; }
        bool IsPlaying() const { return m_SceneState == SceneState::Play; }
        void RequestPlay();
        void RequestStop();

        // --- Project -------------------------------------------------------
        bool HasProject() const;
        /** Creates a project named after `directory` in it, with a starter scene as start scene. */
        bool NewProject(const std::filesystem::path& directory);
        bool OpenProject(const std::filesystem::path& projectFile);
        /** Copies a file into `directory` (inside the project assets); returns its virtual path. */
        std::filesystem::path ImportAsset(const std::filesystem::path& source, const std::filesystem::path& directory);

        /** Opens the Build dialog (platform, architecture, configuration). */
        void PromptBuildProject();
        bool ConsumeBuildDialogRequest();
        GameBuildSettings& GetBuildSettings() { return m_BuildSettings; }
        const GameBuildSettings& GetBuildSettings() const { return m_BuildSettings; }
        /** Ships the active project with the current Build settings; optionally runs it. */
        void BuildProject(bool run);

        // --- Dialogs (asynchronous: act once the user picked a path) --------
        FileDialogs& GetFileDialogs() { return m_FileDialogs; }
        void PromptNewProject();
        void PromptOpenProject();
        void PromptOpenScene();
        void PromptSaveSceneAs();
        void PromptImportAsset(const std::filesystem::path& directory);

        /** Modal message shown by the main menu bar (errors, build reports). */
        void ShowMessage(std::string title, std::string text);
        bool ConsumeMessage(std::string& outTitle, std::string& outText);

        /** Window title reflecting the project and scene. */
        std::string GetWindowTitle() const;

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

        std::filesystem::path DefaultDialogLocation(const char* assetSubdirectory = nullptr) const;

        std::unique_ptr<Core::Scene::Scene> m_Scene;
        std::filesystem::path m_ScenePath;
        SceneState m_SceneState = SceneState::Edit;
        std::string m_PlaySnapshot;

        SDL_Window* m_Window = nullptr;
        FileDialogs m_FileDialogs;
        bool m_HasMessage = false;
        std::string m_MessageTitle;
        std::string m_MessageText;
        bool m_BuildDialogRequested = false;
        GameBuildSettings m_BuildSettings = GameBuildSettings::HostDefaults();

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

#endif // EDITORCONTEXT_H