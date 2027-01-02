// HLSL of renderer.cpp, compiled when the application starts.
#pragma once

static const char* kShader = R"(
cbuffer C : register(b0) {
    row_major float4x4 vp;
    float4 bmin;
    float4 bmax;
    float4 color;
    float4 sun;
    float4 light;  // light: sun, ambient, exposure
};
cbuffer Eye : register(b2) { float4 bounceEye; };

struct V {
    float4 p : SV_Position;
    float3 w : W;
    float3 n : N;
};

static const float3 N6[6] = { {1,0,0},{-1,0,0},{0,1,0},{0,-1,0},{0,0,1},{0,0,-1} };

V vs(uint i : SV_VertexID) {
    static const float2 q[6] = { {0,0},{1,0},{1,1},{0,0},{1,1},{0,1} };
    uint f = i / 6;
    float2 c = q[i % 6];
    float3 n = N6[f], u;
    float side = (f & 1) ? 0 : 1;
    if (f < 2) u = float3(side, c.x, c.y);
    else if (f < 4) u = float3(c.x, side, c.y);
    else u = float3(c.x, c.y, side);
    V o;
    o.w = lerp(bmin.xyz, bmax.xyz, u);
    o.n = n;
    o.p = mul(vp, float4(o.w, 1));
    return o;
}

float4 ps(V i) : SV_Target {
    if (color.w < -1) return float4(color.rgb, 1);
    float2 g = abs(i.n.x) > .5 ? i.w.yz : abs(i.n.y) > .5 ? i.w.xz : i.w.xy;
    float2 d = abs(frac(g / 100 - .5) - .5) / max(fwidth(g / 100), 1e-5);
    float ln = 1 - saturate(min(d.x, d.y));
    float3 base = color.rgb * (1 + color.w * ln);
    float diffuse = saturate(dot(i.n, normalize(sun.xyz)));
    float3 c = base * (diffuse * light.x * float3(1, .95, .85) * 1.6 + light.y * float3(.8, .9, 1) * (.75 + .25 * i.n.z));
    return float4(c, 1);
}

// The arenas of the skirmish: what each block is made of (sun.w: 0 concrete, 1 metal, 2 wood), the shadow of the others and how closed the corners are.
cbuffer Arena : register(b1) { float4 blocks[128]; float4 about; };  // the corners of each one, by pairs; about: to the sun, and how many
float hashOf(float3 p) { p = frac(p * float3(.1031, .1030, .0973)); p += dot(p, p.yzx + 33.33); return frac((p.x + p.y) * p.z); }
float grainOf(float3 p) {
    float3 i = floor(p), f = frac(p);
    f = f * f * (3 - 2 * f);
    float2 o = float2(0, 1);
    return lerp(lerp(lerp(hashOf(i), hashOf(i + o.yxx), f.x), lerp(hashOf(i + o.xyx), hashOf(i + o.yyx), f.x), f.y),
        lerp(lerp(hashOf(i + o.xxy), hashOf(i + o.yxy), f.x), lerp(hashOf(i + o.xyy), hashOf(i + o.yyy), f.x), f.y), f.z);
}
float sunOver(float3 from, float3 dir) {
    for (int k = 0; k < (int)about.w; k++) {
        float3 a = (blocks[k * 2].xyz - from) / dir, b = (blocks[k * 2 + 1].xyz - from) / dir, lo = min(a, b), hi = max(a, b);
        if (min(hi.x, min(hi.y, hi.z)) > max(max(lo.x, max(lo.y, lo.z)), .5)) return 0;
    }
    return 1;
}
float nearestOf(float3 p) {
    float least = 1e4;
    for (int k = 0; k < (int)about.w; k++) least = min(least, length(max(max(blocks[k * 2].xyz - p, p - blocks[k * 2 + 1].xyz), 0)));
    return least;
}
float4 psArena(V i) : SV_Target {
    float3 n = normalize(i.n);
    bool side = abs(n.x) > .5, front = abs(n.y) > .5;
    float2 g = side ? i.w.yz : front ? i.w.xz : i.w.xy, lo = side ? bmin.yz : front ? bmin.xz : bmin.xy, hi = side ? bmax.yz : front ? bmax.xz : bmax.xy;
    float2 pixel = max(fwidth(g), 1e-4), toEdge = min(g - lo, hi - g);
    float edge = min(toEdge.x, toEdge.y), px = max(pixel.x, pixel.y);
    float3 own = color.rgb * color.rgb * 1.3, base = own * (.94 + .1 * grainOf(i.w * .016) + .06 * grainOf(i.w * .11));
    float gloss = .04;
    if (sun.w > 1.5) {
        // planks inside a frame
        float2 q = g - lo;
        float board = floor(q.y / 22), gap = abs(frac(q.y / 22) - .5) * 22;
        base *= .84 + .26 * hashOf(float3(board, bmin.x, bmin.y)) + .1 * (grainOf(float3(q.x * .02, q.y * .35, board)) - .5);
        base *= lerp(1, .5, saturate((gap - 10.2) / px + .5));
        if (edge < 11) base = own * (.66 + .1 * grainOf(i.w * .07)) * lerp(1, .55, saturate((edge - 10) / px + .5));
    } else if (sun.w > .5) {
        float wave = g.x * .2513;
        float3 along = side ? float3(0, 1, 0) : float3(1, 0, 0);
        if (abs(n.z) < .5 && edge > 9) n = normalize(n + along * sin(wave) * .45 * saturate(1.6 - px * .5));
        base *= edge > 9 ? 1 : .8;
        gloss = .25;
    } else {
        float size = abs(n.z) > .5 ? 200 : 230;
        float2 cell = floor(g / size + .5), away = (.5 - abs(frac(g / size) - .5)) * size;
        float seam = min(away.x, away.y);
        base *= .96 + .08 * hashOf(float3(cell, size));
        base *= lerp(.62, 1, saturate((seam - 1.1) / px + .5));
    }
    // a worn edge catches the light
    if (abs(n.z) > .5 ? bmin.z > -1 : 1) base *= 1 + .22 * saturate((3 - edge) / max(px, 1) + .5);
    float3 from = i.w + i.n * 1.2, dir = normalize(about.xyz);
    float spin = frac(52.9829189 * frac(dot(i.p.xy, float2(.06711056, .00583715)))) * 6.2831853, lit = 0, shade = 0;
    float facing = saturate(dot(n, dir));
    if (dot(i.n, dir) > 0)
        for (int k = 0; k < 4; k++) lit += sunOver(from, normalize(dir + float3(cos(spin + k * 1.5708), sin(spin + k * 1.5708), 0) * (k & 1 ? .012 : .005))) * .25;
    static const float kReach[3] = { 14, 42, 120 };
    for (int q = 0; q < 3; q++) shade += saturate(1 - nearestOf(i.w + i.n * kReach[q]) / kReach[q]) * (q == 2 ? .34 : .28);
    float open = 1 - shade;
    float3 sky = lerp(float3(.52, .5, .5), float3(.62, .74, .96), .5 + .5 * n.z);
    float3 c = base * (facing * lit * float3(1.5, 1.34, 1.08) * light.x + sky * open * light.y);
    float3 eye = normalize(bounceEye.xyz - i.w);
    c += gloss * pow(saturate(dot(reflect(-dir, n), eye)), 24) * lit * light.x;
    c += gloss * .5 * sky * pow(1 - saturate(dot(n, eye)), 4) * open;
    return float4(c, 1);
}

// Final step. What VALORANT shows on Low: the light in a straight line, cut at white, with a short toe. The game keeps it in a table of
// 32 steps for each color, and the step where white is cut comes out as a slope, from kStep on. Checked against a picture of the
// game: the whole range within 1%. The rhythm mode, which is ours, has a long shoulder up to 16 (softTone).
Texture2D tImg : register(t0), tFlash : register(t1);
SamplerState sFlash : register(s0);
float4 vsF(uint i : SV_VertexID) : SV_Position { return float4(float2((i << 1) & 2, i & 2) * 2 - 1, 0, 1); }

static const float kStep = .746832, kStepShown = .886951, kStepSize = .451613;  // kStepShown: as the monitor takes it
float3 toMonitor(float3 x) { return x < .003131 ? x * 12.92 : 1.055 * pow(max(x, 1e-6), 1 / 2.4) - .055; }
float3 fromMonitor(float3 x) { return x < .04045 ? x / 12.92 : pow((max(x, 0) + .055) / 1.055, 2.4); }

float3 tone(float3 x) {
    float3 m = max(x, .0270874), b = max(.0270874 - x, 0);
    float3 straight = m * 1.03 - b * .11625 / (b + .112864) - .0074;
    float3 slope = fromMonitor(lerp(kStepShown, 1, saturate(log2(max(x, kStep) / kStep) / kStepSize)));
    return saturate(x > kStep ? slope : straight);
}

float3 softTone(float3 x) {
    float3 a = max(x, .323301), m = clamp(x, .0270874, .323301), b = max(.0270874 - x, 0);
    return saturate((a * .701617 - .226833) / (a + .357881) + m * 1.03 - b * .11625 / (b + .112864) - .0054 - .002);
}

// The inverse of tone.
float3 untone(float3 y) {
    float3 q = max(.0205 - y, 0), low = .0270874 - q * .112864 / (.11625 - q);
    float3 high = kStep * exp2(kStepSize * (toMonitor(min(y, 1)) - kStepShown) / (1 - kStepShown));
    return y > kStep * 1.03 - .0074 ? high : y < .0205 ? low : (y + .0074) / 1.03;
}

// Colors as the screen shows them (see beginScreenColors); on the way back, only where something was drawn.
float4 psToScreen(float4 p : SV_Position) : SV_Target { return float4(tone(max(tImg.Load(int3(p.xy, 0)).rgb * light.z, 0)), 1); }

struct Returned { float4 color : SV_Target0; float noHalo : SV_Target1; };
Returned psFromScreen(float4 p : SV_Position) {
    float3 drawn = tImg.Load(int3(p.xy, 0)).rgb, was = tone(max(tFlash.Load(int3(p.xy, 0)).rgb * light.z, 0));
    float3 far = abs(sqrt(max(drawn, 0)) - sqrt(was));
    if (max(far.r, max(far.g, far.b)) < .001) discard;
    Returned r;
    r.color = float4(max(untone(drawn), 0) / light.z, 1);
    r.noHalo = 1;
    return r;
}

float lineAt(float away, float wide) { return exp(-away * away / (wide * wide)); }

// Three hexagons of light on the floor. q: from the middle, in units of a screen of 1080 lines
float platform(float2 q) {
    static const float3 ring[3] = { {780, 240, 18}, {848, 419, 35}, {924, 606, 56} };  // height, how wide and how deep
    float lit = 0;
    for (int k = 0; k < 3; k++) {
        float2 corner[6] = { {-1,0}, {-.52,-.86}, {.52,-.86}, {1,0}, {.56,1.05}, {-.56,1.05} };
        float least = 1e4;
        for (int e = 0; e < 6; e++) {
            float2 from = float2(corner[e].x * ring[k].y, ring[k].x + corner[e].y * ring[k].z);
            float2 to = float2(corner[(e + 1) % 6].x * ring[k].y, ring[k].x + corner[(e + 1) % 6].y * ring[k].z);
            float2 d = to - from, v = q - from;
            least = min(least, length(v - d * saturate(dot(v, d) / dot(d, d))));
        }
        lit += lineAt(least, 1.7) + .32 * lineAt(least, 7);
    }
    return lit;
}

// The room of the Collection, in the colors of the monitor. tImg: what is behind the skin. bmin: 1 / size of the screen; color: how
// much of the picture is seen, how far to the right the room is, the panels at the sides and the platform; sun.x: time
float4 psRoom(float4 p : SV_Position) : SV_Target {
    float high = 1 / bmin.y, unit = high / 1080, left = p.x / unit;
    float2 at = float2(left - .5 / bmin.x / unit, p.y / unit), q = float2(at.x - color.y, at.y);
    float3 c = lerp(float3(.063, .094, .149), float3(.122, .133, .176), smoothstep(20, 330, q.y));
    c += float3(-.004, .055, .094) * exp(-dot((q - float2(-60, 930)) / float2(620, 210), (q - float2(-60, 930)) / float2(620, 210)));
    // thin lines that cross, with a light that runs along them
    for (int k = 0; k < 2; k++) {
        float side = k ? 1 : -1, across = q.x * .72 + side * q.y * .69 + 130, along = q.x * .69 - side * q.y * .72;
        float n = floor(across / 470), away = (frac(across / 470) - .5) * 470;
        float runs = pow(.5 + .5 * sin(along * .0036 + sun.x * .3 * side + n * 2.4), 8);
        c += float3(.04, .14, .2) * lineAt(away, 1) * (.13 + .55 * runs) + float3(.02, .07, .11) * lineAt(away, 8) * runs * .22;
    }
    float2 u = float2(q.x / 2006 + .5, (q.y - 540) / 1128 + .5);  // a little larger than the screen, as in the game
    float4 picture = tImg.SampleLevel(sFlash, u, 0);
    float inside = smoothstep(0, .06, u.x) * smoothstep(0, .06, 1 - u.x);
    c = lerp(c, picture.rgb, picture.a * color.x * inside);
    c += float3(.36, .47, .5) * platform(q) * .33 * color.w * saturate(1.25 - abs(q.x) / 640);
    float2 far = q - float2(0, 560);
    far /= float2(720, far.y < 0 ? 440 : 600);
    float panel = max(smoothstep(.86, 1.2, length(far)), 1 - smoothstep(438, 500, left));
    c = lerp(c, float3(.031, .106, .161), panel * color.z);
    if (sun.y < 1) c = lerp(toMonitor(tone(max(tFlash.Load(int3(p.xy, 0)).rgb * light.z, 0))), c, sun.y);
    // a grain too small to be seen, or the soft shades would show steps
    c += (frac(52.9829189 * frac(dot(p.xy, float2(.06711056, .00583715)))) - .5) / 255;
    return float4(max(untone(fromMonitor(saturate(c))), 0) / light.z, 1);
}

float3 finished(int2 at, float3 halo) {
    float3 x = tImg.Load(int3(at, 0)).rgb;
    if (light.w == 1) return x;
    x = max(x * light.z, 0) + halo;
    return toMonitor(light.w == 2 ? softTone(x) : tone(x));
}

// bmin: 1 / size of the screen; bmax: size of the image of the world, and whether it is another one
float4 psF(float4 p : SV_Position) : SV_Target {
    float3 halo = light.y > 0 ? tFlash.SampleLevel(sFlash, p.xy * bmin.xy, 0).rgb * light.y : 0;
    if (bmax.z == 0) return float4(finished(int2(p.xy), halo), 1);
    // each point in its final color before they are mixed: a bright one would keep its edge jagged
    float2 at = p.xy * bmin.xy * bmax.xy - .5, f = frac(at);
    int2 a = int2(floor(at)), last = int2(bmax.xy) - 1;
    float3 c[4];
    for (int k = 0; k < 4; k++) c[k] = finished(clamp(a + int2(k & 1, k >> 1), 0, last), halo);
    return float4(lerp(lerp(c[0], c[1], f.x), lerp(c[2], c[3], f.x), f.y), 1);
}

// The screen on the window, whatever the shape of each one. bmin: 1 / size of where it goes; bmax: its corner
float4 psStretch(float4 p : SV_Position) : SV_Target { return float4(tImg.SampleLevel(sFlash, (p.xy - bmax.xy) * bmin.xy, 0).rgb, 1); }

// What the person asks of the finished image. tImg: it, as the monitor takes it. color: smooth, clarity, sharp and vignette
float3 shownAt(float2 u) { return tImg.SampleLevel(sFlash, u, 0).rgb; }
float luma(float3 c) { return dot(c, float3(.299, .587, .114)); }

// Edges, after the FXAA 3.11 of Timothy Lottes: along the edge until its two ends, and then across it by how near the closest one is.
float3 smoothed(float2 u) {
    float2 one = bmin.xy;
    float3 middle = shownAt(u);
    float m = luma(middle), n = luma(shownAt(u + float2(0, -one.y))), s = luma(shownAt(u + float2(0, one.y))), w = luma(shownAt(u + float2(-one.x, 0))), e = luma(shownAt(u + float2(one.x, 0)));
    float high = max(m, max(max(n, s), max(w, e))), low = min(m, min(min(n, s), min(w, e))), range = high - low;
    if (range < max(.0312, high * .125)) return middle;
    float nw = luma(shownAt(u - one)), se = luma(shownAt(u + one)), ne = luma(shownAt(u + float2(one.x, -one.y))), sw = luma(shownAt(u + float2(-one.x, one.y)));
    float flat = abs(nw + sw - 2 * w) + 2 * abs(n + s - 2 * m) + abs(ne + se - 2 * e), tall = abs(nw + ne - 2 * n) + 2 * abs(w + e - 2 * m) + abs(sw + se - 2 * s);
    bool across = flat >= tall;  // the edge goes from side to side
    float a = across ? n : w, b = across ? s : e, ga = abs(a - m), gb = abs(b - m), step = across ? one.y : one.x;
    float side = ga >= gb ? a : b, steep = max(ga, gb) * .25;
    if (ga >= gb) step = -step;
    float mean = (side + m) * .5;
    float2 at = u + (across ? float2(0, step * .5) : float2(step * .5, 0)), way = across ? float2(one.x, 0) : float2(0, one.y);
    static const float kSteps[10] = {1, 1, 1, 1.5, 2, 2, 2, 4, 8, 8};
    float2 p = at, q = at;
    float lp = 0, lq = 0;
    bool dp = false, dq = false;
    [unroll] for (int k = 0; k < 10; k++) {
        if (!dp) { p -= way * kSteps[k]; lp = luma(shownAt(p)) - mean; dp = abs(lp) >= steep; }
        if (!dq) { q += way * kSteps[k]; lq = luma(shownAt(q)) - mean; dq = abs(lq) >= steep; }
    }
    float away = across ? u.x - p.x : u.y - p.y, far = across ? q.x - u.x : q.y - u.y, least = min(away, far);
    bool below = m - mean < 0, good = ((away < far ? lp : lq) < 0) != below;
    float moved = good ? .5 - least / (away + far) : 0;
    float whole = (2 * (n + s + w + e) + nw + ne + sw + se) / 12, soft = saturate(abs(whole - m) / range);
    soft = smoothstep(0, 1, soft);
    moved = max(moved, soft * soft * .75);
    return shownAt(u + (across ? float2(0, step * moved) : float2(step * moved, 0)));
}

float4 psLook(float4 p : SV_Position) : SV_Target {
    float2 u = p.xy * bmin.xy, one = bmin.xy;
    float3 c = color.x > 0 ? smoothed(u) : shownAt(u);
    if (color.z > 0) {
        // sharper where there is room for it, as the contrast adaptive sharpening of AMD
        float3 n = shownAt(u - float2(0, one.y)), s = shownAt(u + float2(0, one.y)), w = shownAt(u - float2(one.x, 0)), e = shownAt(u + float2(one.x, 0));
        float3 low = min(c, min(min(n, s), min(w, e))), high = max(c, max(max(n, s), max(w, e)));
        float3 room = sqrt(saturate(min(low, 1 - high) / max(high, 1e-4))) * -lerp(.09, .145, color.z);
        c = saturate((c + (n + s + w + e) * room) / (1 + 4 * room));
    }
    if (color.y > 0) {
        // clarity: the contrast of what is a few pixels wide
        float wide = 0;
        static const float2 kAround[8] = { {1,0}, {-1,0}, {0,1}, {0,-1}, {.7,.7}, {-.7,.7}, {.7,-.7}, {-.7,-.7} };
        [unroll] for (int k = 0; k < 8; k++) wide += luma(shownAt(u + kAround[k] * one * 7)) + luma(shownAt(u + kAround[k] * one * 3));
        float here = luma(c), detail = clamp(here - wide / 16, -.12, .12);
        c = saturate(c * (1 + detail * color.y * .6 / max(here, .08)));
    }
    if (color.w > 0) {
        float2 q = u * 2 - 1;
        c *= 1 - color.w * .45 * smoothstep(.45, 1.9, dot(q, q));
    }
    return float4(c, 1);
}

// Halo around bright things (bloom), with Unreal's gaussian math. bmin: 1 / target size; bmax: blur step and radius; color: tint
// of the stage; sun.x: there is a smaller stage to add.
float4 psDownscale(float4 p : SV_Position) : SV_Target {
    // half the size, average of 16 points. The first time it separates what glows, with the Ascent threshold (-0.5)
    float2 u = p.xy * bmin.xy, q = bmin.xy * .25;
    float3 c = 0;
    for (int k = 0; k < 4; k++) {
        float2 at = u + q * float2(k & 1 ? 1 : -1, k & 2 ? 1 : -1);
        float3 one = tImg.SampleLevel(sFlash, at, 0).rgb;
        if (light.x > 0) one = lerp(one, min(one, .3), tFlash.SampleLevel(sFlash, at, 0).r);  // no halo: as a plain wall
        c += one * .25;
    }
    if (light.x > 0) {
        c = min(max(c * light.z, 0), 1000);
        c *= saturate((dot(c, float3(.3, .59, .11)) + .5) * .5);
    }
    return float4(c, 1);
}

float4 psBlur(float4 p : SV_Position) : SV_Target {
    float2 u = p.xy * bmin.xy;
    float3 c = 0;
    float t = 0;
    int n = int(ceil(bmax.z));
    for (int k = -n; k <= n; k++) {
        float d = k / bmax.z, g = exp(-16.7 * d * d);
        c += tImg.SampleLevel(sFlash, u + bmax.xy * k, 0).rgb * g;
        t += g;
    }
    c *= color.rgb / t;
    if (sun.x > 0) c += tFlash.SampleLevel(sFlash, u, 0).rgb;
    return float4(c, 1);
}
)";
