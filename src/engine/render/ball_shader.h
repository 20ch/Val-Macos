#pragma once

static const char kBallShader[] = R"(
cbuffer C : register(b0) {
    float4 ahead, right, up;  // from the eye to the middle of the image and to its edges, 1 cm ahead
    float4 center;  // from the eye; w: radius
    float4 color, how;  // how: sharpness of the edge, how far the nearest thing drawn can be, what is always there
    // of the sight, instead: color.w from where it begins; center.w in how much it covers; how.x what the color takes to turn; how.z the end
};
struct V { float4 p : SV_Position; float2 at : A; };

V vs(uint i : SV_VertexID) {
    V o;
    o.at = float2(i == 1 ? 3 : -1, i == 2 ? 3 : -1);
    o.p = float4(o.at, 0, 1);
    return o;
}

Texture2D<float> tDepth : register(t0);

float4 ps(V i) : SV_Target {
    float z = tDepth.Load(int3(i.p.xy, 0));
    float3 at = (ahead.xyz + right.xyz * i.at.x + up.xyz * i.at.y) * (how.y / max(z, 1e-7));
    float inside = 1 - abs(distance(at, center.xyz) - 1) / max(1e-5, center.w);
    return float4(color.rgb, saturate(how.z + inside * how.x) * color.a);
}

float4 sight(V i, out float covers : SV_Depth) : SV_Target {
    float z = tDepth.Load(int3(i.p.xy, 0));
    float3 way = ahead.xyz + right.xyz * i.at.x + up.xyz * i.at.y;  // 1 cm ahead
    float slant = length(way), away = min(how.z, slant * how.y / max(z, 1e-7)) - color.w;
    covers = max(z, how.y * slant / how.z);
    return float4(lerp(color.rgb, center.rgb, saturate(away / slant / how.x)), saturate(away / center.w));
}
)";
