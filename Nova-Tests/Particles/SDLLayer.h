#ifndef SDLLAYER_H
#define SDLLAYER_H

#include <vector>

#include <SDL3/SDL.h>

#include "Core/Layer.h"
#include "Events/Event.h"
#include "Events/InputEvents.h"
#include "Particle.h"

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
    void RegenerateParticles();

    SDL_Renderer* m_Renderer = nullptr;
    std::vector<Particle> m_Particles;

    int m_ParticleCount = 80;
    float m_GravityY = 980.0f; // px/s², positive = downward
};

#endif // SDLLAYER_H