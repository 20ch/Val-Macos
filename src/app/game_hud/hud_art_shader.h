#pragma once

// 1 numbers to picture, 2 portrait of an agent, 3 shield, 4 flames, 5 gradient, 6 blur, 7 cut letters,
// 8 the pieces that cut them, alone, 9 light. The math
// of 2 to 5 and 7 is that of the game's shaders: KillFeedCharacterPortrait, M_UI_Temp_FillableArmor, m_ui_killfeed_OnFire,
// KillFeedGradient, UI_Onfire and UI_ULTReady.
static const char* const kFx = R"(
cbuffer Material : register(b0) { float kind, full, time, spare; float4 a, b; };
struct Input { float4 pos : SV_POSITION; float4 col : COLOR0; float2 uv : TEXCOORD0; };
Texture2D t0 : register(t0); Texture2D t1 : register(t1); Texture2D t2 : register(t2); Texture2D t3 : register(t3);
SamplerState s0 : register(s0); SamplerState s1 : register(s1);
float3 shown(float3 c) { c = max(c, 0); return c <= .0031308 ? c * 12.92 : 1.055 * pow(c, 1 / 2.4) - .055; }
static const float PI = 3.14159265;
// high: times the second axis repeats
float sparks(float2 uv, float high) {
    float beat = round(sin(time * 4 * PI));
    float rows = round(abs(beat * .1 + sin(uv.y * high * .75 * 2.855993)));
    float thin = max(sin((uv.x * 2 + time + .2) * PI), 0) * round(sin((uv.y * high * 2 + .2) * 2.855993));
    rows *= min(abs(beat * .1 + sin((uv.x * 3 + time) * PI)), 1);
    float2 steps = floor((1 - uv.y) * float2(3, 4));
    float side = (1 - uv.x) * saturate(uv.x * 10), edge = 1 - saturate(uv.x * 8) * (1 - uv.x);
    float2 fades = side <= 0 ? 0 : pow(max(side, 1e-6), float2(steps.x * .666667 + .5, steps.y + .5));
    float a = side <= 0 ? 0 : round(thin * fades.x + .3), b = side <= 0 ? 0 : round(rows * fades.y + .3);
    float around = edge <= 0 ? 1 : 1 - edge * edge, around2 = edge <= 0 ? 1 : 1 - edge * edge * edge * edge;
    float wave = sin((uv.x + time) * PI), lines = sin(uv.y * high * 2.855993), low = beat * .05 - .3;
    float hole = round(around * max(wave + low, 0) * round(lines + low));
    float full = round(around2 * max(wave, 0) * round(lines));
    return saturate(saturate(saturate(a + b) + full) - hole);
}
float4 main(Input i) : SV_Target {
    float2 uv = i.uv;
    if (kind > 8.5) return float4(shown(pow(t0.Sample(s0, uv).rgb, 2.2) * a.rgb), 0);
    if (kind > 7.5) return float4(i.col.rgb, i.col.a * sparks(uv.yx, full));
    if (kind > 6.5) return float4(i.col.rgb, i.col.a * t0.Sample(s0, uv).a * sparks(uv * a.xy + a.zw, 1));
    if (kind < 1.5) { float4 t = t0.Sample(s0, uv); return float4(shown(t.rgb), t.a) * i.col; }
    if (kind < 2.5) {
        float4 t = t0.Sample(s0, uv);
        float behind = t0.Sample(s0, uv - float2(.04, 0)).a;
        return float4(lerp(shown(a.rgb), t.rgb, t.a), saturate(max(uv.x >= .4 ? t.a : 1, behind)) * i.col.a);
    }
    if (kind < 3.5) {
        float3 t = t0.Sample(s0, uv).rgb;
        float empty = ceil(saturate(1 - full - uv.y));
        float inside = (1 - t.r) * t.b;
        float alpha = saturate(saturate(inside - empty) * a.a + t.r * b.a);
        return float4(shown(a.rgb * inside + b.rgb * t.r), alpha * i.col.a);
    }
    if (kind < 4.5) {
        float noise = 1 - t1.Sample(s1, uv - float2(time, 0)).r;
        float2 c = uv + noise * .1 - .5;
        float d = min(length(c), .7);
        float round = saturate(sqrt(max(.49 - d * d, 0)) / .7);
        round = round <= 0 ? 0 : pow(round * .7, 2);
        float2 q = float2(uv.y, 1 - uv.x), n = floor(frac(time) * float2(16, 4)), m = floor(frac(time * 1.5) * float2(12, 3));
        float flames = t0.Sample(s1, (q + n) * .25).a, smoke = t2.Sample(s1, (q + m) * float2(.25, 1. / 3)).a;
        float alpha = saturate((flames * .35 + round + smoke) * pow(t3.Sample(s0, uv).r, 1.5) * full);
        return float4(shown(a.rgb), alpha * i.col.a);
    }
    if (kind > 5.5) {
        float3 sum = 0;
        float all = 0;
        for (int y = -5; y <= 5; y++)
            for (int x = -5; x <= 5; x++) {
                float w = exp(-(x * x + y * y) / 12.5);
                sum += t1.SampleLevel(s0, saturate((i.pos.xy + float2(x, y) * full) / a.xy), 0).rgb * w;
                all += w;
            }
        return float4(sum / all, i.col.a);
    }
    float x = uv.x;
    return float4(i.col.rgb, saturate(1.5 * (x + x * x * x - x * x)) * i.col.a);
})";
