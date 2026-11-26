#include "SDLLayer.h"

#include <algorithm>
#include <iterator>

#include <SDL3/SDL.h>

#include "Core/Application.h"
#include "Core/GraphicsAPI.h"
#include "Core/Log.h"
//#include "VulkanLayer.h"

#include "imgui.h"

SDLLayer::SDLLayer() : Layer("SDLLayer") {}

void SDLLayer::OnAttach() {
    NV_LOG_INFO("SDLLayer attached");

    auto& app = Nova::Core::Application::Get();
    auto& window = app.GetWindow();

    const auto graphicsAPI = Nova::Core::GraphicsAPI::SDLRenderer;

    if (window.GetGraphicsAPI() != graphicsAPI) {
        if (!window.SetGraphicsAPI(graphicsAPI)) {
            NV_LOG_ERROR("SDLLayer: failed to set GraphicsAPI::SDLRenderer");
            return;
        }
    }

    app.GetImGuiLayer().SetImGuiBackend(graphicsAPI);

    m_Renderer = window.GetSDLRenderer();
    if (!m_Renderer) {
        NV_LOG_ERROR("SDLLayer: SDL_Renderer* is null after SetGraphicsAPI");
        return;
    }
    NV_LOG_INFO("SDLLayer: SDL_Renderer ready");

    RegenerateParticles();
    NV_LOG_INFO("SDLLayer: particles spawned");
}

void SDLLayer::OnDetach() {
    NV_LOG_INFO("SDLLayer detached");

    Nova::Core::Application::Get().GetImGuiLayer().DestroyImGuiBackend(Nova::Core::GraphicsAPI::SDLRenderer);

    m_Particles.clear();
    m_QuadtreeDebugBounds.clear();
    m_Renderer = nullptr;
}

void SDLLayer::RegenerateParticles() {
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

void SDLLayer::RebuildQuadtree(float boundsW, float boundsH) {
    m_Quadtree.Reset(QuadBounds{0.0f, 0.0f, boundsW, boundsH},
                     m_QuadtreeCapacity,
                     m_QuadtreeMaxDepth);
    for (std::size_t i = 0; i < m_Particles.size(); ++i)
        m_Quadtree.Insert(i, m_Particles[i].m_Position);
    m_Quadtree.CollectBounds(m_QuadtreeDebugBounds);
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
    RegenerateParticles();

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

    if (m_CollisionsEnabled) {
        if (m_UseQuadtree) {
            Particle::ResolveCollisions(m_Particles,
                                        m_Quadtree,
                                        boundsW,
                                        boundsH,
                                        m_QuadtreeCapacity,
                                        m_QuadtreeMaxDepth);
            if (m_ShowQuadtree)
                m_Quadtree.CollectBounds(m_QuadtreeDebugBounds);
            else
                m_QuadtreeDebugBounds.clear();
        } else {
            Particle::ResolveCollisions(m_Particles);
            if (m_ShowQuadtree)
                RebuildQuadtree(boundsW, boundsH);
            else
                m_QuadtreeDebugBounds.clear();
        }

        for (Particle& p : m_Particles)
            p.EnforceBounds(boundsW, boundsH);
    } else if (m_ShowQuadtree) {
        RebuildQuadtree(boundsW, boundsH);
    } else {
        m_QuadtreeDebugBounds.clear();
    }
}

void SDLLayer::OnBegin() {}

void SDLLayer::OnRender() {
    if (!m_Renderer)
        return;

    if (m_ShowQuadtree)
        RenderQuadtree();

    for (const Particle& p : m_Particles)
        p.Render(m_Renderer);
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

    ImGui::Separator();
    ImGui::Checkbox("Use quadtree", &m_UseQuadtree);
    if (m_UseQuadtree) {
        ImGui::SliderInt("Max per leaf", &m_QuadtreeCapacity, 1, 32);
        ImGui::SliderInt("Max depth", &m_QuadtreeMaxDepth, 0, 12);
    }
    ImGui::Checkbox("Show quadtree", &m_ShowQuadtree);
    if (m_ShowQuadtree)
        ImGui::Text("Debug cells: %zu", m_QuadtreeDebugBounds.size());

    if (ImGui::Button("Regenerate")) {
        m_Particles.clear();
        RegenerateParticles();
    }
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

    /*if (e.GetKeyCode() == SDLK_SPACE) {
        Nova::Core::Application::Get().GetLayerStack().QueueLayerTransition<VulkanLayer>(this);
        NV_LOG_INFO("SDLLayer: transition to VulkanLayer requested");
        return true;
    }*/

    return false;
}