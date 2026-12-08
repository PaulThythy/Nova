#include "SDLLayer.h"

#include <algorithm>
#include <cmath>
#include <iterator>

#include <SDL3/SDL.h>

#include "Core/Application.h"
#include "Core/GraphicsAPI.h"
#include "Core/Log.h"
#include "VulkanLayer.h"

#include "imgui.h"

SDLLayer::SDLLayer() : Layer("SDLLayer") {}

void SDLLayer::OnAttach() {
    NOVA_LOG_INFO("SDLLayer attached");

    auto& app = Nova::Core::Application::Get();
    auto& window = app.GetWindow();

    const auto graphicsAPI = Nova::Core::GraphicsAPI::SDLRenderer;

    if (window.GetGraphicsAPI() != graphicsAPI) {
        if (!window.SetGraphicsAPI(graphicsAPI)) {
            NOVA_LOG_ERROR("SDLLayer: failed to set GraphicsAPI::SDLRenderer");
            return;
        }
    }

    app.GetImGuiLayer().SetImGuiBackend(graphicsAPI);

    m_Renderer = window.GetSDLRenderer();
    if (!m_Renderer) {
        NOVA_LOG_ERROR("SDLLayer: SDL_Renderer* is null after SetGraphicsAPI");
        return;
    }
    NOVA_LOG_INFO("SDLLayer: SDL_Renderer ready");

    SyncParticleCount();
    NOVA_LOG_INFO("SDLLayer: particles spawned");
}

void SDLLayer::OnDetach() {
    NOVA_LOG_INFO("SDLLayer detached");

    Nova::Core::Application::Get().GetImGuiLayer().DestroyImGuiBackend(
        Nova::Core::GraphicsAPI::SDLRenderer);

    m_Particles.clear();
    m_QuadtreeDebugBounds.clear();
    m_Renderer = nullptr;
}

void SDLLayer::SyncParticleCount() {
    const std::size_t target = static_cast<std::size_t>(std::max(0, m_ParticleCount));

    if (m_Particles.size() == target)
        return;

    if (m_Particles.size() > target) {
        m_Particles.resize(target);
        return;
    }

    int width = 0;
    int height = 0;
    Nova::Core::Application::Get().GetWindow().GetWindowSize(width, height);

    auto extra = Particle::GenerateRandom(target - m_Particles.size(),
                                          static_cast<float>(width),
                                          static_cast<float>(height));
    m_Particles.insert(m_Particles.end(),
                       std::make_move_iterator(extra.begin()),
                       std::make_move_iterator(extra.end()));
}

void SDLLayer::RegenerateParticles() {
    m_Particles.clear();
    SyncParticleCount();
}

void SDLLayer::RefreshQuadtreeDebug(float boundsW, float boundsH, bool treeAlreadyBuilt) {
    if (!m_ShowQuadtree) {
        m_QuadtreeDebugBounds.clear();
        return;
    }

    if (!treeAlreadyBuilt) {
        Particle::BuildQuadtree(m_Quadtree,
                                m_Particles,
                                boundsW,
                                boundsH,
                                m_QuadtreeCapacity,
                                m_QuadtreeMaxDepth);
    }
    m_Quadtree.CollectBounds(m_QuadtreeDebugBounds);
}

void SDLLayer::RenderParticle(const Particle& particle) const {
    if (!m_Renderer)
        return;

    SDL_SetRenderDrawColor(m_Renderer, particle.m_Red, particle.m_Green, particle.m_Blue, 255);

    const float r2 = particle.m_Radius * particle.m_Radius;
    const int minX = static_cast<int>(std::floor(particle.m_Position.x - particle.m_Radius));
    const int maxX = static_cast<int>(std::ceil(particle.m_Position.x + particle.m_Radius));
    const int minY = static_cast<int>(std::floor(particle.m_Position.y - particle.m_Radius));
    const int maxY = static_cast<int>(std::ceil(particle.m_Position.y + particle.m_Radius));

    for (int y = minY; y <= maxY; ++y) {
        for (int x = minX; x <= maxX; ++x) {
            const float dx = static_cast<float>(x) + 0.5f - particle.m_Position.x;
            const float dy = static_cast<float>(y) + 0.5f - particle.m_Position.y;
            if (dx * dx + dy * dy <= r2)
                SDL_RenderPoint(m_Renderer, static_cast<float>(x), static_cast<float>(y));
        }
    }
}

void SDLLayer::RenderQuadtree() const {
    if (!m_Renderer || m_QuadtreeDebugBounds.empty())
        return;

    SDL_SetRenderDrawColor(m_Renderer, 80, 200, 255, 255);
    for (const QuadBounds& b : m_QuadtreeDebugBounds) {
        const SDL_FRect rect{b.x, b.y, b.w, b.h};
        SDL_RenderRect(m_Renderer, &rect);
    }
}

void SDLLayer::OnUpdate(float dt) {
    SyncParticleCount();

    if (m_Particles.empty()) {
        m_QuadtreeDebugBounds.clear();
        return;
    }

    int width = 0;
    int height = 0;
    Nova::Core::Application::Get().GetWindow().GetWindowSize(width, height);
    const float boundsW = static_cast<float>(width);
    const float boundsH = static_cast<float>(height);
    const glm::vec2 gravity{0.0f, m_GravityY};

    for (Particle& p : m_Particles) {
        p.m_Acceleration = gravity;
        p.Update(dt, boundsW, boundsH);
    }

    bool quadtreeBuilt = false;
    if (m_CollisionsEnabled) {
        ParticleCollisionSettings settings;
        settings.iterations = std::max(1, m_CollisionIterations);
        if (m_UseQuadtree) {
            settings.quadtree = &m_Quadtree;
            settings.boundsWidth = boundsW;
            settings.boundsHeight = boundsH;
            settings.capacity = m_QuadtreeCapacity;
            settings.maxDepth = m_QuadtreeMaxDepth;
            quadtreeBuilt = true;
        }
        Particle::ResolveCollisions(m_Particles, settings);

        for (Particle& p : m_Particles)
            p.EnforceBounds(boundsW, boundsH);
    }

    RefreshQuadtreeDebug(boundsW, boundsH, quadtreeBuilt);
}

void SDLLayer::OnBegin() {}

void SDLLayer::OnRender() {
    if (!m_Renderer)
        return;

    if (m_ShowQuadtree)
        RenderQuadtree();

    for (const Particle& p : m_Particles)
        RenderParticle(p);
}

void SDLLayer::OnEnd() {}

void SDLLayer::OnImGuiRender() {
    ImGui::Begin("SDLLayer");
    ImGui::Text("Graphics API: SDLRenderer");

    const float fps = ImGui::GetIO().Framerate;
    ImGui::Text("%.1f FPS (%.3f ms)", fps, fps > 0.0f ? 1000.0f / fps : 0.0f);
    ImGui::Text("Active particles: %zu", m_Particles.size());

    ImGui::SliderInt("Particle count", &m_ParticleCount, 0, 1000);
    ImGui::SliderFloat("Gravity Y", &m_GravityY, -1000.0f, 1000.0f, "%.0f px/s²");
    ImGui::Checkbox("Particle collisions", &m_CollisionsEnabled);
    if (m_CollisionsEnabled)
        ImGui::SliderInt("Collision iterations", &m_CollisionIterations, 1, 16);

    ImGui::Separator();
    ImGui::Checkbox("Use quadtree", &m_UseQuadtree);
    if (m_UseQuadtree) {
        ImGui::SliderInt("Max per leaf", &m_QuadtreeCapacity, 1, 32);
        ImGui::SliderInt("Max depth", &m_QuadtreeMaxDepth, 0, 12);
    }
    ImGui::Checkbox("Show quadtree", &m_ShowQuadtree);
    if (m_ShowQuadtree)
        ImGui::Text("Debug cells: %zu", m_QuadtreeDebugBounds.size());

    if (ImGui::Button("Regenerate"))
        RegenerateParticles();

    ImGui::Text("Press SPACE to transition to VulkanLayer");
    ImGui::End();
}

void SDLLayer::OnEvent(Nova::Core::Events::Event& e) {
    Nova::Core::Events::EventDispatcher dispatcher(e);
    dispatcher.Dispatch<Nova::Core::Events::KeyPressedEvent>([this](Nova::Core::Events::KeyPressedEvent& ev) {
        return OnKeyPressed(ev);
    });
}

bool SDLLayer::OnKeyPressed(Nova::Core::Events::KeyPressedEvent& e) {
    if (e.IsRepeat())
        return false;

    if (e.GetKeyCode() == SDLK_SPACE) {
        Nova::Core::Application::Get().GetLayerStack().QueueLayerTransition<VulkanLayer>(this);
        NOVA_LOG_INFO("SDLLayer: transition to VulkanLayer requested");
        return true;
    }

    return false;
}