#ifndef PARTICLE_H
#define PARTICLE_H

#include <cstdint>
#include <vector>

#include <glm/glm.hpp>

class Quadtree;

/** Optional broad-phase; leave `quadtree` null for brute-force O(n²). */
struct ParticleCollisionSettings {
    int iterations = 4;
    Quadtree* quadtree = nullptr;
    float boundsWidth = 0.0f;
    float boundsHeight = 0.0f;
    int capacity = 4;
    int maxDepth = 8;
};

/** CPU particle — physics only (no renderer dependency). */
struct Particle {
    void Update(float dt, float boundsWidth, float boundsHeight);
    void EnforceBounds(float boundsWidth, float boundsHeight);

    /** Mass scales with radius squared (disk area). */
    static std::vector<Particle> GenerateRandom(std::size_t count, float width, float height);

    static void BuildQuadtree(Quadtree& tree,
                              const std::vector<Particle>& particles,
                              float boundsWidth,
                              float boundsHeight,
                              int capacity,
                              int maxDepth);

    static void ResolveCollisions(std::vector<Particle>& particles, const ParticleCollisionSettings& settings = {});

    glm::vec2 m_Position{0.0f};
    glm::vec2 m_PreviousPosition{0.0f};
    glm::vec2 m_Velocity{0.0f};
    glm::vec2 m_Acceleration{0.0f};

    float m_Radius = 1.0f;
    float m_Mass = 1.0f;

    std::uint8_t m_Red = 255;
    std::uint8_t m_Green = 255;
    std::uint8_t m_Blue = 255;
};

#endif // PARTICLE_H