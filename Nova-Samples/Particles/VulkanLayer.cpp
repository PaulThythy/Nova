#include "VulkanLayer.h"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <iterator>

#include <SDL3/SDL.h>

#include "Asset/AssetManager.h"
#include "Asset/Assets/ShaderAsset.h"
#include "Core/Application.h"
#include "Core/Window.h"
#include "Core/GraphicsAPI.h"
#include "Core/Log.h"
#include "Math/Vertex.h"
#include "Renderer/RHI/RHI_RenderGraphBuilder.h"
#include "SDLLayer.h"

#include "imgui.h"

constexpr const char* kComputePath = "Sample://Shaders/Particles.comp.slang";
constexpr const char* kVertPath = "Sample://Shaders/Particles.vert.slang";
constexpr const char* kFragPath = "Sample://Shaders/Particles.frag.slang";
constexpr uint32_t kComputeGroupSize = 64;
constexpr uint32_t kInitialParticleCapacity = 256;

std::shared_ptr<Nova::Core::Renderer::RHI::RHI_Mesh> CreatePointMesh() {
    Nova::Core::Math::Vertex v{};
    v.m_Position = {0.0f, 0.0f, 0.0f};
    v.m_Normal = {0.0f, 0.0f, 1.0f};
    v.m_TexCoord = {0.0f, 0.0f};
    v.m_Color = {1.0f, 1.0f, 1.0f};
    return std::make_shared<Nova::Core::Renderer::RHI::RHI_Mesh>(
        std::vector<Nova::Core::Math::Vertex>{v},
        std::vector<uint32_t>{0});
}

VulkanLayer::VulkanLayer() : Layer("VulkanLayer") {}

bool VulkanLayer::CreateRendererAndGraph(uint32_t width, uint32_t height) {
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
        NOVA_LOG_ERROR("VulkanLayer: failed to create RHI renderer");
        return false;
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

    auto compute = acquireShader(kComputePath);
    auto vert = acquireShader(kVertPath);
    auto frag = acquireShader(kFragPath);

    RHI::RHI_RenderGraphBuilder rg;

    const auto backbuffer = rg.ImportTexture({
        width, height,
        RHI::RHI_TextureFormat::RGBA8,
        RHI::RHI_TextureUsage::ColorAttachment,
    }, RHI::RHI_ResourceState::Present);

    const auto particlesGraphBuffer = rg.CreateBuffer({
        .m_Size = sizeof(ParticleGPU) * kInitialParticleCapacity,
        .m_Usage = RHI::RHI_BufferUsage::Storage,
    });

    m_ComputeShader = rg.RegisterShader({
        .m_Name = "ParticlesCompute",
        .m_Compute = compute,
    });

    m_DrawShader = rg.RegisterShader({
        .m_Name = "ParticlesDraw",
        .m_Vertex = vert,
        .m_Fragment = frag,
        .m_VertexLayout = RHI::RHI_VertexLayout::Mesh,
        .m_PrimitiveTopology = RHI::RHI_PrimitiveTopology::Points,
        .m_DepthTest = false,
        .m_DepthWrite = false,
        .m_CullMode = RHI::RHI_CullMode::None,
    });

    m_PointMesh = CreatePointMesh();

    rg.AddPass("Simulate",
        [&](RHI::RHI_PassBuilder& b) {
            b.Write(particlesGraphBuffer);
        },
        [this](RHI::IPassContext& ctx) {
            if (!m_Renderer || m_Particles.empty())
                return;

            auto* shader = ctx.GetShader(m_ComputeShader);
            if (!shader)
                return;

            if (m_DescriptorsDirty)
                CommitParticleDescriptors();

            const ParticleSimParams params = MakeSimParams(m_DeltaTime, m_BoundsWidth, m_BoundsHeight);
            shader->SetPushConstantData(&params, sizeof(params));
            ctx.BindShader(m_ComputeShader);

            const uint32_t groups = (static_cast<uint32_t>(m_Particles.size()) + kComputeGroupSize - 1) / kComputeGroupSize;
            ctx.Dispatch(std::max(1u, groups), 1, 1);
        });

    rg.AddPass("Draw",
        [&](RHI::RHI_PassBuilder& b) {
            b.Read(particlesGraphBuffer);
            b.Write(backbuffer);
        },
        [this](RHI::IPassContext& ctx) {
            if (!m_Renderer || m_Particles.empty() || !m_PointMesh)
                return;

            auto* shader = ctx.GetShader(m_DrawShader);
            if (!shader)
                return;

            if (m_DescriptorsDirty)
                CommitParticleDescriptors();

            shader->ClearPushConstantData();
            shader->SetParameter("m_Resolution", glm::vec3(m_BoundsWidth, m_BoundsHeight, 1.0f));
            ctx.BindShader(m_DrawShader);

            RHI::RHI_DrawIndexedCommand cmd{};
            cmd.m_Mesh = m_PointMesh;
            cmd.m_Topology = RHI::RHI_PrimitiveTopology::Points;
            cmd.m_IndexType = RHI::RHI_IndexType::UInt32;
            cmd.m_IndexCount = 1;
            cmd.m_InstanceCount = static_cast<uint32_t>(m_Particles.size());
            ctx.DrawIndexed(cmd);
        });

    rg.AddPass("UI",
        [&](RHI::RHI_PassBuilder& b) {
            b.Write(backbuffer);
            b.PresentOnly();
        },
        [](RHI::IPassContext& /*ctx*/) {});

    m_Renderer->SetRenderGraph(rg.Build(Nova::Core::GraphicsAPI::Vulkan));
    return m_Renderer->GetRenderGraph() != nullptr;
}

void VulkanLayer::OnAttach() {
    NOVA_LOG_INFO("VulkanLayer attached");

    auto& app = Nova::Core::Application::Get();
    auto& window = app.GetWindow();
    auto& imgui = app.GetImGuiLayer();

    const auto api = Nova::Core::GraphicsAPI::Vulkan;

    if (window.GetGraphicsAPI() == Nova::Core::GraphicsAPI::SDLRenderer)
        imgui.DestroyImGuiBackend(Nova::Core::GraphicsAPI::SDLRenderer);

    if (window.GetGraphicsAPI() != api) {
        if (!window.SetGraphicsAPI(api)) {
            NOVA_LOG_ERROR("VulkanLayer: failed to set GraphicsAPI::Vulkan");
            return;
        }
    }

    imgui.SetImGuiBackend(api);

    int width = 0;
    int height = 0;
    window.GetWindowSize(width, height);
    if (width <= 0 || height <= 0) {
        width = 1280;
        height = 720;
    }
    m_BoundsWidth = static_cast<float>(width);
    m_BoundsHeight = static_cast<float>(height);

    if (!CreateRendererAndGraph(static_cast<uint32_t>(width), static_cast<uint32_t>(height))) {
        NOVA_LOG_ERROR("VulkanLayer: renderer/graph setup failed");
        return;
    }

    SyncParticleCount();
    EnsureParticleBuffers();
    m_ParticlesDirty = true;
    m_DescriptorsDirty = true;
    NOVA_LOG_INFO("VulkanLayer: Vulkan renderer + particle graph ready");
}

void VulkanLayer::OnDetach() {
    NOVA_LOG_INFO("VulkanLayer detached");

    if (m_Renderer) {
        Nova::Core::Application::Get().GetImGuiLayer().DestroyImGuiBackend(
            Nova::Core::GraphicsAPI::Vulkan);

        if (m_ParticlesBuffer.IsValid())
            m_Renderer->DestroyGpuBuffer(m_ParticlesBuffer);

        m_ParticlesBuffer = {};
        m_PointMesh.reset();
        m_Renderer->Destroy();
        m_Renderer.reset();
    }

    m_Particles.clear();
    m_GpuParticles.clear();
}

void VulkanLayer::SyncParticleCount() {
    const std::size_t target = static_cast<std::size_t>(std::max(0, m_ParticleCount));
    if (m_Particles.size() == target)
        return;

    if (m_Particles.size() > target) {
        m_Particles.resize(target);
        return;
    }

    auto extra = Particle::GenerateRandom(target - m_Particles.size(), m_BoundsWidth, m_BoundsHeight);
    m_Particles.insert(m_Particles.end(),
                       std::make_move_iterator(extra.begin()),
                       std::make_move_iterator(extra.end()));
    m_ParticlesDirty = true;
}

void VulkanLayer::RegenerateParticles() {
    m_Particles.clear();
    SyncParticleCount();
    m_ParticlesDirty = true;
}

void VulkanLayer::EnsureParticleBuffers() {
    namespace RHI = Nova::Core::Renderer::RHI;
    if (!m_Renderer)
        return;

    const uint32_t count = std::max(1u, static_cast<uint32_t>(m_Particles.size()));

    if (!m_ParticlesBuffer.IsValid()) {
        // Single region (no FIF): GPU owns live state; CPU uploads only when dirty.
        RHI::RHI_GpuBufferDesc desc{};
        desc.m_ElementSize = sizeof(ParticleGPU);
        desc.m_ElementCount = std::max(count, kInitialParticleCapacity);
        desc.m_PerFrameInFlight = false;
        desc.m_DebugName = "Particles";
        m_ParticlesBuffer = m_Renderer->CreateRWStructuredBuffer(desc);
        m_DescriptorsDirty = true;
    } else {
        const uint32_t before = m_Renderer->GetGpuBufferElementCount(m_ParticlesBuffer);
        if (RHI::EnsureGpuBufferCapacity(*m_Renderer, m_ParticlesBuffer, count)
            && m_Renderer->GetGpuBufferElementCount(m_ParticlesBuffer) != before) {
            m_DescriptorsDirty = true;
            m_ParticlesDirty = true; // contents lost on resize
        }
    }
}

void VulkanLayer::UploadParticles() {
    if (!m_Renderer || !m_ParticlesBuffer.IsValid())
        return;

    m_GpuParticles.resize(m_Particles.size());
    for (std::size_t i = 0; i < m_Particles.size(); ++i) {
        const Particle& src = m_Particles[i];
        ParticleGPU& dst = m_GpuParticles[i];
        dst.m_Position = src.m_Position;
        dst.m_PreviousPosition = src.m_PreviousPosition;
        dst.m_Velocity = src.m_Velocity;
        dst.m_Radius = src.m_Radius;
        dst.m_Mass = src.m_Mass;
        dst.m_Color = PackColorRGBA8(src.m_Red, src.m_Green, src.m_Blue);
        dst.m_Pad = 0;
    }

    if (!m_GpuParticles.empty()) {
        Nova::Core::Renderer::RHI::UpdateStructuredBufferRange<ParticleGPU>(
            *m_Renderer, m_ParticlesBuffer, m_GpuParticles, 0);
    }
    m_ParticlesDirty = false;
}

ParticleSimParams VulkanLayer::MakeSimParams(float dt, float boundsW, float boundsH) const {
    ParticleSimParams params{};
    params.m_DeltaTime = dt;
    params.m_GravityY = m_GravityY;
    params.m_BoundsWidth = boundsW;
    params.m_BoundsHeight = boundsH;
    params.m_ParticleCount = static_cast<int>(m_Particles.size());
    params.m_CollisionsEnabled = m_CollisionsEnabled ? 1 : 0;
    params.m_Iterations = std::max(1, m_CollisionIterations);
    return params;
}

void VulkanLayer::CommitParticleDescriptors() {
    if (!m_Renderer || !m_ParticlesBuffer.IsValid())
        return;

    auto* graph = m_Renderer->GetRenderGraph();
    if (!graph)
        return;

    // Bind once (or after resize). Same physical buffer for compute RW and draw read-only views.
    if (auto* compute = graph->GetShader(m_ComputeShader)) {
        compute->Resources().SetBuffer("particles.particles", m_ParticlesBuffer, *m_Renderer, 0);
        compute->CommitResources();
    }
    if (auto* draw = graph->GetShader(m_DrawShader)) {
        draw->Resources().SetBuffer("particles.particles", m_ParticlesBuffer, *m_Renderer, 0);
        draw->CommitResources();
    }

    m_DescriptorsDirty = false;
}

void VulkanLayer::OnUpdate(float dt) {
    m_DeltaTime = dt;

    int width = 0;
    int height = 0;
    Nova::Core::Application::Get().GetWindow().GetWindowSize(width, height);
    if (width > 0 && height > 0) {
        m_BoundsWidth = static_cast<float>(width);
        m_BoundsHeight = static_cast<float>(height);
    }

    SyncParticleCount();

    if (m_Renderer)
        m_Renderer->Update(dt);
}

void VulkanLayer::OnBegin() {
    if (!m_Renderer)
        return;

    m_Renderer->BeginFrame();

    EnsureParticleBuffers();
    if (m_ParticlesDirty)
        UploadParticles();
}

void VulkanLayer::OnRender() {
    if (m_Renderer)
        m_Renderer->RenderFrame();
}

void VulkanLayer::OnEnd() {
    if (m_Renderer)
        m_Renderer->EndFrame();
}

void VulkanLayer::OnImGuiRender() {
    ImGui::Begin("VulkanLayer");
    ImGui::Text("Graphics API: Vulkan");
    const float fps = ImGui::GetIO().Framerate;
    ImGui::Text("%.1f FPS (%.3f ms)", fps, fps > 0.0f ? 1000.0f / fps : 0.0f);
    ImGui::Text("Active particles: %zu", m_Particles.size());
    ImGui::Text("Simulation: compute | Draw: points");

    ImGui::SliderInt("Particle count", &m_ParticleCount, 0, 1000);
    ImGui::SliderFloat("Gravity Y", &m_GravityY, -1000.0f, 1000.0f, "%.0f px/s²");
    ImGui::Checkbox("Particle collisions", &m_CollisionsEnabled);
    if (m_CollisionsEnabled)
        ImGui::SliderInt("Collision iterations", &m_CollisionIterations, 1, 16);

    if (ImGui::Button("Regenerate"))
        RegenerateParticles();

    ImGui::Text("Press SPACE to transition to SDLLayer");
    ImGui::End();
}

void VulkanLayer::OnEvent(Nova::Core::Events::Event& e) {
    Nova::Core::Events::EventDispatcher dispatcher(e);
    dispatcher.Dispatch<Nova::Core::Events::KeyPressedEvent>([this](Nova::Core::Events::KeyPressedEvent& ev) {
        return OnKeyPressed(ev);
    });
}

bool VulkanLayer::OnKeyPressed(Nova::Core::Events::KeyPressedEvent& e) {
    if (e.IsRepeat())
        return false;

    if (e.GetKeyCode() == SDLK_SPACE) {
        Nova::Core::Application::Get().GetLayerStack().QueueLayerTransition<SDLLayer>(this);
        NOVA_LOG_INFO("VulkanLayer: transition to SDLLayer requested");
        return true;
    }

    return false;
}