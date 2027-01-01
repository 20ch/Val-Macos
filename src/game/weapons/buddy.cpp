#include "game/weapons/buddy.h"
#include "game/weapons/clip_pose.h"
#include <algorithm>
#include <cmath>

std::shared_ptr<const Buddy> readBuddy(ID3D11Device* d, const std::filesystem::path& file) {
    auto r = std::make_shared<Buddy>();
    FileReader l = openLook(file, Buddy::kVersion);
    readLook(l, d, r->look);
    r->name = file.stem().string();
    r->ring = r->look.model.bone("Ring");
    if (r->ring < 0) throw std::runtime_error("a buddy without its ring");
    const bool hasBones = l.one<int>() != 0;
    if (!hasBones && !l.one<int>()) throw std::runtime_error("nothing hangs from the ring");
    r->charm = readModel(l, d, r->look.mat.size());
    if (hasBones && l.one<int>()) r->moves = std::make_shared<BotClip>(readClip(l, r->charm.names.size(), 1));
    return r;
}

namespace {
    float size(const Vec3& v) { return std::sqrt(dot(v, v)); }
    Vec3 unit(const Vec3& v, const Vec3& otherwise) {
        const float n = size(v);
        return n > 1e-5f ? v * (1 / n) : otherwise;
    }
    Vec3 turn(const Vec3& v, const Matrix& m) {
        return {v.x * m[0] + v.y * m[4] + v.z * m[8], v.x * m[1] + v.y * m[5] + v.z * m[9], v.x * m[2] + v.y * m[6] + v.z * m[10]};
    }

    constexpr float kLong = 5, kGravity = 980;             // cm
    constexpr float kSlows = 6;                            // of its speed, each second
    constexpr float kFeels = .35f, kMostPull = 2600;       // of the pull of the weapon: all of it would be too much, with how fast a player starts and stops
    constexpr float kMostX = 1.3963f, kMostY = 1.4835f;    // 80 and 85 degrees, of the ring of the game
}

Matrix BuddySwing::step(const Matrix& ring, float dt) {
    const Vec3 at{ring[12], ring[13], ring[14]};
    const Matrix back = rigidInverse(ring);
    // in the space of the ring, where it rests along -Z
    const auto held = [&](Vec3 to) {
        Vec3 k = turn(to, back);
        // the sides of the pyramid its two turns reach, and the side of the weapon
        const float down = std::max(-k.z, .02f);
        k.y = std::clamp(k.y, -down * std::tan(kMostX), std::min(down * std::tan(kMostX), .12f));
        k.x = std::clamp(k.x, -down * std::tan(kMostY), down * std::tan(kMostY));
        k.z = -down;
        return unit(k, {0, 0, -1});
    };
    if (isNew_ || size(at - at_) > 250) {
        isNew_ = false;
        at_ = at;
        going_ = pull_ = speed_ = {};
        to_ = turn(held({0, 0, -1}), ring);
    } else if (dt > 1e-5f) {
        const Vec3 going = (at - at_) * (1 / dt);
        Vec3 pull = (going - going_) * (kFeels / dt);
        if (const float n = size(pull); n > kMostPull) pull = pull * (kMostPull / n);
        pull_ = pull_ + (pull - pull_) * (1 - std::exp(-30 * dt));
        at_ = at;
        going_ = going;
        for (float left = std::min(dt, .1f); left > 1e-6f;) {
            const float h = std::min(left, 1 / 240.f);
            left -= h;
            const Vec3 force = (Vec3{0, 0, -kGravity} - pull_) * (1 / kLong);
            speed_ = (speed_ + (force - to_ * dot(force, to_)) * h) * std::exp(-kSlows * h);
            const Vec3 free = unit(to_ + speed_ * h, to_);
            const Vec3 to = turn(held(free), ring);
            // against what stops it, it loses the speed that went there
            if (size(to - free) > 1e-4f) {
                const Vec3 wall = unit(to - free, to);
                speed_ = speed_ - wall * std::min(dot(speed_, wall), 0.f) * 1.25f;
            }
            to_ = to;
            speed_ = speed_ - to_ * dot(speed_, to_);
        }
    }
    const Vec3 k = held(to_);
    // the shortest turn from -Z to it
    const Quat q = normal(Quat{k.y, -k.x, 0, 1 - k.z});
    return matrix({q, {}, {1, 1, 1}}) * ring;
}
