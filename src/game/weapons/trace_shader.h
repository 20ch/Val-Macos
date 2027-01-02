#pragma once

// A square in the middle of the screen, for the reticles. What each register carries: 0 nothing, 1 ones, 2 the place in the image,
// 3 to 5 the turn of a flat surface that looks at the eye, 6 the place on the screen.
static const char kTraceShader[] = R"(
cbuffer C : register(b13) { float4 size; uint4 fields[4]; };
struct S {
    float4 r0 : R0; float4 r1 : R1; float4 r2 : R2; float4 r3 : R3; float4 r4 : R4; float4 r5 : R5; float4 r6 : R6; float4 r7 : R7;
    float4 r8 : R8; float4 r9 : R9; float4 r10 : R10; float4 r11 : R11; float4 r12 : R12; float4 r13 : R13; float4 r14 : R14; float4 r15 : R15;
    float4 pos : SV_POSITION;
};
S vs(uint i : SV_VertexID) {
    float2 uv = float2(i & 1, i >> 1);
    float4 p = float4((uv.x * 2 - 1) * size.x, (1 - uv.y * 2) * size.y, 1, 1);
    float4 of[7] = {float4(0, 0, 0, 0), float4(1, 1, 1, 1), float4(uv, uv), float4(0, 0, 0, 1), float4(1, 0, 0, 0), float4(0, 0, 1, 1), p};
    S o;
    o.r0 = of[fields[0].x]; o.r1 = of[fields[0].y]; o.r2 = of[fields[0].z]; o.r3 = of[fields[0].w];
    o.r4 = of[fields[1].x]; o.r5 = of[fields[1].y]; o.r6 = of[fields[1].z]; o.r7 = of[fields[1].w];
    o.r8 = of[fields[2].x]; o.r9 = of[fields[2].y]; o.r10 = of[fields[2].z]; o.r11 = of[fields[2].w];
    o.r12 = of[fields[3].x]; o.r13 = of[fields[3].y]; o.r14 = of[fields[3].z]; o.r15 = of[fields[3].w];
    o.pos = p;
    return o;
}
)";
