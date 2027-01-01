#include "game/maps/map_parts.h"
#include <algorithm>
#include <cmath>

namespace {
    constexpr float kReach = 200;  // UseDistance of the switches (UsableTunings, PC)
    constexpr float kOwnSize = 35;  // of the box of a switch
    constexpr float kRoom = 6;
    bool moves(const PartCpu& p) { return p.opens.x != 0 || p.opens.y != 0 || p.opens.z != 0 || p.turn != 0; }

    struct Key { float at, much; };
    // The curves of the game: the stone doors of Lotus wait half open (DoorDriver of Drawbridge), and the ones of Summit fall at once and then
    // go slower (DescentBoxMovementNormalized)
    constexpr Key kStone[]{{0, 0}, {.1f, .18f}, {.2f, .34f}, {.3f, .45f}, {.7f, .55f}, {.8f, .66f}, {.9f, .82f}, {1, 1}},
        kFalls[]{{0, 0}, {.1f, .5f}, {.2f, .65f}, {.4f, .75f}, {.7f, .9f}, {1, 1}};

    template <size_t N> float along(const Key (&keys)[N], float t) {
        for (size_t k = 1; k < N; k++)
            if (t <= keys[k].at) return keys[k - 1].much + (keys[k].much - keys[k - 1].much) * (t - keys[k - 1].at) / (keys[k].at - keys[k - 1].at);
        return 1;
    }

    float much(const PartCpu& p, float open) { return p.pace == 1 ? along(kStone, open) : p.pace == 2 ? along(kFalls, open) : open; }
}

void MapParts::init(MapCpu& map) {
    map_ = &map;
    states_.resize(map.parts.size());
    reset();
}

void MapParts::reset() {
    news_.clear();
    for (size_t k = 0; k < states_.size(); k++) {
        states_[k] = {};
        states_[k].life = map_->parts[k].life;
        states_[k].open = map_->parts[k].beginsAt;
        states_[k].opening = map_->parts[k].beginsAt > 0;
        place(k);
    }
}

void MapParts::place(size_t k) { map_->collision.movePart(int(k), moved(int(k)), turned(int(k)), states_[k].gone); }

Vec3 MapParts::moved(int part) const {
    const PartCpu& p = map_->parts[size_t(part)];
    return p.opens * much(p, states_[size_t(part)].open);
}

float MapParts::turned(int part) const {
    const PartCpu& p = map_->parts[size_t(part)];
    return p.turn * much(p, states_[size_t(part)].open);
}

// Emissive Mult, written by WindowShield and RespawningWallPlate at each hit: red as the life ends. A whole door has its own color.
Vec3 MapParts::glow(int part) const {
    const PartCpu& p = map_->parts[size_t(part)];
    const float life = p.life > 0 ? std::clamp(states_[size_t(part)].life / p.life, 0.f, 1.f) : 1;
    if (p.door && life >= 1) return {0, 1, 1};
    const float k = std::pow(life, 5.f);
    return {2 - 2 * k, 2 * k, 1.147283f * k};
}

// Mat_Emissive_GreenGlow and Mat_Emissive_RedGlowB
Vec3 MapParts::lamp(int part) const {
    const State& s = states_[size_t(part)];
    return s.gone || s.wait > 0 ? Vec3{10, .871f, 0} : Vec3{.466f, 10, 1.08f};
}

Box MapParts::box(int part) const {
    const Vec3 room{kRoom, kRoom, kRoom}, way = moved(part), h = map_->parts[size_t(part)].hinge;
    Box b = map_->parts[size_t(part)].box;
    if (const float a = turned(part); a != 0) {
        const float c = std::cos(a), s = std::sin(a);
        Box r{{1e30f, 1e30f, b.min.z}, {-1e30f, -1e30f, b.max.z}};
        for (const float x : {b.min.x, b.max.x})
            for (const float y : {b.min.y, b.max.y}) {
                const float px = h.x + (x - h.x) * c - (y - h.y) * s, py = h.y + (y - h.y) * c + (x - h.x) * s;
                r.min.x = std::min(r.min.x, px), r.min.y = std::min(r.min.y, py), r.max.x = std::max(r.max.x, px), r.max.y = std::max(r.max.y, py);
            }
        b = r;
    }
    return {b.min + way - room, b.max + way + room};
}

bool MapParts::inZone(const PartCpu& p, const Vec3& feet, float radius, float height) const {
    if (p.zoneHalf.x <= 0) return false;
    const Vec3 d = feet + Vec3{0, 0, height / 2} - p.zoneAt;
    const float c = std::cos(p.zoneYaw), s = std::sin(p.zoneYaw);
    return std::fabs(d.x * c + d.y * s) < p.zoneHalf.x + radius && std::fabs(d.y * c - d.x * s) < p.zoneHalf.y + radius && std::fabs(d.z) < p.zoneHalf.z + height / 2;
}

void MapParts::go(size_t k, bool opening) {
    if (states_[k].opening == opening) return;
    states_[k].opening = opening;
    news_.push_back({Starts, int(k), opening});
}

void MapParts::step(float dt, const Vec3& feet, float radius, float height) {
    for (size_t k = 0; k < states_.size(); k++) {
        State& s = states_[k];
        const PartCpu& p = map_->parts[k];
        s.wait = std::max(0.f, s.wait - dt);
        if (!p.switches.empty() && p.switches[0].time > 0) {
            const float way = dt / p.switches[0].time;
            s.lever = s.pulled ? std::min(1.f, s.lever + way) : std::max(0.f, s.lever - way);
        }
        if (s.gone) continue;
        if (p.touch) {
            const Box b = box(int(k));
            if (feet.x + radius > b.min.x && feet.x - radius < b.max.x && feet.y + radius > b.min.y && feet.y - radius < b.max.y
                && feet.z + height > b.min.z && feet.z < b.max.z)
                damage(int(k), s.life);
            continue;
        }
        if (p.zoneHalf.x > 0) {
            // who stands in the way keeps it open, but only who comes from behind opens the doors of one way
            const Vec3 d = feet - (p.box.min + p.box.max) * .5f;
            const bool there = inZone(p, feet, radius, height), may = dot(p.out, p.out) == 0 || s.opening || dot(d, p.out) < 0;
            s.alone = there && may ? p.delay : std::max(0.f, s.alone - dt);
            go(k, s.alone > 0);
        }
        const float goal = s.opening ? 1.f : 0.f;
        if (!moves(p) || s.open == goal) continue;
        const float way = dt / std::max(.01f, s.opening ? p.openTime : p.closeTime);
        s.open = s.opening ? std::min(1.f, s.open + way) : std::max(0.f, s.open - way);
        place(k);
        if (s.open == goal) news_.push_back({Arrives, int(k), s.opening});
    }
}

MapParts::Hand MapParts::atHand(const Vec3& eye) const {
    for (size_t k = 0; k < states_.size(); k++) {
        if (states_[k].gone) continue;
        const std::vector<PartCpu::Switch>& all = map_->parts[k].switches;
        for (size_t q = 0; q < all.size(); q++) {
            const Vec3 d = all[q].place - eye;
            if (dot(d, d) >= kReach * kReach) continue;
            // not through a wall; the switch itself may be in the way
            const RayHit wall = map_->collision.raycast(eye, all[q].place);
            if (!wall.found || (1 - wall.t) * std::sqrt(dot(d, d)) < kOwnSize) return {int(k), int(q)};
        }
    }
    return {};
}

void MapParts::use(int part) {
    State& s = states_[size_t(part)];
    if (s.gone || s.wait > 0) return;
    s.pulled = !s.pulled;
    s.wait = map_->parts[size_t(part)].wait;
    go(size_t(part), !s.opening);
}

void MapParts::damage(int part, float amount) {
    State& s = states_[size_t(part)];
    if (s.gone || amount <= 0 || map_->parts[size_t(part)].life <= 0) return;
    s.life -= amount;
    if (s.life > 0) return;
    s.gone = true;
    place(size_t(part));
    news_.push_back({Breaks, part});
    for (size_t k = 0; k < states_.size(); k++)
        if (map_->parts[k].starter == part) go(k, true);
}
