#include "Editor/EditorRenderExtension.h"

#include <filesystem>

#include "Asset/AssetManager.h"
#include "Asset/Assets/MeshAsset.h"
#include "Asset/Assets/ShaderAsset.h"
#include "Core/Log.h"
#include "Editor/EditorSelection.h"
#include "Renderer/RHI/RHI_Renderer.h"
#include "Scene/Components/MeshComponent.h"
#include "Scene/Components/TransformComponent.h"
#include "Scene/Scene.h"

namespace Nova::Editor {

    namespace RHI = Core::Renderer::RHI;
    using Core::Asset::AssetManager;
    using Core::Asset::Assets::ShaderAsset;
    using Core::Renderer::SceneRenderTargets;

    namespace {

        std::shared_ptr<ShaderAsset> LoadShader(const std::filesystem::path& uri) {
            auto shader = AssetManager::Get().AcquireAndLoad<ShaderAsset>(uri);
            if (shader && !shader->IsLoaded()) {
                NOVA_LOG_WARN(("Failed to compile shader asset: " + uri.generic_string()).c_str());
                if (!shader->GetLastLog().empty())
                    NOVA_LOG_WARN(shader->GetLastLog().c_str());
            }
            return shader;
        }

        RHI::RHI_TextureDesc SelectionTargetDesc(const SceneRenderTargets& targets) {
            return {
                targets.m_Width, targets.m_Height, RHI::RHI_TextureFormat::RGBA8,
                RHI::RHI_TextureUsage::ColorAttachment | RHI::RHI_TextureUsage::Sampled,
                /*m_Layers*/ 1,
                /*m_ResizeWithViewport*/ true,
                /*m_ComparisonSampler*/ false,
                /*m_RegisterImGui*/ false,
            };
        }

    } // namespace

    void EditorRenderExtension::SetupPassesBeforeScene(RHI::RHI_RenderGraphBuilder& fg, const SceneRenderTargets& targets) {
        m_GridShader = fg.RegisterShader({
            .m_Name = "Grid",
            .m_Vertex = LoadShader("Editor://Shaders/Grid.vert.slang"),
            .m_Fragment = LoadShader("Editor://Shaders/Grid.frag.slang"),
            .m_VertexLayout = RHI::RHI_VertexLayout::FullscreenQuad,
            .m_AlphaBlend = true,
        });

        const RHI::RHI_TextureHandle color = targets.m_Color;
        const RHI::RHI_TextureHandle depth = targets.m_Depth;
        fg.AddPass("Grid",
            [=](RHI::RHI_PassBuilder& b) {
                b.Read(color);
                b.Write(color);
                b.Read(depth);
                b.Write(depth);
            },
            [this](RHI::IPassContext& ctx) {
                RenderGrid(ctx);
            });
    }

    void EditorRenderExtension::SetupPassesAfterScene(RHI::RHI_RenderGraphBuilder& fg, const SceneRenderTargets& targets) {
        auto fullscreenVert = LoadShader("Editor://Shaders/SelectionFullscreen.vert.slang");
        auto maskVert = LoadShader("Editor://Shaders/SelectionMask.vert.slang");

        m_SelectionMaskShader = fg.RegisterShader({
            .m_Name = "SelectionMask",
            .m_Vertex = maskVert,
            .m_Fragment = LoadShader("Editor://Shaders/SelectionMask.frag.slang"),
            .m_VertexLayout = RHI::RHI_VertexLayout::Mesh,
            .m_DepthTest = true,
            .m_DepthWrite = false,
            .m_CullMode = RHI::RHI_CullMode::Back,
            .m_DepthCompare = RHI::RHI_DepthCompare::LessOrEqual,
        });
        m_SelectionMaskOccludedShader = fg.RegisterShader({
            .m_Name = "SelectionMaskOccluded",
            .m_Vertex = maskVert,
            .m_Fragment = LoadShader("Editor://Shaders/SelectionMaskOccluded.frag.slang"),
            .m_VertexLayout = RHI::RHI_VertexLayout::Mesh,
            .m_DepthTest = true,
            .m_DepthWrite = false,
            .m_CullMode = RHI::RHI_CullMode::Back,
            .m_DepthCompare = RHI::RHI_DepthCompare::Greater,
        });
        m_SelectionBlurHShader = fg.RegisterShader({
            .m_Name = "SelectionBlurH",
            .m_Vertex = fullscreenVert,
            .m_Fragment = LoadShader("Editor://Shaders/SelectionOutlineBlurH.frag.slang"),
            .m_VertexLayout = RHI::RHI_VertexLayout::FullscreenQuad,
            .m_DepthTest = false,
            .m_DepthWrite = false,
            .m_CullMode = RHI::RHI_CullMode::None,
        });
        m_SelectionBlurVShader = fg.RegisterShader({
            .m_Name = "SelectionBlurV",
            .m_Vertex = fullscreenVert,
            .m_Fragment = LoadShader("Editor://Shaders/SelectionOutlineBlurV.frag.slang"),
            .m_VertexLayout = RHI::RHI_VertexLayout::FullscreenQuad,
            .m_DepthTest = false,
            .m_DepthWrite = false,
            .m_CullMode = RHI::RHI_CullMode::None,
        });
        m_SelectionCompositeShader = fg.RegisterShader({
            .m_Name = "SelectionComposite",
            .m_Vertex = fullscreenVert,
            .m_Fragment = LoadShader("Editor://Shaders/SelectionOutlineComposite.frag.slang"),
            .m_VertexLayout = RHI::RHI_VertexLayout::FullscreenQuad,
            .m_AlphaBlend = true,
            .m_AdditiveBlend = true,
            .m_DepthTest = false,
            .m_DepthWrite = false,
            .m_CullMode = RHI::RHI_CullMode::None,
        });

        const RHI::RHI_TextureHandle color = targets.m_Color;
        const RHI::RHI_TextureHandle depth = targets.m_Depth;
        const RHI::RHI_TextureHandle mask = fg.CreateTexture(SelectionTargetDesc(targets));
        const RHI::RHI_TextureHandle blurTemp = fg.CreateTexture(SelectionTargetDesc(targets));
        const RHI::RHI_TextureHandle blurred = fg.CreateTexture(SelectionTargetDesc(targets));
        m_SelectionMask = mask;
        m_SelectionBlurTemp = blurTemp;
        m_SelectionBlurred = blurred;

        fg.AddPass("SelectionMask",
            [=](RHI::RHI_PassBuilder& b) {
                b.Write(mask);
                b.Read(depth);
                b.Write(depth);
            },
            [this](RHI::IPassContext& ctx) {
                RenderSelectionMask(ctx);
            });

        fg.AddPass("SelectionBlurH",
            [=](RHI::RHI_PassBuilder& b) {
                b.Read(mask);
                b.Write(blurTemp);
                b.Read(depth);
                b.Write(depth);
            },
            [this](RHI::IPassContext& ctx) {
                if (HasSelectionToDraw())
                    ctx.DrawFullscreen(m_SelectionBlurHShader);
            });

        fg.AddPass("SelectionBlurV",
            [=](RHI::RHI_PassBuilder& b) {
                b.Read(blurTemp);
                b.Write(blurred);
                b.Read(depth);
                b.Write(depth);
            },
            [this](RHI::IPassContext& ctx) {
                if (HasSelectionToDraw())
                    ctx.DrawFullscreen(m_SelectionBlurVShader);
            });

        fg.AddPass("SelectionComposite",
            [=](RHI::RHI_PassBuilder& b) {
                b.Read(mask);
                b.Read(blurred);
                b.Read(color);
                b.Write(color);
                b.Read(depth);
                b.Write(depth);
            },
            [this](RHI::IPassContext& ctx) {
                if (HasSelectionToDraw())
                    ctx.DrawFullscreen(m_SelectionCompositeShader);
            });
    }

    void EditorRenderExtension::OnRenderGraphReady(RHI::IRenderGraph& graph) {
        BindOutlineTextures(graph);
    }

    void EditorRenderExtension::BindOutlineTextures(RHI::IRenderGraph& graph) {
        auto bind = [&](RHI::RHI_ShaderHandle shaderHandle, const char* textureName, const char* samplerName, RHI::RHI_TextureHandle texture) {
            auto* shader = graph.GetShader(shaderHandle);
            if (!shader)
                return;
            uint64_t imageView = 0;
            uint64_t sampler = 0;
            if (!graph.GetSampledTextureNativeHandles(texture, imageView, sampler))
                return;
            shader->BindSampledTexture(textureName, samplerName, imageView, sampler);
        };

        bind(m_SelectionBlurHShader, "outline.source", "outline.sourceSampler", m_SelectionMask);
        bind(m_SelectionBlurVShader, "outline.source", "outline.sourceSampler", m_SelectionBlurTemp);
        bind(m_SelectionCompositeShader, "outline.selectionMask", "outline.selectionMaskSampler", m_SelectionMask);
        bind(m_SelectionCompositeShader, "outline.selectionBlurred", "outline.selectionBlurredSampler", m_SelectionBlurred);
    }

    void EditorRenderExtension::PrepareFrame(Core::Renderer::SceneRenderFrame& frame) {
        for (RHI::RHI_ShaderHandle shader : { m_GridShader, m_SelectionMaskShader, m_SelectionMaskOccludedShader })
            frame.ApplyFrameUniforms(shader);

        m_SelectionInstances.clear();
        m_SelectionBatches.clear();
        if (!m_Enabled || !m_Selection || m_Selection->Empty())
            return;

        const Core::Scene::Scene& scene = frame.GetScene();
        const auto& registry = scene.GetRegistry();

        // One instance + one draw per selected entity (keeps mesh pairing trivial).
        std::vector<std::shared_ptr<RHI::RHI_Mesh>> meshes;
        std::vector<Core::UUID> meshIds;
        for (entt::entity entity : m_Selection->GetEntities()) {
            if (!registry.valid(entity) || !registry.all_of<Core::Scene::Components::TransformComponent>(entity))
                continue;
            const auto* mc = registry.try_get<Core::Scene::Components::MeshComponent>(entity);
            auto meshAsset = mc ? AssetManager::Get().GetAsset(mc->m_Mesh) : nullptr;
            auto cpuMesh = (meshAsset && meshAsset->IsLoaded()) ? meshAsset->GetCPUMesh() : nullptr;
            if (!cpuMesh)
                continue;

            RHI::InstanceGPU& instance = m_SelectionInstances.emplace_back();
            instance.m_Model = scene.GetWorldTransform(entity);
            instance.m_MaterialIndex = 0;
            meshes.push_back(std::move(cpuMesh));
            meshIds.push_back(mc->m_Mesh.GetUUID());
        }

        if (m_SelectionInstances.empty())
            return;

        const uint32_t first = frame.AppendInstances(m_SelectionInstances);
        for (size_t i = 0; i < meshes.size(); ++i)
            m_SelectionBatches.push_back({ meshIds[i], meshes[i], first + static_cast<uint32_t>(i), 1u });
    }

    void EditorRenderExtension::RenderGrid(RHI::IPassContext& ctx) {
        if (!m_Enabled || !m_ShowGrid)
            return;
        auto* shader = ctx.GetShader(m_GridShader);
        if (!shader)
            return;
        shader->SetParameter("m_Resolution", glm::vec3(ctx.GetRenderWidth(), ctx.GetRenderHeight(), 1.0f));
        ctx.DrawFullscreen(m_GridShader);
    }

    void EditorRenderExtension::RenderSelectionMask(RHI::IPassContext& ctx) {
        if (!HasSelectionToDraw())
            return;

        // Occluded (R+G) then visible (R, G→0): both write R so the blur halo
        // uses a full silhouette; visible clears G on the front surface so
        // self-occlusion does not leave a yellow x-ray fill.
        Core::Renderer::DrawInstanceBatches(ctx, m_SelectionMaskOccludedShader, m_SelectionBatches);
        Core::Renderer::DrawInstanceBatches(ctx, m_SelectionMaskShader, m_SelectionBatches);
    }

} // namespace Nova::Editor