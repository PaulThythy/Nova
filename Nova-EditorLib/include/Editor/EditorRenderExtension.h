#ifndef NOVA_EDITOR_EDITORRENDEREXTENSION_H
#define NOVA_EDITOR_EDITORRENDEREXTENSION_H

#include <vector>

#include "Renderer/SceneRenderer/SceneRenderBatches.h"
#include "Renderer/SceneRenderer/SceneRenderExtension.h"

namespace Nova::Editor {

    class EditorSelection;

    /**
     * Editor-only passes plugged into the engine SceneRenderer:
     * infinite grid (before the scene) and selection outline (mask + blur + composite, after the scene).
     * Shaders come from the `Editor://` mount.
     */
    class EditorRenderExtension final : public Core::Renderer::ISceneRenderExtension {
    public:
        void SetupPassesBeforeScene(Core::Renderer::RHI::RHI_RenderGraphBuilder& builder, const Core::Renderer::SceneRenderTargets& targets) override;
        void SetupPassesAfterScene(Core::Renderer::RHI::RHI_RenderGraphBuilder& builder, const Core::Renderer::SceneRenderTargets& targets) override;
        void OnRenderGraphReady(Core::Renderer::RHI::IRenderGraph& graph) override;
        void PrepareFrame(Core::Renderer::SceneRenderFrame& frame) override;

        /** Disabled extensions keep their passes but draw nothing (Play mode). */
        void SetEnabled(bool enabled) { m_Enabled = enabled; }
        bool IsEnabled() const { return m_Enabled; }

        void SetShowGrid(bool show) { m_ShowGrid = show; }
        bool IsGridVisible() const { return m_ShowGrid; }

        /** Non-owning; null disables the outline. */
        void SetSelection(const EditorSelection* selection) { m_Selection = selection; }

    private:
        bool HasSelectionToDraw() const { return m_Enabled && !m_SelectionBatches.empty(); }

        void RenderGrid(Core::Renderer::RHI::IPassContext& ctx);
        void RenderSelectionMask(Core::Renderer::RHI::IPassContext& ctx);
        void BindOutlineTextures(Core::Renderer::RHI::IRenderGraph& graph);

        bool m_Enabled = true;
        bool m_ShowGrid = true;
        const EditorSelection* m_Selection = nullptr;

        Core::Renderer::RHI::RHI_ShaderHandle m_GridShader{};
        Core::Renderer::RHI::RHI_ShaderHandle m_SelectionMaskShader{};
        Core::Renderer::RHI::RHI_ShaderHandle m_SelectionMaskOccludedShader{};
        Core::Renderer::RHI::RHI_ShaderHandle m_SelectionBlurHShader{};
        Core::Renderer::RHI::RHI_ShaderHandle m_SelectionBlurVShader{};
        Core::Renderer::RHI::RHI_ShaderHandle m_SelectionCompositeShader{};

        Core::Renderer::RHI::RHI_TextureHandle m_SelectionMask{};
        Core::Renderer::RHI::RHI_TextureHandle m_SelectionBlurTemp{};
        Core::Renderer::RHI::RHI_TextureHandle m_SelectionBlurred{};

        std::vector<Core::Renderer::RHI::InstanceGPU> m_SelectionInstances;
        std::vector<Core::Renderer::SceneInstanceBatch> m_SelectionBatches;
    };

} // namespace Nova::Editor

#endif // NOVA_EDITOR_EDITORRENDEREXTENSION_H
