#include "Editor/EditorContext.h"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

#include <glm/gtc/constants.hpp>

#include "Asset/AssetManager.h"
#include "Asset/Assets/MeshAsset.h"
#include "Core/FileSystem.h"
#include "Core/Log.h"
#include "Editor/EditorScenes.h"
#include "Editor/GameExporter.h"
#include "Math/Light.h"
#include "Project/Project.h"
#include "Scene/Components/CameraComponent.h"
#include "Scene/Components/IDComponent.h"
#include "Scene/Components/LightComponent.h"
#include "Scene/Components/MeshComponent.h"
#include "Scene/Components/MeshRendererComponent.h"
#include "Scene/Components/NameComponent.h"
#include "Scene/Components/TransformComponent.h"
#include "Scene/SceneQueries.h"
#include "Scene/SceneSerializer.h"

namespace Nova::Editor {

    using Core::Asset::AssetHandle;
    using Core::Asset::AssetManager;
    using Core::Asset::Assets::MeshAsset;
    using Core::Asset::Assets::MeshPrimitive;
    using Core::Asset::Assets::TextureAsset;
    using Core::Math::Light;
    using Core::Math::LightType;
    using Core::Project::Project;
    using Core::Scene::SceneSerializer;
    namespace Components = Core::Scene::Components;

    namespace {

        const char* PrimitiveName(MeshPrimitive primitive) {
            switch (primitive) {
            case MeshPrimitive::Plane:    return "Plane";
            case MeshPrimitive::Cube:     return "Cube";
            case MeshPrimitive::Sphere:   return "Sphere";
            case MeshPrimitive::Cylinder: return "Cylinder";
            case MeshPrimitive::Capsule:  return "Capsule";
            case MeshPrimitive::Torus:    return "Torus";
            case MeshPrimitive::Unknown:  break;
            }
            return "Primitive";
        }

        const char* LightName(LightType type) {
            switch (type) {
            case LightType::Directional: return "DirectionalLight";
            case LightType::Point:       return "PointLight";
            case LightType::Spot:        return "SpotLight";
            }
            return "Light";
        }

        void ParentIfNeeded(Core::Scene::Scene& scene, entt::entity entity, entt::entity parent) {
            if (parent == entt::null || parent == scene.GetRootEntity() || parent == scene.GetMainCamera())
                return;
            if (!scene.GetRegistry().valid(parent))
                return;
            scene.ParentEntity(entity, parent);
        }

        bool EntityNameTaken(const Core::Scene::Scene& scene, std::string_view name) {
            for (auto [entity, nc] : scene.GetRegistry().view<const Components::NameComponent>().each()) {
                (void)entity;
                if (nc.m_Name == name)
                    return true;
            }
            return false;
        }

        /** `Sphere`, then `Sphere1`, `Sphere2`, … when the base name is already used. */
        std::string MakeUniqueEntityName(const Core::Scene::Scene& scene, std::string_view baseName) {
            std::string candidate(baseName);
            if (!EntityNameTaken(scene, candidate))
                return candidate;
            for (int i = 1; ; ++i) {
                candidate = std::string(baseName) + std::to_string(i);
                if (!EntityNameTaken(scene, candidate))
                    return candidate;
            }
        }

    } // namespace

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

    void EditorContext::SetScene(std::unique_ptr<Core::Scene::Scene> scene, std::filesystem::path path) {
        if (!scene)
            return;
        ClearFocus();
        m_Scene = std::move(scene);
        m_ScenePath = std::move(path);
        UpdateCameraAspectRatios();
    }

    void EditorContext::NewScene() {
        RequestStop();
        SetScene(CreateStarterScene("Untitled"));
    }

    bool EditorContext::OpenScene(const std::filesystem::path& path) {
        RequestStop();

        auto project = Project::GetActive();
        const std::filesystem::path scenePath = project ? project->ToVirtualPath(path) : path;

        auto scene = std::make_unique<Core::Scene::Scene>(path.stem().string());
        if (!SceneSerializer(*scene).Deserialize(scenePath)) {
            ShowMessage("Open Scene", "Failed to open the scene " + path.string() + " (see the log for details).");
            return false;
        }

        SetScene(std::move(scene), scenePath);
        NOVA_LOG_INFO(("[Editor] Opened scene " + scenePath.string()).c_str());
        return true;
    }

    void EditorContext::SaveScene() {
        if (IsPlaying()) {
            ShowMessage("Save Scene", "Stop play mode before saving the scene.");
            return;
        }
        if (m_ScenePath.empty()) {
            PromptSaveSceneAs();
            return;
        }
        if (!SceneSerializer(*m_Scene).Serialize(m_ScenePath)) {
            ShowMessage("Save Scene", "Failed to save the scene to " + m_ScenePath.string() + ".");
            return;
        }
        NOVA_LOG_INFO(("[Editor] Saved scene " + m_ScenePath.string()).c_str());
    }

    bool EditorContext::SaveSceneAs(const std::filesystem::path& path) {
        if (IsPlaying()) {
            ShowMessage("Save Scene", "Stop play mode before saving the scene.");
            return false;
        }

        std::filesystem::path file = path;
        if (file.extension() != SceneSerializer::kFileExtension)
            file += SceneSerializer::kFileExtension;

        auto project = Project::GetActive();
        const std::filesystem::path scenePath = project ? project->ToVirtualPath(file) : file;

        m_Scene->SetName(file.stem().string());
        if (!SceneSerializer(*m_Scene).Serialize(scenePath)) {
            ShowMessage("Save Scene", "Failed to save the scene to " + file.string() + ".");
            return false;
        }
        m_ScenePath = scenePath;
        NOVA_LOG_INFO(("[Editor] Saved scene " + scenePath.string()).c_str());

        // The first scene saved in a project becomes the scene the game starts with.
        if (project && project->GetConfig().m_StartScene.empty() && Core::FileSystem::IsVirtualPath(scenePath)) {
            project->GetConfig().m_StartScene = scenePath;
            Project::SaveActive();
        }
        return true;
    }

    entt::entity EditorContext::AddMeshEntity(const std::filesystem::path& path) {
        auto project = Project::GetActive();
        const std::filesystem::path meshPath = project ? project->ToVirtualPath(path) : path;

        auto handle = AssetManager::Get().Acquire<MeshAsset>(meshPath);
        if (!AssetManager::Get().Load(handle)) {
            ShowMessage("Add Mesh", "Failed to load the mesh " + meshPath.string() + ".");
            return entt::null;
        }

        auto& registry = m_Scene->GetRegistry();
        const entt::entity entity = m_Scene->CreateEntity(MakeUniqueEntityName(*m_Scene, path.stem().string()));
        registry.emplace<Components::TransformComponent>(entity);
        registry.emplace<Components::MeshRendererComponent>(entity);
        registry.emplace<Components::MeshComponent>(entity, handle);
        m_Selection.SetSelected(entity);
        return entity;
    }

    entt::entity EditorContext::CreatePrimitiveEntity(MeshPrimitive primitive, entt::entity parent) {
        if (IsPlaying() || !m_Scene || primitive == MeshPrimitive::Unknown)
            return entt::null;

        const char* baseName = PrimitiveName(primitive);
        const std::filesystem::path path = std::string("Engine://Primitives/") + baseName;
        auto handle = AssetManager::Get().Acquire<MeshAsset>(path);
        if (!AssetManager::Get().Load(handle)) {
            ShowMessage("Create Object", std::string("Failed to load primitive ") + baseName + ".");
            return entt::null;
        }

        auto& registry = m_Scene->GetRegistry();
        const entt::entity entity = m_Scene->CreateEntity(MakeUniqueEntityName(*m_Scene, baseName));
        registry.emplace<Components::TransformComponent>(entity);
        registry.emplace<Components::MeshRendererComponent>(entity);
        registry.emplace<Components::MeshComponent>(entity, handle);
        ParentIfNeeded(*m_Scene, entity, parent);
        m_Selection.SetSelected(entity);
        return entity;
    }

    entt::entity EditorContext::CreateLightEntity(LightType type, entt::entity parent) {
        if (IsPlaying() || !m_Scene)
            return entt::null;

        auto light = std::make_shared<Light>();
        light->m_Type = type;
        light->m_Color = glm::vec3(1.0f);

        glm::vec3 translation{ 0.0f, 3.0f, 0.0f };
        glm::vec3 rotation{ 0.0f };
        switch (type) {
        case LightType::Directional:
            translation = { 0.0f, 8.0f, 0.0f };
            rotation = { 0.0f, 0.0f, glm::radians(-119.0f) };
            light->m_Intensity = 3.0f;
            light->m_LightShadow = true;
            light->m_ShadowBiasConstant = 0.5f;
            light->m_ShadowBiasSlope = 1.0f;
            light->m_ShadowNormalBias = -0.05f;
            break;
        case LightType::Point:
            light->m_Intensity = 5.0f;
            light->m_Range = 15.0f;
            light->m_LightShadow = false;
            break;
        case LightType::Spot:
            rotation = { glm::radians(180.0f), glm::radians(-25.0f), glm::radians(180.0f) };
            light->m_Intensity = 8.0f;
            light->m_Range = 20.0f;
            light->m_InnerCone = 15.0f;
            light->m_OuterCone = 30.0f;
            light->m_LightShadow = true;
            light->m_ShadowBiasConstant = 0.2f;
            light->m_ShadowBiasSlope = 0.4f;
            light->m_ShadowNormalBias = -0.50f;
            break;
        }

        auto& registry = m_Scene->GetRegistry();
        const entt::entity entity = m_Scene->CreateEntity(MakeUniqueEntityName(*m_Scene, LightName(type)));
        registry.emplace<Components::TransformComponent>(entity, translation, rotation, glm::vec3(1.0f));
        registry.emplace<Components::LightComponent>(entity, light);
        ParentIfNeeded(*m_Scene, entity, parent);
        m_Selection.SetSelected(entity);
        return entity;
    }

    void EditorContext::DeleteEntities(std::span<const entt::entity> entities) {
        if (IsPlaying() || !m_Scene || entities.empty())
            return;

        auto& registry = m_Scene->GetRegistry();
        const entt::entity root = m_Scene->GetRootEntity();
        const entt::entity mainCamera = m_Scene->GetMainCamera();

        std::vector<entt::entity> targets;
        targets.reserve(entities.size());
        for (entt::entity entity : entities) {
            if (entity == entt::null || entity == root || entity == mainCamera)
                continue;
            if (!registry.valid(entity))
                continue;
            if (std::find(targets.begin(), targets.end(), entity) != targets.end())
                continue;
            targets.push_back(entity);
        }

        // Destroying a parent already destroys its children: skip nested selection.
        targets.erase(std::remove_if(targets.begin(), targets.end(), [&](entt::entity entity) {
            for (entt::entity ancestor = m_Scene->GetParent(entity);
                 ancestor != entt::null && ancestor != root;
                 ancestor = m_Scene->GetParent(ancestor)) {
                if (std::find(targets.begin(), targets.end(), ancestor) != targets.end())
                    return true;
            }
            return false;
        }), targets.end());

        if (targets.empty())
            return;

        ClearFocus();
        for (entt::entity entity : targets)
            m_Scene->DestroyEntity(entity);
    }

    void EditorContext::RequestPlay() {
        if (m_SceneState == SceneState::Play)
            return;
        m_PlaySnapshot = SceneSerializer(*m_Scene).SerializeToString();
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

        if (!m_PlaySnapshot.empty()) {
            Core::UUID selected = Core::kInvalidUUID;
            if (const auto* id = m_Scene->GetRegistry().try_get<Components::IDComponent>(m_Selection.GetSelected()))
                selected = id->m_ID;

            auto restored = std::make_unique<Core::Scene::Scene>(m_Scene->GetName());
            if (SceneSerializer(*restored).DeserializeFromString(m_PlaySnapshot)) {
                SetScene(std::move(restored), m_ScenePath);
                if (const entt::entity entity = m_Scene->GetEntityByUUID(selected); entity != entt::null)
                    m_Selection.SetSelected(entity);
            }
            m_PlaySnapshot.clear();
        }
        NOVA_LOG_DEBUG("[Editor] Stop");
    }

    // -------------------------------------------------------------------------
    // Project
    // -------------------------------------------------------------------------

    bool EditorContext::HasProject() const {
        return Project::GetActive() != nullptr;
    }

    bool EditorContext::NewProject(const std::filesystem::path& directory) {
        RequestStop();

        const std::filesystem::path dir = directory.lexically_normal();
        const std::string name = (dir.has_filename() ? dir.filename() : dir.parent_path().filename()).string();
        if (!Project::New(dir, name)) {
            ShowMessage("New Project", "Failed to create a project in " + dir.string() + " (see the log for details).");
            return false;
        }

        SetScene(CreateStarterScene("Main"));
        return SaveSceneAs("Project://Scenes/Main.nscene");
    }

    bool EditorContext::OpenProject(const std::filesystem::path& projectFile) {
        RequestStop();

        auto project = Project::Load(projectFile);
        if (!project) {
            ShowMessage("Open Project", "Failed to open the project " + projectFile.string() + " (see the log for details).");
            return false;
        }

        const std::filesystem::path& startScene = project->GetConfig().m_StartScene;
        if (startScene.empty() || !OpenScene(startScene))
            NewScene();
        return true;
    }

    std::filesystem::path EditorContext::ImportAsset(const std::filesystem::path& source, const std::filesystem::path& directory) {
        auto project = Project::GetActive();
        if (!project)
            return {};

        const std::filesystem::path destination = directory / source.filename();
        std::error_code ec;
        if (!std::filesystem::equivalent(source, destination, ec))
            std::filesystem::copy_file(source, destination, std::filesystem::copy_options::overwrite_existing, ec);
        if (ec) {
            ShowMessage("Import Asset", "Failed to copy " + source.string() + ": " + ec.message());
            return {};
        }

        const std::filesystem::path virtualPath = project->ToVirtualPath(destination);
        NOVA_LOG_INFO(("[Editor] Imported " + virtualPath.string()).c_str());
        return virtualPath;
    }

    void EditorContext::PromptBuildProject() {
        if (!HasProject()) {
            ShowMessage("Build", "Create or open a project first (File > New Project / Open Project).");
            return;
        }
        m_BuildDialogRequested = true;
    }

    bool EditorContext::ConsumeBuildDialogRequest() {
        const bool requested = m_BuildDialogRequested;
        m_BuildDialogRequested = false;
        return requested;
    }

    void EditorContext::BuildProject(bool run) {
        auto project = Project::GetActive();
        if (!project) {
            ShowMessage("Build", "Create or open a project first (File > New Project / Open Project).");
            return;
        }

        if (run && !m_BuildSettings.CanRunOnHost()) {
            ShowMessage("Build", "Build and Run is only available when the target platform and architecture match this machine.");
            return;
        }

        RequestStop();
        // The game is built from the files on disk: include the edits of the open scene.
        if (!m_ScenePath.empty())
            SaveScene();

        const GameExportResult result = ExportGame(*project, m_BuildSettings);
        if (!result.m_Success) {
            ShowMessage("Build Failed", result.m_Message);
            return;
        }

        if (!run) {
            ShowMessage("Build Succeeded", result.m_Message);
            return;
        }

        std::string error;
        if (!LaunchGame(result.m_Executable, error))
            ShowMessage("Run Failed", error);
    }

    // -------------------------------------------------------------------------
    // Dialogs / messages
    // -------------------------------------------------------------------------

    std::filesystem::path EditorContext::DefaultDialogLocation(const char* assetSubdirectory) const {
        auto project = Project::GetActive();
        if (!project || project->IsPacked())
            return Core::FileSystem::CurrentPath();

        std::filesystem::path location = project->GetAssetDirectory();
        if (assetSubdirectory && Core::FileSystem::Exists(location / assetSubdirectory))
            location /= assetSubdirectory;
        return location;
    }

    void EditorContext::PromptNewProject() {
        m_FileDialogs.OpenFolder("New Project: choose an empty folder, named after the project",
            Core::FileSystem::CurrentPath(), [this](const std::filesystem::path& dir) { NewProject(dir); });
    }

    void EditorContext::PromptOpenProject() {
        m_FileDialogs.OpenFile("Open Project", { { "Nova project", "nproj" } }, DefaultDialogLocation(),
            [this](const std::filesystem::path& file) { OpenProject(file); });
    }

    void EditorContext::PromptOpenScene() {
        m_FileDialogs.OpenFile("Open Scene", { { "Nova scene", "nscene" } }, DefaultDialogLocation("Scenes"),
            [this](const std::filesystem::path& file) { OpenScene(file); });
    }

    void EditorContext::PromptSaveSceneAs() {
        m_FileDialogs.SaveFile("Save Scene As", { { "Nova scene", "nscene" } },
            DefaultDialogLocation("Scenes") / (m_Scene->GetName() + SceneSerializer::kFileExtension),
            [this](const std::filesystem::path& file) { SaveSceneAs(file); });
    }

    void EditorContext::PromptImportAsset(const std::filesystem::path& directory) {
        m_FileDialogs.OpenFile("Import Asset",
            {
                { "Meshes", "obj;fbx;gltf;glb;dae;3ds;blend;ply;stl" },
                { "Textures", "png;jpg;jpeg;tga;bmp;hdr" },
                { "All files", "*" },
            },
            Core::FileSystem::CurrentPath(),
            [this, directory](const std::filesystem::path& file) { ImportAsset(file, directory); });
    }

    void EditorContext::ShowMessage(std::string title, std::string text) {
        m_MessageTitle = std::move(title);
        m_MessageText = std::move(text);
        m_HasMessage = true;
    }

    bool EditorContext::ConsumeMessage(std::string& outTitle, std::string& outText) {
        if (!m_HasMessage)
            return false;
        m_HasMessage = false;
        outTitle = std::move(m_MessageTitle);
        outText = std::move(m_MessageText);
        return true;
    }

    std::string EditorContext::GetWindowTitle() const {
        std::string title = "Nova Editor";
        if (auto project = Project::GetActive())
            title += " - " + project->GetConfig().m_Name;
        title += " - " + (m_ScenePath.empty() ? m_Scene->GetName() + " (unsaved)" : m_ScenePath.filename().string());
        if (IsPlaying())
            title += " [Playing]";
        return title;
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
        m_Window = window;
        m_FileDialogs.SetWindow(window);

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