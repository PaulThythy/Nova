// Shared GPU types for the Particles test (keep in sync with ParticleGPU.h).

struct ParticleGPU {
    float2 m_Position;
    float2 m_PreviousPosition;
    float2 m_Velocity;
    float m_Radius;
    float m_Mass;
    uint m_Color; // RGBA8 packed
    uint m_Pad;
};

struct ParticleSimParams {
    float m_DeltaTime;
    float m_GravityY;
    float m_BoundsWidth;
    float m_BoundsHeight;
    int m_ParticleCount;
    int m_CollisionsEnabled;
    int m_Iterations;
    int m_Pad;
};