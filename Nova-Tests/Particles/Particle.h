#ifndef PARTICLE_H
#define PARTICLE_H

#include <vector>

#include <glm/glm.hpp>
#include <SDL3/SDL.h>

struct Particle {
public:
    Particle() = default;
    ~Particle() = default;

    void Render(SDL_Renderer* renderer) const;
    void Update(float dt, float boundsWidth, float boundsHeight);

    /** Generates random particles inside [0, width] x [0, height].
     *  Mass scales with radius squared (disk area). */
    static std::vector<Particle> GenerateRandom(std::size_t count, float width, float height);

    glm::vec2 m_Position{0.0f};
    glm::vec2 m_PreviousPosition{0.0f};
    glm::vec2 m_Velocity{0.0f};
    glm::vec2 m_Acceleration{0.0f};

    float m_Radius = 1.0f;
    float m_Mass = 1.0f;

    int m_Red = 255;
    int m_Green = 255;
    int m_Blue = 255;

    //float m_LifeTime;
    //float m_LifeTimeRemaining;
    //bool m_IsActive;
};

#endif // PARTICLE_H