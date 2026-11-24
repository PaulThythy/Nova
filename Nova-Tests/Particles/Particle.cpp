#include "Particle.h"

#include <cmath>
#include <random>

std::mt19937& Rng() {
    static std::mt19937 engine{std::random_device{}()};
    return engine;
}

float RandFloat(float min, float max) {
    std::uniform_real_distribution<float> dist(min, max);
    return dist(Rng());
}

int RandInt(int min, int max) {
    std::uniform_int_distribution<int> dist(min, max);
    return dist(Rng());
}

void BounceAxis(float& pos, float& prev, float radius, float minBound, float maxBound) {
    if (pos - radius < minBound) {
        pos = minBound + radius;
        prev = pos + (pos - prev); // reverse Verlet velocity
    } else if (pos + radius > maxBound) {
        pos = maxBound - radius;
        prev = pos + (pos - prev);
    }
}

void Particle::Update(float dt, float boundsWidth, float boundsHeight) {
    if (dt <= 0.0f)
        return;

    // Verlet: x_{n+1} = 2 x_n - x_{n-1} + a * dt^2
    const glm::vec2 current = m_Position;
    m_Position = m_Position * 2.0f - m_PreviousPosition + m_Acceleration * (dt * dt);
    m_PreviousPosition = current;

    BounceAxis(m_Position.x, m_PreviousPosition.x, m_Radius, 0.0f, boundsWidth);
    BounceAxis(m_Position.y, m_PreviousPosition.y, m_Radius, 0.0f, boundsHeight);

    m_Velocity = (m_Position - m_PreviousPosition) / dt;
}

void Particle::Render(SDL_Renderer* renderer) const {
    if (!renderer)
        return;

    SDL_SetRenderDrawColor(renderer,
                           static_cast<Uint8>(m_Red),
                           static_cast<Uint8>(m_Green),
                           static_cast<Uint8>(m_Blue),
                           255);

    const float r2 = m_Radius * m_Radius;
    const int minX = static_cast<int>(std::floor(m_Position.x - m_Radius));
    const int maxX = static_cast<int>(std::ceil(m_Position.x + m_Radius));
    const int minY = static_cast<int>(std::floor(m_Position.y - m_Radius));
    const int maxY = static_cast<int>(std::ceil(m_Position.y + m_Radius));

    for (int y = minY; y <= maxY; ++y) {
        for (int x = minX; x <= maxX; ++x) {
            const float dx = static_cast<float>(x) + 0.5f - m_Position.x;
            const float dy = static_cast<float>(y) + 0.5f - m_Position.y;
            if (dx * dx + dy * dy <= r2)
                SDL_RenderPoint(renderer, static_cast<float>(x), static_cast<float>(y));
        }
    }
}

std::vector<Particle> Particle::GenerateRandom(std::size_t count, float width, float height) {
    std::vector<Particle> particles;
    particles.reserve(count);

    constexpr float kAssumedDt = 1.0f / 60.0f;
    constexpr float kMinRadius = 4.0f;
    constexpr float kMaxRadius = 18.0f;
    constexpr float kMassDensity = 1.0f; // mass = density * π * r²
    constexpr float kPi = 3.14159265358979323846f;
    constexpr float kMaxSpeed = 280.0f;

    for (std::size_t i = 0; i < count; ++i) {
        Particle p;

        p.m_Radius = RandFloat(kMinRadius, kMaxRadius);
        p.m_Mass = kMassDensity * kPi * p.m_Radius * p.m_Radius;

        const float margin = p.m_Radius;
        p.m_Position = {
            RandFloat(margin, std::max(margin, width - margin)),
            RandFloat(margin, std::max(margin, height - margin))
        };

        p.m_Velocity = {
            RandFloat(-kMaxSpeed, kMaxSpeed),
            RandFloat(-kMaxSpeed, kMaxSpeed)
        };
        p.m_PreviousPosition = p.m_Position - p.m_Velocity * kAssumedDt;
        p.m_Acceleration = {0.0f, 0.0f};

        p.m_Red = RandInt(40, 255);
        p.m_Green = RandInt(40, 255);
        p.m_Blue = RandInt(40, 255);

        particles.push_back(p);
    }

    return particles;
}