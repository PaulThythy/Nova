#include "ParticlesCommon.slang"

[[vk::push_constant]]
ConstantBuffer<ParticleSimParams> simParams;

struct ParticlesComputeBlock {
    RWStructuredBuffer<ParticleGPU> particles;
};

ParameterBlock<ParticlesComputeBlock> particles;

static const float kEpsilon = 1e-6;
static const float kRestitution = 0.9;

void EnforceBounds(inout ParticleGPU p, float boundsW, float boundsH) {
    if (p.m_Position.x - p.m_Radius < 0.0) {
        p.m_Position.x = p.m_Radius;
        p.m_PreviousPosition.x = p.m_Position.x + (p.m_Position.x - p.m_PreviousPosition.x);
    } else if (p.m_Position.x + p.m_Radius > boundsW) {
        p.m_Position.x = boundsW - p.m_Radius;
        p.m_PreviousPosition.x = p.m_Position.x + (p.m_Position.x - p.m_PreviousPosition.x);
    }

    if (p.m_Position.y - p.m_Radius < 0.0) {
        p.m_Position.y = p.m_Radius;
        p.m_PreviousPosition.y = p.m_Position.y + (p.m_Position.y - p.m_PreviousPosition.y);
    } else if (p.m_Position.y + p.m_Radius > boundsH) {
        p.m_Position.y = boundsH - p.m_Radius;
        p.m_PreviousPosition.y = p.m_Position.y + (p.m_Position.y - p.m_PreviousPosition.y);
    }
}

void Integrate(inout ParticleGPU p, float dt, float gravityY, float boundsW, float boundsH) {
    float2 accel = float2(0.0, gravityY);
    float2 current = p.m_Position;
    p.m_Position = p.m_Position * 2.0 - p.m_PreviousPosition + accel * (dt * dt);
    p.m_PreviousPosition = current;
    EnforceBounds(p, boundsW, boundsH);
    if (dt > 0.0)
        p.m_Velocity = (p.m_Position - p.m_PreviousPosition) / dt;
}

void ResolveAgainst(inout ParticleGPU a, ParticleGPU b) {
    float2 delta = b.m_Position - a.m_Position;
    float distSq = dot(delta, delta);
    float minDist = a.m_Radius + b.m_Radius;
    if (distSq >= minDist * minDist)
        return;

    float dist = 0.0;
    float2 normal = float2(1.0, 0.0);
    if (distSq > kEpsilon) {
        dist = sqrt(distSq);
        normal = delta / dist;
    }
    float penetration = minDist - dist;

    float invMassA = (a.m_Mass > kEpsilon) ? (1.0 / a.m_Mass) : 0.0;
    float invMassB = (b.m_Mass > kEpsilon) ? (1.0 / b.m_Mass) : 0.0;
    float invMassSum = invMassA + invMassB;
    if (invMassSum <= kEpsilon)
        return;

    float2 velA = a.m_Position - a.m_PreviousPosition;
    float2 velB = b.m_Position - b.m_PreviousPosition;

    float2 correction = normal * (penetration / invMassSum);
    float2 corrA = correction * invMassA;
    a.m_Position -= corrA;
    a.m_PreviousPosition -= corrA;

    float velAlongNormal = dot(velB - velA, normal);
    if (velAlongNormal > 0.0)
        return;

    float impulseScalar = -(1.0 + kRestitution) * velAlongNormal / invMassSum;
    float2 impulse = normal * impulseScalar;
    velA -= impulse * invMassA;
    a.m_PreviousPosition = a.m_Position - velA;
}

[shader("compute")]
[numthreads(64, 1, 1)]
void main(uint3 dtid : SV_DispatchThreadID) {
    ParticleSimParams sp = simParams;
    uint i = dtid.x;
    if (i >= (uint)sp.m_ParticleCount)
        return;

    ParticleGPU p = particles.particles[i];
    Integrate(p, sp.m_DeltaTime, sp.m_GravityY, sp.m_BoundsWidth, sp.m_BoundsHeight);
    particles.particles[i] = p;

    if (sp.m_CollisionsEnabled != 0) {
        int iters = max(sp.m_Iterations, 1);
        for (int iter = 0; iter < iters; ++iter) {
            p = particles.particles[i];
            for (uint j = 0; j < (uint)sp.m_ParticleCount; ++j) {
                if (j == i)
                    continue;
                ResolveAgainst(p, particles.particles[j]);
            }
            EnforceBounds(p, sp.m_BoundsWidth, sp.m_BoundsHeight);
            particles.particles[i] = p;
        }
    }
}