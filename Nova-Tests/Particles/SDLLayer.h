#ifndef SDLLAYER_H
#define SDLLAYER_H

#include <vector>

#include <SDL3/SDL.h>

#include "Core/Layer.h"
#include "Events/Event.h"
#include "Events/InputEvents.h"
#include "Particle.h"
#include "Quadtree.h"

class SDLLayer : public Nova::Core::Layer {
public:
    explicit SDLLayer();
    ~SDLLayer() override = default;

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

    void SyncParticleCount();
    void RegenerateParticles();
    void RefreshQuadtreeDebug(float boundsW, float boundsH, bool treeAlreadyBuilt);
    void RenderParticle(const Particle& particle) const;
    void RenderQuadtree() const;

    SDL_Renderer* m_Renderer = nullptr;
    std::vector<Particle> m_Particles;
    Quadtree m_Quadtree;
    std::vector<QuadBounds> m_QuadtreeDebugBounds;

    int m_ParticleCount = 80;
    float m_GravityY = 980.0f;
    bool m_CollisionsEnabled = false;
    int m_CollisionIterations = 4;

    bool m_UseQuadtree = false;
    bool m_ShowQuadtree = false;
    int m_QuadtreeCapacity = 4;
    int m_QuadtreeMaxDepth = 8;
};

#endif // SDLLAYER_H