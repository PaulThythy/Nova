#ifndef PARTICLE_H
#define PARTICLE_H

#include <vector>

#include <glm/glm.hpp>
#include <SDL3/SDL.h>

class Quadtree;

struct Particle {
public:
    Particle() = default;
    ~Particle() = default;

    void Render(SDL_Renderer* renderer) const;
    void Update(float dt, float boundsWidth, float boundsHeight);
    void EnforceBounds(float boundsWidth, float boundsHeight);

    /** Generates random particles inside [0, width] x [0, height].
     *  Mass scales with radius squared (disk area). */
    static std::vector<Particle> GenerateRandom(std::size_t count, float width, float height);

    /** Brute-force O(n²) circle collisions. */
    static void ResolveCollisions(std::vector<Particle>& particles, int iterations = 4);

    /**
     * Broad-phase via quadtree, then same narrow-phase resolve.
     * `tree` is cleared/rebuilt each iteration; left populated after the last one (debug draw).
     */
    static void ResolveCollisions(std::vector<Particle>& particles,
                                  Quadtree& tree,
                                  float boundsWidth,
                                  float boundsHeight,
                                  int capacity,
                                  int maxDepth,
                                  int iterations = 4);

    glm::vec2 m_Position{0.0f};
    glm::vec2 m_PreviousPosition{0.0f};
    glm::vec2 m_Velocity{0.0f};
    glm::vec2 m_Acceleration{0.0f};

    float m_Radius = 1.0f;
    float m_Mass = 1.0f;

    int m_Red = 255;
    int m_Green = 255;
    int m_Blue = 255;
};

#endif // PARTICLE_H