#include "NovaUniforms.slang"
#include "ParticlesCommon.slang"

// Read-only in the vertex stage (NonWritable) — avoids vertexPipelineStoresAndAtomics.
struct ParticlesDrawBlock {
    StructuredBuffer<ParticleGPU> particles;
};

ParameterBlock<ParticlesDrawBlock> particles;

struct VSIn {
    float3 a_Position;
    float3 a_Normal;
    float2 a_TexCoord;
};

struct VSOut {
    float4 pos : SV_Position;
    nointerpolation uint v_Color;
    float pointSize : SV_PointSize;
};

[shader("vertex")]
VSOut main(VSIn input, uint instanceIndex : SV_VulkanInstanceID) {
    VSOut o;
    ParticleGPU p = particles.particles[instanceIndex];

    float2 ndc = p.m_Position / frame.m_Resolution.xy * 2.0 - 1.0;
    o.pos = float4(ndc, 0.0, 1.0);
    o.v_Color = p.m_Color;
    // Diameter in pixels (largePoints must be enabled on the device).
    o.pointSize = max(p.m_Radius * 2.0, 1.0);
    return o;
}