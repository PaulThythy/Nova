#ifndef PARTICLE_GPU_H
#define PARTICLE_GPU_H

#include <cstdint>

#include <glm/glm.hpp>

/** GPU mirror of a particle — must stay in sync with ParticlesCommon.slang. */
struct ParticleGPU {
    glm::vec2 m_Position{0.0f};
    glm::vec2 m_PreviousPosition{0.0f};
    glm::vec2 m_Velocity{0.0f};
    float m_Radius = 1.0f;
    float m_Mass = 1.0f;
    std::uint32_t m_Color = 0xFFFFFFFFu; // RGBA8 packed
    std::uint32_t m_Pad = 0;
};

static_assert(sizeof(ParticleGPU) == 40, "ParticleGPU size must match Slang ParticlesCommon.slang");

/** Per-frame simulation constants — must stay in sync with ParticlesCommon.slang. */
struct ParticleSimParams {
    float m_DeltaTime = 0.0f;
    float m_GravityY = 980.0f;
    float m_BoundsWidth = 1.0f;
    float m_BoundsHeight = 1.0f;
    int m_ParticleCount = 0;
    int m_CollisionsEnabled = 0;
    int m_Iterations = 4;
    int m_Pad = 0;
};

static_assert(sizeof(ParticleSimParams) == 32, "ParticleSimParams size must match Slang ParticlesCommon.slang");

inline std::uint32_t PackColorRGBA8(std::uint8_t r, std::uint8_t g, std::uint8_t b, std::uint8_t a = 255) {
    return (static_cast<std::uint32_t>(r))
         | (static_cast<std::uint32_t>(g) << 8)
         | (static_cast<std::uint32_t>(b) << 16)
         | (static_cast<std::uint32_t>(a) << 24);
}

#endif // PARTICLE_GPU_H