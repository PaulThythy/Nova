#include "Particle.h"
#include "Quadtree.h"

#include <cmath>
#include <random>

namespace {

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
        prev = pos + (pos - prev);
    } else if (pos + radius > maxBound) {
        pos = maxBound - radius;
        prev = pos + (pos - prev);
    }
}

void ResolvePair(Particle& a, Particle& b) {
    constexpr float kEpsilon = 1e-6f;
    constexpr float kRestitution = 0.9f;

    glm::vec2 delta = b.m_Position - a.m_Position;
    const float distSq = glm::dot(delta, delta);
    const float minDist = a.m_Radius + b.m_Radius;
    if (distSq >= minDist * minDist)
        return;

    float dist = 0.0f;
    glm::vec2 normal{1.0f, 0.0f};
    if (distSq > kEpsilon) {
        dist = std::sqrt(distSq);
        normal = delta / dist;
    }
    const float penetration = minDist - dist;

    const float invMassA = (a.m_Mass > kEpsilon) ? (1.0f / a.m_Mass) : 0.0f;
    const float invMassB = (b.m_Mass > kEpsilon) ? (1.0f / b.m_Mass) : 0.0f;
    const float invMassSum = invMassA + invMassB;
    if (invMassSum <= kEpsilon)
        return;

    glm::vec2 velA = a.m_Position - a.m_PreviousPosition;
    glm::vec2 velB = b.m_Position - b.m_PreviousPosition;

    const glm::vec2 correction = normal * (penetration / invMassSum);
    const glm::vec2 corrA = correction * invMassA;
    const glm::vec2 corrB = correction * invMassB;
    a.m_Position -= corrA;
    b.m_Position += corrB;
    a.m_PreviousPosition -= corrA;
    b.m_PreviousPosition += corrB;

    const float velAlongNormal = glm::dot(velB - velA, normal);
    if (velAlongNormal > 0.0f)
        return;

    const float impulseScalar = -(1.0f + kRestitution) * velAlongNormal / invMassSum;
    const glm::vec2 impulse = normal * impulseScalar;
    velA -= impulse * invMassA;
    velB += impulse * invMassB;
    a.m_PreviousPosition = a.m_Position - velA;
    b.m_PreviousPosition = b.m_Position - velB;
}

float MaxRadius(const std::vector<Particle>& particles) {
    float maxR = 0.0f;
    for (const Particle& p : particles)
        maxR = std::max(maxR, p.m_Radius);
    return maxR;
}

void BuildQuadtree(Quadtree& tree,
                   const std::vector<Particle>& particles,
                   float boundsWidth,
                   float boundsHeight,
                   int capacity,
                   int maxDepth) {
    tree.Reset(QuadBounds{0.0f, 0.0f, boundsWidth, boundsHeight}, capacity, maxDepth);
    for (std::size_t i = 0; i < particles.size(); ++i)
        tree.Insert(i, particles[i].m_Position);
}

} // namespace

void Particle::EnforceBounds(float boundsWidth, float boundsHeight) {
    BounceAxis(m_Position.x, m_PreviousPosition.x, m_Radius, 0.0f, boundsWidth);
    BounceAxis(m_Position.y, m_PreviousPosition.y, m_Radius, 0.0f, boundsHeight);
}

void Particle::Update(float dt, float boundsWidth, float boundsHeight) {
    if (dt <= 0.0f)
        return;

    const glm::vec2 current = m_Position;
    m_Position = m_Position * 2.0f - m_PreviousPosition + m_Acceleration * (dt * dt);
    m_PreviousPosition = current;

    EnforceBounds(boundsWidth, boundsHeight);
    m_Velocity = (m_Position - m_PreviousPosition) / dt;
}

void Particle::ResolveCollisions(std::vector<Particle>& particles, int iterations) {
    for (int iter = 0; iter < iterations; ++iter) {
        for (std::size_t i = 0; i < particles.size(); ++i) {
            for (std::size_t j = i + 1; j < particles.size(); ++j)
                ResolvePair(particles[i], particles[j]);
        }
    }
}

void Particle::ResolveCollisions(std::vector<Particle>& particles,
                                 Quadtree& tree,
                                 float boundsWidth,
                                 float boundsHeight,
                                 int capacity,
                                 int maxDepth,
                                 int iterations) {
    std::vector<std::size_t> candidates;
    candidates.reserve(64);

    for (int iter = 0; iter < iterations; ++iter) {
        BuildQuadtree(tree, particles, boundsWidth, boundsHeight, capacity, maxDepth);
        const float maxR = MaxRadius(particles);

        for (std::size_t i = 0; i < particles.size(); ++i) {
            Particle& a = particles[i];
            tree.Query(a.m_Position, a.m_Radius + maxR, candidates);
            for (std::size_t j : candidates) {
                if (j <= i)
                    continue;
                ResolvePair(a, particles[j]);
            }
        }
    }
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
    constexpr float kMassDensity = 1.0f;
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
