#include "AssimpLayer.h"

#include <array>
#include <filesystem>
#include <span>
#include <string>

#include "imgui.h"

#include "Asset/AssetManager.h"
#include "Asset/Assets/ShaderAsset.h"
#include "Core/Application.h"
#include "Core/Window.h"
#include "Core/GraphicsAPI.h"
#include "Core/Log.h"
#include "Scene/Components/MeshComponent.h"
#include "Scene/Components/MeshRendererComponent.h"
#include "Scene/Components/TransformComponent.h"
#include "Events/ApplicationEvents.h"
#include "Renderer/RHI/RHI_RenderGraphBuilder.h"
#include "Renderer/RHI/RHI_ShaderUniforms.h"
#include "Renderer/RHI/RHI_Shaders.h"

constexpr const char* kSuzannePath =
    "Samples://Meshes/suzanne.obj";
constexpr const char* kDragonPath =
    "Samples://Meshes/dragon.obj";
constexpr const char* kSimpleLitVertPath =
    "Sample://Shaders/SimpleLit.vert.slang";
constexpr const char* kSimpleLitFragPath =
    "Sample://Shaders/SimpleLit.frag.slang";

struct PrimitiveSpawn {
    const char* m_Name;
    const char* m_AssetPath;
    Nova::Core::UUID m_ExpectedAssetID;
    glm::vec3 m_Color;
    float m_HalfHeight; // local origin → bottom at scale 1
    float m_SpinSign;
};

// One of each engine primitive (stable AssetIDs).
constexpr std::array<PrimitiveSpawn, 6> kPrimitives{{
    { "Plane",    "Engine://Primitives/Plane",    Nova::Core::Asset::Assets::PrimitiveMeshAssetID::Plane,    { 0.55f, 0.55f, 0.58f }, 0.0f,  1.0f },
    { "Cube",     "Engine://Primitives/Cube",     Nova::Core::Asset::Assets::PrimitiveMeshAssetID::Cube,     { 0.35f, 0.55f, 0.95f }, 0.5f, -1.0f },
    { "Sphere",   "Engine://Primitives/Sphere",   Nova::Core::Asset::Assets::PrimitiveMeshAssetID::Sphere,   { 0.95f, 0.40f, 0.40f }, 0.5f,  1.0f },
    { "Cylinder", "Engine://Primitives/Cylinder", Nova::Core::Asset::Assets::PrimitiveMeshAssetID::Cylinder, { 0.40f, 0.85f, 0.55f }, 0.5f, -1.0f },
    { "Capsule",  "Engine://Primitives/Capsule",  Nova::Core::Asset::Assets::PrimitiveMeshAssetID::Capsule,  { 0.90f, 0.70f, 0.25f }, 1.0f,  1.0f },
    { "Torus",    "Engine://Primitives/Torus",    Nova::Core::Asset::Assets::PrimitiveMeshAssetID::Torus,    { 0.75f, 0.40f, 0.90f }, 0.2f, -1.0f },
}};

AssimpLayer::AssimpLayer() : Layer("AssimpLayer") {}

void AssimpLayer::OnAttach() {
    NOVA_LOG_INFO("AssimpLayer attached");

    auto& app = Nova::Core::Application::Get();
    auto& window = app.GetWindow();
    auto& imgui = app.GetImGuiLayer();

    const auto api = Nova::Core::GraphicsAPI::Vulkan;

    if (window.GetGraphicsAPI() == Nova::Core::GraphicsAPI::SDLRenderer)
        imgui.DestroyImGuiBackend(Nova::Core::GraphicsAPI::SDLRenderer);

    if (window.GetGraphicsAPI() != api) {
        if (!window.SetGraphicsAPI(api)) {
            NOVA_LOG_ERROR("AssimpLayer: failed to set GraphicsAPI::Vulkan");
            return;
        }
    }

    imgui.SetImGuiBackend(api);

    int width = 0, height = 0;
    window.GetWindowSize(width, height);
    if (width <= 0 || height <= 0) {
        width = 1280;
        height = 720;
    }
    m_ViewportSize = { static_cast<float>(width), static_cast<float>(height) };

    SetupRenderer(static_cast<uint32_t>(width), static_cast<uint32_t>(height));
    SetupScene();
}

void AssimpLayer::SetupRenderer(uint32_t width, uint32_t height) {
    namespace RHI = Nova::Core::Renderer::RHI;
    using namespace Nova::Core::Asset;
    using namespace Nova::Core::Asset::Assets;

    RHI::RHI_SwapchainDesc swapDesc{};
    swapDesc.m_Window = Nova::Core::Application::Get().GetWindow().GetSDLWindow();
    swapDesc.m_FramesInFlight = 3;
    swapDesc.m_CreateSurface = true;
    swapDesc.m_EnableSwapchain = true;
    swapDesc.m_PreferredPresentMode = RHI::RHI_PresentMode::Default;

    m_Renderer = RHI::IRenderer::Create(Nova::Core::GraphicsAPI::Vulkan, swapDesc);
    if (!m_Renderer) {
        NOVA_LOG_ERROR("AssimpLayer: failed to create RHI renderer");
        return;
    }

    auto acquireShader = [](const std::filesystem::path& uri) {
        auto handle = AssetManager::Get().Acquire<ShaderAsset>(uri);
        if (!AssetManager::Get().Load(handle)) {
            NOVA_LOG_WARN(("Failed to compile shader: " + uri.generic_string()).c_str());
            if (auto asset = AssetManager::Get().GetAsset(handle); asset && !asset->GetLastLog().empty())
                NOVA_LOG_WARN(asset->GetLastLog().c_str());
        }
        return AssetManager::Get().GetAsset(handle);
    };

    auto litVert = acquireShader(kSimpleLitVertPath);
    auto litFrag = acquireShader(kSimpleLitFragPath);

    RHI::RHI_RenderGraphBuilder rg;

    const auto backbuffer = rg.ImportTexture({
        width, height,
        RHI::RHI_TextureFormat::RGBA8,
        RHI::RHI_TextureUsage::ColorAttachment,
    }, RHI::RHI_ResourceState::Present);

    m_SimpleLitShader = rg.RegisterShader({
        .m_Name = "SimpleLit",
        .m_Vertex = litVert,
        .m_Fragment = litFrag,
        .m_VertexLayout = RHI::RHI_VertexLayout::Mesh,
    });

    rg.AddPass("Scene",
        [&](RHI::RHI_PassBuilder& b) {
            b.Write(backbuffer);
        },
        [this](RHI::IPassContext& ctx) {
            RenderScene(ctx);
        });

    rg.AddPass("UI",
        [&](RHI::RHI_PassBuilder& b) {
            b.Write(backbuffer);
            b.PresentOnly();
        },
        [](RHI::IPassContext& /*ctx*/) {});

    m_Renderer->SetRenderGraph(rg.Build(Nova::Core::GraphicsAPI::Vulkan));

    NOVA_LOG_INFO("AssimpLayer: renderer ready (SimpleLit)");
}

void AssimpLayer::SetupScene() {
    using namespace Nova::Core::Asset;
    using namespace Nova::Core::Asset::Assets;
    using namespace Nova::Core::Scene::Components;

    m_Camera = std::make_shared<Nova::Core::Math::Camera>(
        glm::vec3(0.0f, 3.5f, 9.0f),
        glm::vec3(0.0f, 0.5f, 0.0f),
        glm::vec3(0.0f, 1.0f, 0.0f),
        45.0f,
        m_ViewportSize.x / m_ViewportSize.y,
        0.1f,
        100.0f,
        true);

    auto& registry = m_Scene.GetRegistry();

    constexpr float kSpacing = 2.2f;
    const float firstX = -0.5f * kSpacing * static_cast<float>(kPrimitives.size() - 1);

    m_Primitives.clear();
    m_Primitives.reserve(kPrimitives.size());

    for (size_t i = 0; i < kPrimitives.size(); ++i) {
        const auto& spawn = kPrimitives[i];

        SceneMesh entry{};
        entry.m_Name = spawn.m_Name;
        entry.m_IsPrimitive = true;
        entry.m_ExpectedAssetID = spawn.m_ExpectedAssetID;
        entry.m_SpinSign = spawn.m_SpinSign;

        entry.m_Asset = AssetManager::Get()
            .Acquire<MeshAsset>(spawn.m_AssetPath, MeshAssetDesc{ .m_AABBTreeDepth = 1 });
        entry.m_Loaded = AssetManager::Get().Load(entry.m_Asset);

        if (entry.m_Loaded) {
            entry.m_Entity = m_Scene.CreateEntity(spawn.m_Name);
            registry.emplace<TransformComponent>(
                entry.m_Entity,
                glm::vec3(firstX + kSpacing * static_cast<float>(i), spawn.m_HalfHeight, 0.0f),
                glm::vec3(0.0f),
                glm::vec3(1.0f));

            Nova::Core::Renderer::RHI::MaterialGPU mat{};
            mat.m_BaseColor = spawn.m_Color;
            registry.emplace<MeshRendererComponent>(entry.m_Entity, mat);
            registry.emplace<MeshComponent>(entry.m_Entity, entry.m_Asset);

            NOVA_LOG_INFO((std::string("AssimpLayer: ") + spawn.m_Name +
                         " AssetID=" + std::to_string(entry.m_Asset.GetUUID()) +
                         " (expected " + std::to_string(spawn.m_ExpectedAssetID) + ")").c_str());
        } else {
            NOVA_LOG_ERROR((std::string("AssimpLayer: failed to load primitive ") + spawn.m_Name).c_str());
        }

        m_Primitives.push_back(std::move(entry));
    }

    // External mesh (random AssetID), placed behind the primitive row.
    m_Suzanne = {};
    m_Suzanne.m_Name = "Suzanne";
    m_Suzanne.m_IsPrimitive = false;
    m_Suzanne.m_SpinSign = 1.0f;
    m_Suzanne.m_Asset = AssetManager::Get().Acquire<MeshAsset>(kSuzannePath, MeshAssetDesc{ .m_AABBTreeDepth = 1 });
    m_Suzanne.m_Loaded = AssetManager::Get().Load(m_Suzanne.m_Asset);

    if (m_Suzanne.m_Loaded) {
        m_Suzanne.m_Entity = m_Scene.CreateEntity("Suzanne");
        registry.emplace<TransformComponent>(
            m_Suzanne.m_Entity,
            glm::vec3(0.0f, 0.0f, -2.8f),
            glm::vec3(0.0f),
            glm::vec3(1.2f));

        Nova::Core::Renderer::RHI::MaterialGPU mat{};
        mat.m_BaseColor = glm::vec3(0.85f, 0.55f, 0.25f);
        registry.emplace<MeshRendererComponent>(m_Suzanne.m_Entity, mat);
        registry.emplace<MeshComponent>(m_Suzanne.m_Entity, m_Suzanne.m_Asset);
    } else {
        NOVA_LOG_ERROR(("AssimpLayer: failed to load '" + std::string(kSuzannePath) + "'").c_str());
    }

    m_Dragon = {};
    m_Dragon.m_Name = "Dragon";
    m_Dragon.m_IsPrimitive = false;
    m_Dragon.m_SpinSign = 1.0f;
    m_Dragon.m_Asset = AssetManager::Get().Acquire<MeshAsset>(kDragonPath, MeshAssetDesc{ .m_AABBTreeDepth = 1 });
    m_Dragon.m_Loaded = AssetManager::Get().Load(m_Dragon.m_Asset);
    if (m_Dragon.m_Loaded) {
        m_Dragon.m_Entity = m_Scene.CreateEntity("Dragon");
        registry.emplace<TransformComponent>(
            m_Dragon.m_Entity,
            glm::vec3(0.0f, 0.0f, 2.8f),
            glm::vec3(0.0f),
            glm::vec3(3.0f));
        Nova::Core::Renderer::RHI::MaterialGPU mat{};
        mat.m_BaseColor = glm::vec3(0.85f, 0.55f, 0.25f);
        registry.emplace<MeshRendererComponent>(m_Dragon.m_Entity, mat);
        registry.emplace<MeshComponent>(m_Dragon.m_Entity, m_Dragon.m_Asset);
    } else {
        NOVA_LOG_ERROR(("AssimpLayer: failed to load '" + std::string(kDragonPath) + "'").c_str());
    }
}

void AssimpLayer::OnDetach() {
    NOVA_LOG_INFO("AssimpLayer detached");

    m_Primitives.clear();
    m_Suzanne = {};
    m_Camera.reset();
    m_Scene.Clear();

    if (m_Renderer) {
        Nova::Core::Application::Get().GetImGuiLayer().DestroyImGuiBackend(Nova::Core::GraphicsAPI::Vulkan);
        m_Renderer->Destroy();
        m_Renderer.reset();
    }
}

void AssimpLayer::OnUpdate(float dt) {
    m_DeltaTime = dt;
    m_ElapsedTime += dt;

    if (m_Renderer)
        m_Renderer->Update(dt);

    auto& registry = m_Scene.GetRegistry();
    auto spin = [&](const SceneMesh& mesh, float speed) {
        if (mesh.m_Entity == entt::null)
            return;
        if (auto* transform = registry.try_get<Nova::Core::Scene::Components::TransformComponent>(mesh.m_Entity))
            transform->m_Rotation.y = mesh.m_SpinSign * m_ElapsedTime * speed;
    };

    for (const auto& primitive : m_Primitives)
        spin(primitive, 0.45f);
    spin(m_Suzanne, 0.6f);
    spin(m_Dragon, 0.6f);
}

void AssimpLayer::PushFrameUniforms() {
    if (!m_Renderer)
        return;

    auto* graph = m_Renderer->GetRenderGraph();
    if (!graph)
        return;

    auto* shader = graph->GetShader(m_SimpleLitShader);
    if (!shader)
        return;

    shader->SetParameter("m_Time", m_ElapsedTime);
    shader->SetParameter("m_TimeDelta", m_DeltaTime);
    shader->SetParameter("m_FrameRate", m_DeltaTime > 0.0f ? 1.0f / m_DeltaTime : 0.0f);
    shader->SetParameter("m_Frame", static_cast<int>(m_FrameIndex++));
    shader->SetParameter("m_Resolution", glm::vec3(m_ViewportSize.x, m_ViewportSize.y, 1.0f));
}

void AssimpLayer::PushSceneUniforms() {
    if (!m_Renderer || !m_Camera)
        return;

    auto* graph = m_Renderer->GetRenderGraph();
    const auto* engine = graph ? graph->GetEngineParameterBlock() : nullptr;
    if (!engine || !engine->m_Scene.m_Uniforms.IsValid())
        return;

    Nova::Core::Renderer::RHI::SceneUniforms scene{};
    scene.m_Camera.m_View = m_Camera->GetViewMatrix();
    scene.m_Camera.m_Proj = m_Camera->GetProjectionMatrix();
    scene.m_Camera.m_ViewProj = scene.m_Camera.m_Proj * scene.m_Camera.m_View;
    scene.m_Camera.m_InvViewProj = glm::inverse(scene.m_Camera.m_ViewProj);
    scene.m_Camera.m_Position = m_Camera->m_LookFrom;
    scene.m_LightCount = 0;

    m_Renderer->UpdateGpuBuffer(engine->m_Scene.m_Uniforms, &scene, sizeof(scene), 0);
}

void AssimpLayer::PrepareGpuInstances() {
    if (!m_Renderer)
        return;

    auto* graph = m_Renderer->GetRenderGraph();
    const auto* engine = graph ? graph->GetEngineParameterBlock() : nullptr;
    if (!engine || !engine->m_Instances.IsValid() || !engine->m_Materials.IsValid())
        return;

    m_Instances.clear();
    m_Materials.clear();
    m_DrawEntities.clear();

    auto appendEntity = [&](entt::entity entity) {
        if (entity == entt::null)
            return;
        auto& registry = m_Scene.GetRegistry();
        auto* mrc = registry.try_get<Nova::Core::Scene::Components::MeshRendererComponent>(entity);
        auto* mc = registry.try_get<Nova::Core::Scene::Components::MeshComponent>(entity);
        auto meshAsset = mc ? Nova::Core::Asset::AssetManager::Get().GetAsset(mc->m_Mesh) : nullptr;
        if (!mrc || !mc || !meshAsset || !meshAsset->IsLoaded() || !meshAsset->GetCPUMesh())
            return;

        const uint32_t materialIndex = static_cast<uint32_t>(m_Materials.size());
        m_Materials.push_back(mrc->m_Material);

        Nova::Core::Renderer::RHI::InstanceGPU instance{};
        instance.m_Model = m_Scene.GetWorldTransform(entity);
        instance.m_MaterialIndex = materialIndex;
        m_Instances.push_back(instance);
        m_DrawEntities.push_back(entity);
    };

    for (const auto& primitive : m_Primitives)
        appendEntity(primitive.m_Entity);
    appendEntity(m_Suzanne.m_Entity);
    appendEntity(m_Dragon.m_Entity);

    Nova::Core::Renderer::RHI::EnsureGpuBufferCapacity(
        *m_Renderer, engine->m_Instances, std::max(static_cast<uint32_t>(m_Instances.size()), 1u));
    Nova::Core::Renderer::RHI::EnsureGpuBufferCapacity(
        *m_Renderer, engine->m_Materials, std::max(static_cast<uint32_t>(m_Materials.size()), 1u));

    if (!m_Instances.empty()) {
        Nova::Core::Renderer::RHI::UpdateStructuredBufferRange<Nova::Core::Renderer::RHI::InstanceGPU>(
            *m_Renderer, engine->m_Instances,
            std::span<const Nova::Core::Renderer::RHI::InstanceGPU>(m_Instances), 0);
    }
    if (!m_Materials.empty()) {
        Nova::Core::Renderer::RHI::UpdateStructuredBufferRange<Nova::Core::Renderer::RHI::MaterialGPU>(
            *m_Renderer, engine->m_Materials,
            std::span<const Nova::Core::Renderer::RHI::MaterialGPU>(m_Materials), 0);
    }
}

void AssimpLayer::DrawMeshEntity(
    Nova::Core::Renderer::RHI::IPassContext& ctx,
    entt::entity entity,
    uint32_t firstInstance)
{
    if (entity == entt::null)
        return;

    auto& registry = m_Scene.GetRegistry();
    auto* mc = registry.try_get<Nova::Core::Scene::Components::MeshComponent>(entity);
    auto meshAsset = mc ? Nova::Core::Asset::AssetManager::Get().GetAsset(mc->m_Mesh) : nullptr;
    if (!mc || !meshAsset || !meshAsset->IsLoaded())
        return;

    auto cpuMesh = meshAsset->GetCPUMesh();
    if (!cpuMesh)
        return;

    ctx.BindShader(m_SimpleLitShader);

    // One draw per object, reading that object's InstanceGPU via firstInstance.
    Nova::Core::Renderer::RHI::RHI_DrawIndexedCommand cmd{};
    cmd.m_Mesh = cpuMesh;
    cmd.m_Topology = Nova::Core::Renderer::RHI::RHI_PrimitiveTopology::Triangles;
    cmd.m_IndexType = Nova::Core::Renderer::RHI::RHI_IndexType::UInt32;
    cmd.m_IndexCount = cpuMesh->GetIndexCount();
    cmd.m_InstanceCount = 1;
    cmd.m_FirstInstance = firstInstance;
    ctx.DrawIndexed(cmd);
}

void AssimpLayer::RenderScene(Nova::Core::Renderer::RHI::IPassContext& ctx) {
    for (uint32_t i = 0; i < static_cast<uint32_t>(m_DrawEntities.size()); ++i)
        DrawMeshEntity(ctx, m_DrawEntities[i], i);
}

void AssimpLayer::OnBegin() {
    if (!m_Renderer)
        return;

    m_Renderer->BeginFrame();
    PushFrameUniforms();
    PushSceneUniforms();
    PrepareGpuInstances();
}

void AssimpLayer::OnRender() {
    if (m_Renderer)
        m_Renderer->RenderFrame();
}

void AssimpLayer::OnEnd() {
    if (m_Renderer)
        m_Renderer->EndFrame();
}

void AssimpLayer::DrawMeshInfoPanel(const SceneMesh& mesh) const {
    const std::string title = mesh.m_IsPrimitive
        ? mesh.m_Name + " (engine primitive)"
        : mesh.m_Name + " (external .obj)";
    ImGui::SeparatorText(title.c_str());

    ImGui::TextColored(
        mesh.m_Loaded ? ImVec4(0.3f, 0.9f, 0.4f, 1.0f) : ImVec4(1.0f, 0.3f, 0.3f, 1.0f),
        mesh.m_Loaded ? "Load: OK" : "Load: FAILED");

    if (!mesh.m_Asset)
        return;

    if (mesh.m_IsPrimitive) {
        ImGui::Text("AssetID: %u (expected %u)", mesh.m_Asset.GetUUID(), mesh.m_ExpectedAssetID);
    } else {
        ImGui::Text("AssetID: %u", mesh.m_Asset.GetUUID());
    }

    auto asset = Nova::Core::Asset::AssetManager::Get().GetAsset(mesh.m_Asset);
    if (asset) {
        if (auto cpuMesh = asset->GetCPUMesh()) {
            const size_t vertexCount = cpuMesh->GetVertexCount();
            const size_t polygonCount = cpuMesh->GetIndexCount() / 3;
            ImGui::Text("Vertices:  %zu", vertexCount);
            ImGui::Text("Polygons:  %zu", polygonCount);
        } else {
            ImGui::TextDisabled("Vertices / polygons: n/a");
        }
    } else {
        ImGui::TextDisabled("Vertices / polygons: n/a");
    }
}

void AssimpLayer::OnImGuiRender() {
    ImGui::Begin("Assimp Object Loading");

    ImGui::TextUnformatted("Shader: SimpleLit (hardcoded directional light)");
    ImGui::Text("Engine reserved AssetIDs: [0, %u)", Nova::Core::kEngineReservedUUIDEnd);
    ImGui::Spacing();

    ImGui::TextUnformatted("Engine primitives");
    for (const auto& primitive : m_Primitives) {
        DrawMeshInfoPanel(primitive);
        ImGui::Spacing();
    }

    ImGui::TextUnformatted("External mesh");
    DrawMeshInfoPanel(m_Suzanne);
    DrawMeshInfoPanel(m_Dragon);
    ImGui::End();
}

void AssimpLayer::OnEvent(Nova::Core::Events::Event& e) {
    Nova::Core::Events::EventDispatcher dispatcher(e);
    dispatcher.Dispatch<Nova::Core::Events::KeyPressedEvent>([this](Nova::Core::Events::KeyPressedEvent& ev) {
        return OnKeyPressed(ev);
    });
    dispatcher.Dispatch<Nova::Core::Events::WindowResizeEvent>([this](Nova::Core::Events::WindowResizeEvent& ev) {
        return OnWindowResized(ev);
    });
}

bool AssimpLayer::OnKeyPressed(Nova::Core::Events::KeyPressedEvent& e) {
    if (e.IsRepeat())
        return false;
    return false;
}

bool AssimpLayer::OnWindowResized(Nova::Core::Events::WindowResizeEvent& e) {
    const uint32_t w = e.GetWidth();
    const uint32_t h = e.GetHeight();
    if (w == 0 || h == 0)
        return false;

    m_ViewportSize = { static_cast<float>(w), static_cast<float>(h) };
    if (m_Camera)
        m_Camera->m_AspectRatio = m_ViewportSize.x / m_ViewportSize.y;

    if (m_Renderer)
        m_Renderer->Resize(static_cast<int>(w), static_cast<int>(h));
    return false;
}