#ifndef VULKANLAYER_H
#define VULKANLAYER_H

#include <memory>
#include <vector>

#include "Core/Layer.h"
#include "Events/Event.h"
#include "Events/InputEvents.h"
#include "Particle.h"
#include "ParticleGPU.h"
#include "Renderer/RHI/RHI_Mesh.h"
#include "Renderer/RHI/RHI_RenderGraphTypes.h"
#include "Renderer/RHI/RHI_Renderer.h"

class VulkanLayer : public Nova::Core::Layer {
public:
    explicit VulkanLayer();
    ~VulkanLayer() override = default;

    void OnAttach() override;
    void OnDetach() override;
    void OnUpdate(float dt) override;
    void OnBegin() override;
    void OnRender() override;
    void OnEnd() override;
    void OnImGuiRender() override;
    void OnEvent(Nova::Core::Events::Event& e) override;

private:
    bool OnKeyPressed(Nova::Core::Events::KeyPressedEvent& e);

    bool CreateRendererAndGraph(uint32_t width, uint32_t height);
    void SyncParticleCount();
    void RegenerateParticles();
    void EnsureParticleBuffers();
    void UploadParticles();
    void CommitParticleDescriptors();
    ParticleSimParams MakeSimParams(float dt, float boundsW, float boundsH) const;

    std::unique_ptr<Nova::Core::Renderer::RHI::IRenderer> m_Renderer;
    Nova::Core::Renderer::RHI::RHI_ShaderHandle m_ComputeShader{};
    Nova::Core::Renderer::RHI::RHI_ShaderHandle m_DrawShader{};
    std::shared_ptr<Nova::Core::Renderer::RHI::RHI_Mesh> m_PointMesh;

    Nova::Core::Renderer::RHI::RHI_GpuBufferHandle m_ParticlesBuffer{};

    std::vector<Particle> m_Particles;
    std::vector<ParticleGPU> m_GpuParticles;

    int m_ParticleCount = 80;
    float m_GravityY = 980.0f;
    bool m_CollisionsEnabled = false;
    int m_CollisionIterations = 4;

    float m_DeltaTime = 0.0f;
    float m_BoundsWidth = 1500.0f;
    float m_BoundsHeight = 900.0f;
    bool m_ParticlesDirty = true;
    bool m_DescriptorsDirty = true;
};

#endif // VULKANLAYER_H