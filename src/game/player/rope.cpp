#include "game/player/rope.h"
#include <algorithm>
#include <cmath>

namespace {
    // BP_RopeAscender
    constexpr float kAcceleration = 3500, kBetween = .6f;  // seconds until it can be taken or let go again
    constexpr float kReach = 220;  // UseDistance, PC
    constexpr float kUpFrom = .34f;  // looking a little down still goes up: MovementThresholdPlane is tilted 20 degrees or so
    // ours: how fast the body gets to the middle of the rope, and what it keeps when it lets go
    constexpr float kGathers = 18, kPush = 250;

    float lengthOf(const Vec3& v) { return std::sqrt(dot(v, v)); }

    // The rope as a whole: straight up, or from its end to its start.
    Vec3 upOf(const RopeCpu& r) {
        const Vec3 d = r.way.front() - r.way.back(), n = d * (1 / std::max(1.f, lengthOf(d)));
        return n.z > .7f ? Vec3{0, 0, 1} : n;
    }

    // away from the first point; not too close to the ends, where there is nothing on one side
    Vec3 towards(const RopeCpu& r, float along) {
        const float most = std::max(5.f, r.lengths.back() - 5), at = along < 5 ? 5 : along > most ? most : along;
        const Vec3 before = ropePoint(r, at - 5), after = ropePoint(r, at + 5), d = after - before;
        return d * (1 / std::max(1e-3f, lengthOf(d)));
    }

    void letGo(Player& j, const Vec3& vel) {
        j.rope = -1;
        j.ropeWait = kBetween;
        j.ride = 0;
        j.vel = vel;
        j.onGround = false;
        j.smooth = j.smoothSpeed = j.climb = 0;
        j.output = j.apex = j.pos.z + j.height / 2;
        j.peakFeet = j.pos.z;
    }
}

Vec3 ropePoint(const RopeCpu& r, float along) {
    const size_t last = std::min(r.way.size(), r.lengths.size()) - 1;
    for (size_t i = 1; i <= last; i++) {
        if (along > r.lengths[i]) continue;
        const float from = r.lengths[i - 1], t = std::max(0.f, along - from) / std::max(1e-3f, r.lengths[i] - from);
        return r.way[i - 1] + (r.way[i] - r.way[i - 1]) * t;
    }
    return r.way[last];
}

float ropeNearest(const RopeCpu& r, const Vec3& p) {
    float best = 1e30f, at = 0;
    for (size_t i = 1; i < r.way.size(); i++) {
        const Vec3 a = r.way[i - 1], d = r.way[i] - a;
        const float t = std::clamp(dot(p - a, d) / std::max(1e-3f, dot(d, d)), 0.f, 1.f);
        const Vec3 o = a + d * t - p;
        if (const float away = dot(o, o); away < best) best = away, at = r.lengths[i - 1] + (r.lengths[i] - r.lengths[i - 1]) * t;
    }
    return at;
}

int ropeAtHand(const Player& j, const std::vector<RopeCpu>& ropes) {
    const Vec3 middle = j.pos + Vec3{0, 0, j.height / 2};
    for (size_t k = 0; k < ropes.size(); k++) {
        const RopeCpu& r = ropes[k];
        const Vec3 d = middle - Vec3{r.box[12], r.box[13], r.box[14]};
        const float half[3]{r.half.x, r.half.y, r.half.z};
        bool inside = true;
        for (int i = 0; i < 3; i++) {
            const Vec3 axis{r.box[i * 4], r.box[i * 4 + 1], r.box[i * 4 + 2]};
            const float size = lengthOf(axis);
            inside &= std::fabs(dot(d, axis)) <= (half[i] * size + 42) * size;
        }
        if (!inside) continue;
        const Vec3 o = ropePoint(r, ropeNearest(r, middle)) - middle;
        if (dot(o, o) < kReach * kReach) return int(k);
    }
    return -1;
}

bool stepRope(Player& j, const Command& c, const std::vector<RopeCpu>& ropes, float dt) {
    j.ropeWait = std::max(0.f, j.ropeWait - dt);
    if (ropes.empty()) return false;
    const Vec3 half{0, 0, j.height / 2};
    if (j.rope < 0) {
        if (!c.use || j.ropeWait > 0) return false;
        const int at = ropeAtHand(j, ropes);
        if (at < 0) return false;
        const RopeCpu& r = ropes[size_t(at)];
        j.rope = at;
        j.along = r.carries ? std::max(1.f, ropeNearest(r, j.pos + half)) : ropeNearest(r, j.pos + half);
        j.aside = j.pos + half - ropePoint(r, j.along);
        j.ride = 0;
        j.ropeWait = kBetween;
        j.vel = {};
        j.onGround = false;
        return true;
    }
    const RopeCpu& r = ropes[size_t(j.rope)];
    const float whole = r.lengths.back(), s = std::sin(c.yaw), k = std::cos(c.yaw);
    const Vec3 ahead{k, s, 0}, right{-s, k, 0}, wish = ahead * c.forward + right * c.side;
    if (!r.carries && (c.jump || (c.use && j.ropeWait <= 0))) {
        const Vec3 kept = towards(r, j.along) * j.ride;
        letGo(j, {kept.x + wish.x * kPush, kept.y + wish.y * kPush, std::min(kept.z, 200.f)});
        return false;
    }
    // along grows away from the first point, which is the top one
    float wanted = r.run;
    if (!r.carries) {
        const Vec3 up = upOf(r), look{k * std::cos(c.pitch), s * std::cos(c.pitch), std::sin(c.pitch)};
        const float goes = c.forward * (up.z >= 1 ? look.z + kUpFrom : dot(look, up)) + (up.z >= 1 ? 0 : c.side * dot(right, up));
        wanted = std::fabs(goes) < .05f ? 0 : (goes > 0 ? -1 : 1) * (c.walk || c.crouch ? r.walk : r.run);
    }
    j.ride = wanted > j.ride ? std::min(wanted, j.ride + kAcceleration * dt) : std::max(wanted, j.ride - kAcceleration * dt);
    j.along += j.ride * dt;
    const Vec3 way = towards(r, j.along);
    const bool start = j.along <= 0, end = j.along >= whole;
    j.along = std::clamp(j.along, 0.f, whole);
    j.aside = j.aside * std::exp(-kGathers * dt);
    j.pos = ropePoint(r, j.along) + j.aside - half;
    j.vel = way * j.ride;
    j.onGround = false;
    j.smooth = j.smoothSpeed = j.climb = 0;
    const bool upright = upOf(r).z >= 1;
    if ((start && j.ride < 0 && upright) || (end && j.ride > 0 && (upright || r.carries))) {
        // over the edge at the top, onto the floor at the bottom
        const Vec3 flat{j.vel.x, j.vel.y, 0};
        const float much = lengthOf(flat);
        letGo(j, much > 1 ? flat * (std::min(much, start ? 300.f : 700.f) / much) : Vec3{});
    } else if (start || end) j.ride = 0;
    return true;
}
