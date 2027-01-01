struct PSIn {
    float4 pos : SV_Position;
    nointerpolation uint v_Color;
    float2 pointCoord : SV_PointCoord;
};

[shader("fragment")]
float4 main(PSIn input) : SV_Target {
    float2 pc = input.pointCoord * 2.0 - 1.0;
    if (dot(pc, pc) > 1.0)
        discard;

    float r = float((input.v_Color) & 0xFFu) / 255.0;
    float g = float((input.v_Color >> 8) & 0xFFu) / 255.0;
    float b = float((input.v_Color >> 16) & 0xFFu) / 255.0;
    float a = float((input.v_Color >> 24) & 0xFFu) / 255.0;
    return float4(r, g, b, a);
}