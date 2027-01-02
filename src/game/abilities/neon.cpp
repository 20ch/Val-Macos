#include "game/abilities/neon.h"
#include <algorithm>
#include <cmath>
#include <utility>
#include <optional>

namespace {
    constexpr float kRad = .0174532925f, kWaits = .22f;  // EquipQueueTime of the abilities
    // Ability_Sprinter_E_Sprint_Production, and the fuel of Sprinter_PC
    constexpr float kLeast = .02f, kDrains = .0625f, kFills = .0167f, kLow = .2f, kLowAfter = 5;
    constexpr float kSlideFrom = 300, kBehind = -.2f, kLands = .1f, kSlideEnds = .2f;
    // FM_Sprinter_SlideDash
    constexpr float kSlideSpeed = 1200, kPulls = 100000, kStops = .5f;
    constexpr int kKillsForSlide = 2;
    constexpr float kFeels = 675;  // FXC_Sprinter_E_SprintingActive: from here on the air comes from ahead, or from behind
    // Ability_Sprinter_4_Tunnel_Production, its projectile and GameObject_Sprinter_4_Tunnel
    constexpr float kDart = 6000, kDartOver = 12;  // cm over the ground
    constexpr float kLaneHands = 1, kLaneFar = 4500, kLaneEach = 125, kLaneSpeed = 15000, kLaneHalf = 175, kTall = 675, kDown = 20000;
    constexpr float kRises = .4f, kRaise = .75f, kHurtsAfter = .25f, kLives = 4, kTells = 1, kFades = 2, kLowers = .5f;
    // Ability_Sprinter_Q_GroundStrike_Production; its projectile takes the curves of the bolt of Sova with all its strength
    constexpr float kBoltHands = .7f, kBoltSpeed = 4125, kBoltArc = .5f * kRad, kBoltOver = 4, kBoltFalls = .15f * 980, kBounce = .9f, kRubs = .1f, kBoltLives = 5;
    constexpr int kBounces = 1;
    constexpr float kOffWall = 100, kFloor = 5000, kWinds = 1, kBlast = 500, kDazes = 2.5f;
    // Ability_Sprinter_X_LightningGun_Production and its gun
    constexpr float kUltDrains = .1f, kCast = 1, kAgain = .3f, kEvery = 1 / 20.f, kWaitsFill = .5f, kFillsBy = 20, kOverheats = 1, kScatter = 7;
    constexpr int kPoints = 8;

    Vec3 flatOf(const Vec3& v) { return {v.x, v.y, 0}; }
    float size(const Vec3& v) { return std::sqrt(dot(v, v)); }
    Vec3 wanted(const Command& c) {
        const float s = std::sin(c.yaw), k = std::cos(c.yaw);
        const Vec3 d{k * c.forward - s * c.side, s * c.forward + k * c.side, 0};
        const float n = std::hypot(d.x, d.y);
        return n > .01f ? d * (1 / n) : Vec3{};
    }
}

void Neon::refill() {
    hands_ = back_ = Weapon;
    t_ = 0;
    sprints_ = summoned_ = fires_ = drawn_ = low_ = false;
    slide_ = 9;
    asksSlide_ = 0;
    fill();
    bullets_ = kMagazine;
    hot_ = shot_ = refill_ = 0;
    rest_ = 9;
    asked_ = {};
    flights_.clear();
    zones_.clear();
    marks_.clear();
    dials.clear();
    bars_ = wild_ = false;
    runs_ = 0;
    lanes.clear();
    clouds.clear();
    thrown.clear();
    shots.clear();
    shocks.clear();
    events.clear();
    say("reset");
    show();
}

void Neon::fill() {
    lanes_ = bolts_ = slides_ = 1;
    fuel_ = 1;
    ultimate = {kPoints, kPoints};
    recharge = {0, kKillsForSlide};
}

void Neon::drop() {
    if (sprints_) say("sprint.end");
    if (fires_) say("beam.stop");
    if (summoned_) say("beam.over");
    if (hands_ != Weapon) say("down");
    hands_ = back_ = Weapon;
    sprints_ = summoned_ = fires_ = wild_ = false;
    slide_ = 9;
    asked_ = {};
    if (std::exchange(bars_, false)) say("bars.end");
    if (std::exchange(runs_, 0)) say("runs.end"), say("runs.over");
    show();
}

void Neon::take(Hands what) {
    if (hands_ == Weapon || hands_ == Sprint || hands_ == Beam) back_ = hands_;
    hands_ = what;
    t_ = 0;
}

// After the lane and the bolt she goes on running, or with the beam; or else the weapon comes back.
void Neon::giveBack() {
    if ((back_ == Sprint && !sprints_) || (back_ == Beam && !summoned_)) back_ = Weapon;
    hands_ = back_;
    t_ = hands_ == Sprint ? kEquip : 0;
    if (hands_ == Beam) ready_ = kAgain, say("beam.again");
    else say(hands_ == Sprint ? "sprint.again" : "down");
}

void Neon::stopSprint(const char* why) {
    if (!std::exchange(sprints_, false)) return;
    say("sprint.end");
    if (why) say(why);
    if (hands_ == Sprint) {
        hands_ = back_ = Weapon;
        t_ = 0;
        say("down");
    }
}

void Neon::killed(bool byAbility) {
    if (!byAbility && !summoned_ && ultimate.now < ultimate.most && ++ultimate.now == ultimate.most) say("ultimate.ready");
    if (slides_ == 0 && ++recharge.now >= recharge.needed) {
        recharge.now = 0;
        slides_ = 1;
        say("slide.ready");
    }
    if (summoned_) fuel_ = 1;  // On Kill Recharge Amount
    show();
}

void Neon::push(Command& c, const Player& p, const World&, float dt) const {
    if (sprints_) c.aside = 3200, c.slanted = 3800;  // MaxStrafeAccel, MaxPartialStrafeAccel
    if (slide_ >= kSlide) return;
    c.crouch = true;
    c.jump = false;
    c.forward = c.side = 0;
    const float now = p.vel.x * dash_.x + p.vel.y * dash_.y;
    const Vec3 side = flatOf(p.vel) - dash_ * now;
    c.force = c.force + dash_ * (std::clamp(kSlideSpeed - now, -kPulls * dt, kPulls * dt) / dt) - side * (1 / dt);
}

// Two walls, at both sides of where it was cast, that follow the ground until something stops the bolt that leaves them.
void Neon::openLane(const AbilityInput& in, const World& world) {
    lanes_--;
    take(Lane);
    ElectricLane lane;
    lane.id = ++lastId_;
    const float flat = std::hypot(in.look.x, in.look.y);
    const Vec3 ahead = flat > 1e-4f ? Vec3{in.look.x / flat, in.look.y / flat, 0} : Vec3{1, 0, 0}, aside{-ahead.y, ahead.x, 0};
    // looking at the ground it goes along it (ours: how the bolt slides over the floor is not read)
    const Vec3 way = in.look.z > 0 ? in.look * (1 / std::max(1e-3f, size(in.look))) : ahead;
    float far = kLaneFar;
    if (const RayHit wall = world.raycast(in.eye, in.eye + way * kLaneFar); wall.found) far = std::max(0.f, kLaneFar * wall.t - 20);
    const auto ground = [&](const Vec3& at, const Vec3& under) -> std::optional<Vec3> {
        const RayHit h = world.raycast(at, at - Vec3{0, 0, kDown});
        if (!h.found || std::fabs(h.n.z) < .7f) return std::nullopt;
        const Vec3 p = at - Vec3{0, 0, kDown * h.t};
        return p.z < under.z - 900 ? std::nullopt : std::optional(p);  // over the void there is nothing to stand on
    };
    Vec3 last = in.eye - Vec3{0, 0, 170};
    for (float d = 0; d <= far + .1f; d += kLaneEach) {
        const Vec3 middle = in.eye + way * d;
        for (const int side : {0, 1}) {
            const Vec3 over = middle + aside * (side ? -kLaneHalf : kLaneHalf);
            // what stands between both walls stops neither of them
            const Vec3 at{over.x, over.y, middle.z};
            if (const auto p = ground(at, last)) lane.walls[size_t(side)].push_back({*p, d});
        }
        if (const auto p = ground(middle, last)) last = *p;
    }
    lane.length = far;
    lane.along = ahead;
    say("lane.cast", lane.id, in.eye);
    say("lane.fly", lane.id, in.eye);
    thrown.push_back({lane.id, in.eye, in.eye, way * kDart, 0, {0, 0, kDartOver - 170}});  // what is seen of it: Projectile_Neon_C_Tunnel_Cosmetic
    // one line along each side, and a piece of broken ground for each two of its points (SetupAnchorLocation)
    tell("lane.way", ahead);
    for (const int side : {0, 1}) {
        const auto& wall = lane.walls[size_t(side)];
        if (wall.empty()) continue;
        const std::string name = side ? "L" : "R";
        const Vec3 from = wall.front().at, to = wall.back().at, line = to - from;
        tell("lane.from" + name, from);
        tell("lane.to" + name, to);
        tell("lane.way" + name, line * (1 / std::max(1.f, size(line))));
        const float yaw = std::atan2(ahead.y, ahead.x);
        marks_.push_back({0, lane.id, from, yaw});
        for (size_t k = 2; k < wall.size(); k += 2)
            if (wall[k].along - wall[k - 2].along < 3 * kLaneEach) marks_.push_back({wall[k].along, lane.id, (wall[k].at + wall[k - 2].at) * .5f, yaw});
    }
    if (!lane.walls[0].empty()) say("lane.lines", lane.id, lane.walls[0].front().at);
    lanes.push_back(std::move(lane));
}

void Neon::stepLanes(float dt) {
    std::erase_if(marks_, [&](const Mark& m) {
        const auto l = std::find_if(lanes.begin(), lanes.end(), [&](const ElectricLane& q) { return q.id == m.lane; });
        if (l != lanes.end() && l->age * kLaneSpeed < m.along) return false;
        if (l != lanes.end()) events.push_back({"lane.ground", m.lane, m.at, 1, m.yaw});
        return true;
    });
    for (ElectricLane& l : lanes) {
        const float before = l.age;
        l.age += dt;
        l.opened = l.age - kRises;
        const auto passes = [&](float at) { return before < at && l.age >= at; };
        const Vec3 middle = l.walls[0].empty() ? Vec3{} : l.walls[0][l.walls[0].size() / 2].at;
        if (passes(kRises)) say("lane.rise", l.id, middle);
        if (passes(kRises + kLives - kTells)) say("lane.ends", l.id, middle);
        if (passes(kRises + kLives)) say("lane.fade", l.id, middle);
        // it rises like a wave from where it was cast, and goes down the same way
        const float down = (l.age - kRises - kLives) / kLowers;
        l.lowered = std::clamp(down, 0.f, 1.f);
        l.hides = l.age >= kRises && down < 1;
        l.hurts = l.age >= kRises + kHurtsAfter && l.age < kRises + kLives + kFades * .5f;
        l.fade = std::clamp((l.age - kRises - kLives) / kFades, 0.f, 1.f);
        l.tells = std::clamp((l.age - kRises - kLives + kTells) / kTells, 0.f, 1.f);
    }
    std::erase_if(lanes, [](const ElectricLane& l) { return l.age > kRises + kLives + kFades; });
}

float ElectricLane::height(float along) const {
    // 0 before the wave, 1 behind it
    const float wave = std::clamp((age - kRises) / kRaise, 0.f, 1.f) * 2 * kLaneFar - kLaneFar, done = lowered * 4600;
    const float rises = std::clamp((wave - along + kLaneFar * .5f) / (kLaneFar * .5f), 0.f, 1.f);
    const float falls = lowered > 0 ? std::clamp((along - done + 600) / 600, 0.f, 1.f) : 1;
    return age < kRises ? 0 : kTall * rises * falls;
}

void Neon::throwBolt(const AbilityInput& in) {
    bolts_--;
    take(Bolt);
    const int id = ++lastId_;
    const float flat = std::hypot(in.look.x, in.look.y), pitch = std::atan2(in.look.z, flat), rise = std::min(pitch + kBoltArc, 89 * kRad);
    const Vec3 way = flat > 1e-4f ? Vec3{in.look.x / flat, in.look.y / flat, 0} : Vec3{1, 0, 0};
    const Vec3 from = in.eye + Vec3{0, 0, kBoltOver};
    // CurveFloat_Hunter_BoltSpeedByPitch: slower the higher it is aimed
    const float speed = kBoltSpeed * (1 - .5f * std::clamp(pitch / kRad / 89.5f, 0.f, 1.f));
    const Vec3 vel = (way * std::cos(rise) + Vec3{0, 0, std::sin(rise)}) * speed;
    thrown.push_back({id, from, from, vel, 0});
    flights_.push_back({id, vel, 0});
    say("bolt.cast", id, from);
    say("bolt.fly", id, from);
}

// Under where it hit, and out of the wall.
void Neon::burst(const Vec3& at, const Vec3& n, bool last, const World& world) {
    const float flat = std::hypot(n.x, n.y);
    Vec3 from = flat > .01f ? at + Vec3{n.x / flat, n.y / flat, 0} * kOffWall : at + Vec3{0, 0, 10};
    if (const RayHit wall = world.raycast(at + n * 3, from); wall.found) from = at + n * 5;
    const RayHit ground = world.raycast(from, from - Vec3{0, 0, kFloor});
    const Vec3 place = ground.found ? from - Vec3{0, 0, kFloor * ground.t} : at;
    const int id = ++lastId_;
    zones_.push_back({id, place, kWinds});
    say("zone.wind", id, place);
    // a bolt from where it hit to the ground
    const std::string which = last ? "second" : "first";
    tell(which + ".at", at);
    tell(which + ".normal", n);
    say("zone." + which, id, place);
}

void Neon::fly(const World& world, float dt) {
    for (Thrown& s : thrown) {
        s.before = s.pos;
        s.age += dt;
        const auto f = std::find_if(flights_.begin(), flights_.end(), [&](const Flight& q) { return q.id == s.id; });
        if (f == flights_.end()) {
            // the bolts of the lane only go ahead
            s.pos = s.pos + s.vel * dt;
            // it slides on the ground
            const RayHit under = world.raycast(s.pos, s.pos - Vec3{0, 0, kDown});
            if (under.found) s.apart = {0, 0, kDartOver - kDown * under.t};
            const auto l = std::find_if(lanes.begin(), lanes.end(), [&](const ElectricLane& q) { return q.id == s.id; });
            if (l == lanes.end() || size(s.vel) * s.age >= l->length) {
                say("lane.land", s.id, s.pos);
                s.id = 0;
            }
            continue;
        }
        f->vel.z -= kBoltFalls * (1 + .2f * std::clamp(std::atan2(f->vel.z, std::hypot(f->vel.x, f->vel.y)) / (89.5f * kRad), 0.f, 1.f)) * dt;
        const Vec3 to = s.pos + f->vel * dt;
        const RayHit c = world.raycast(s.pos, to);
        s.pos = c.found ? s.pos + (to - s.pos) * c.t : to;
        s.vel = f->vel;
        if (!c.found) {
            if (s.age > kBoltLives) say("bolt.end", s.id, s.pos), f->id = -1, s.id = 0;
            continue;
        }
        const Vec3 n = dot(c.n, f->vel) > 0 ? c.n * -1.f : c.n;
        const bool last = f->bounces++ >= kBounces;
        burst(s.pos, n, last, world);
        if (last) {
            say("bolt.end", s.id, s.pos);
            f->id = -1;
            s.id = 0;
            continue;
        }
        say("bolt.bounce", s.id, s.pos);
        const float into = dot(f->vel, n);
        const Vec3 along = f->vel - n * into;
        f->vel = along * (1 - kRubs) - n * (into * kBounce);
        s.vel = f->vel;
        s.pos = s.pos + n * 2;
    }
    std::erase_if(thrown, [](const Thrown& s) { return s.id == 0; });
    std::erase_if(flights_, [](const Flight& f) { return f.id < 0; });
    for (Zone& z : zones_)
        if (z.left > 0 && (z.left -= dt) <= 0) {
            shocks.push_back({z.at, kBlast, kDazes});
            say("zone.burst", z.id, z.at);
        }
    std::erase_if(zones_, [](const Zone& z) { return z.left <= 0; });
}

void Neon::beam(const AbilityInput& in, const Player& p, float dt) {
    shot_ -= dt;
    rest_ += dt;
    hot_ = std::max(0.f, hot_ - dt);
    // the slide does not take the gun away from her: both states, resting and firing, listen to it
    const bool can = ((hands_ == Beam && t_ >= ready_) || (hands_ == Slide && back_ == Beam)) && hot_ <= 0 && bullets_ > 0;
    if (in.fire && can) {
        // in the air there is no line, only loose shots (FXC_Sprinter_X_Beam_Ability)
        const bool starts = !std::exchange(fires_, true);
        if (starts) say("beam.fire"), shot_ = 0;
        if (const bool was = std::exchange(wild_, !p.onGround); starts || was != wild_) {
            say(wild_ ? "beam.ray.end" : "beam.wild.end");
            say(wild_ ? "beam.wild" : "beam.ray");
        }
        rest_ = refill_ = 0;
        for (; shot_ <= 0 && bullets_ > 0; shot_ += kEvery) {
            AbilityShot s{1, 0, in.eye, in.look, 0};
            s.kind = AbilityShot::Lightning;
            s.wild = !p.onGround;
            if (s.wild) {
                // it scatters in the air: JumpMovementErrorCurve_SprinterGun
                std::uniform_real_distribution<float> u(0, 1);
                const float off = kScatter * kRad * std::sqrt(u(rng_)), turn = 6.2831853f * u(rng_);
                const Vec3 x = in.look, y = std::fabs(x.z) < .99f ? Vec3{-x.y, x.x, 0} * (1 / std::hypot(x.x, x.y)) : Vec3{0, 1, 0}, z = cross(x, y);
                s.dir = x + (y * std::cos(turn) + z * std::sin(turn)) * std::tan(off);
                s.dir = s.dir * (1 / size(s.dir));
            }
            shots.push_back(s);
            if (!endless) bullets_--;
        }
        if (bullets_ <= 0) {
            fires_ = false;
            hot_ = kOverheats;
            say("beam.stop");
            say("beam.empty");
        }
        return;
    }
    if (std::exchange(fires_, false)) say("beam.stop");
    if (rest_ < kWaitsFill || bullets_ >= kMagazine) return;
    refill_ += kFillsBy * dt;
    const int more = int(refill_);
    refill_ -= float(more);
    bullets_ = std::min(kMagazine, bullets_ + more);
}

void Neon::burn(float dt) {
    if (summoned_) {
        if (!endless) fuel_ -= kUltDrains * dt;
        if (fuel_ > 0) return;
        fuel_ = 0;
        summoned_ = drawn_ = false;
        if (std::exchange(fires_, false)) say("beam.stop");
        say("beam.over");
        if (hands_ == Beam || (hands_ == Slide && back_ == Beam)) {
            hands_ = back_ = Weapon;
            slide_ = 9;
            t_ = 0;
            say("down");
        }
        return;
    }
    if (!sprints_) {
        fuel_ = std::min(1.f, fuel_ + kFills * dt);
        if (fuel_ > kLow) low_ = false;
        return;
    }
    ran_ += dt;
    if (!endless) fuel_ = std::max(0.f, fuel_ - kDrains * dt);
    if (fuel_ < kLow && ran_ > kLowAfter && !std::exchange(low_, true)) say("fuel.low");
    if (fuel_ <= 0) stopSprint("fuel.out");
}

void Neon::answer(const AbilityInput& in, const Player& p, const World& world) {
    for (size_t k = 0; k < kAbilities; k++) asked_[k] = in.clicked[k] ? kWaits : asked_[k] - kStep;
    const bool burst = in.burst && !std::exchange(wasBurst_, in.burst);
    if (!in.burst) wasBurst_ = false;
    const auto done = [&] { asked_ = {}; };

    // the slide: while she runs, with the button of aiming
    const bool runs = (hands_ == Sprint && t_ >= kEquip && sprints_) || (hands_ == Beam && t_ >= ready_);
    asksSlide_ = burst && runs ? kLands : asksSlide_ - kStep;
    if (asksSlide_ > 0 && runs && slides_ > 0 && p.onGround) {
        const float speed = horizontalSpeed(p), ahead = p.vel.x * std::cos(in.moves.yaw) + p.vel.y * std::sin(in.moves.yaw);
        asksSlide_ = 0;
        if (speed > kSlideFrom && ahead > kBehind * speed) {
            slides_--;
            recharge.now = 0;
            dash_ = wanted(in.moves);
            if (size(dash_) < .5f) dash_ = {std::cos(in.moves.yaw), std::sin(in.moves.yaw), 0};
            slide_ = 0;
            const bool beam = hands_ == Beam;
            hands_ = Slide;
            back_ = beam ? Beam : Weapon;
            t_ = 0;
            sprints_ = false;
            say("slide");
            if (!beam) say("sprint.end");
            return;
        }
    }
    if (hands_ == Slide) return;
    if (hands_ == Lane || hands_ == Bolt) return;
    if (hands_ == Beam && t_ < ready_) return;
    if (hands_ == Sprint && t_ < kEquip) return;
    if (asked_[AbilityC] > 0 && lanes_ > 0) {
        done();
        openLane(in, world);
    } else if (asked_[AbilityQ] > 0 && bolts_ > 0) {
        done();
        throwBolt(in);
    } else if (asked_[AbilityX] > 0 && hands_ != Beam && (summoned_ || ultimate.now >= ultimate.most)) {
        done();
        if (sprints_) sprints_ = false, say("sprint.end");
        hands_ = back_ = Beam;
        t_ = 0;
        if (!std::exchange(summoned_, true)) {
            ultimate.now = 0;
            fuel_ = 1;
            bullets_ = kMagazine;
            hot_ = 0;
            slides_ = std::min(1, slides_ + 1);  // Ult Slide Replenish Count
            ready_ = kCast;
            say("beam.cast");
        } else {
            ready_ = kAgain;
            say("beam.again");
        }
    } else if (asked_[AbilityE] > 0 && hands_ == Weapon && !summoned_ && fuel_ >= kLeast) {
        done();
        hands_ = back_ = Sprint;
        t_ = 0;
        ran_ = 0;
        sprints_ = true;
        say("sprint");
    } else if (hands_ == Sprint && (in.clicked[AbilityE] || in.fire || in.leaves)) {
        done();
        stopSprint(nullptr);
    } else if (hands_ == Beam && in.leaves) {
        if (std::exchange(fires_, false)) say("beam.stop");
        hands_ = back_ = Weapon;
        t_ = 0;
        say("down");
    }
}

// What she feels while she runs, or with the beam: the air, and the sides of the screen for as long as she can slide.
void Neon::feel(const AbilityInput& in, const Player& p) {
    const bool on = sprints_ || (summoned_ && hands_ != Weapon) || hands_ == Slide, bars = on && slides_ > 0;
    if (bars != bars_) say(std::exchange(bars_, bars) ? "bars.end" : "bars");
    const float ahead = p.vel.x * std::cos(in.moves.yaw) + p.vel.y * std::sin(in.moves.yaw);
    const int runs = !on ? 0 : horizontalSpeed(p) < kFeels ? 1 : ahead > 0 ? 2 : 3;
    const int was = std::exchange(runs_, runs);
    if (runs == was) return;
    if (was > 1) say("runs.end");
    if (!runs) say("runs.over");
    if (!was) say("runs");
    if (runs > 1) say(runs == 2 ? "runs.forward" : "runs.reverse");
}

void Neon::step(const AbilityInput& in, const Player& p, const World& world, float dt) {
    returns = Quickly;  // EquipSpeed of its UnequipStateComponent: Fast
    t_ += dt;
    if (slide_ < kSlide) {
        slide_ += dt;
        // what stands in front stops it, as ShouldBreakOnHit says; what it only brushes does not
        const float n = size(p.wall);
        const bool stopped = n > 0 && -dot(p.wall, dash_) / n > kStops;
        if (stopped || slide_ >= kSlide) {
            slide_ = 9;
            t_ = kSlide;
            say("slide.end");
        }
    }
    fly(world, dt);
    stepLanes(dt);
    beam(in, p, dt);
    switch (hands_) {
        case Lane:
            if (t_ >= kLaneHands) giveBack();
            break;
        case Bolt:
            if (t_ >= kBoltHands) giveBack();
            break;
        case Slide:
            if (slide_ < kSlide) break;
            if (back_ == Beam ? true : t_ >= kSlide + kSlideEnds) {
                if (back_ == Beam && summoned_) hands_ = Beam, t_ = 0, ready_ = 0;
                else hands_ = back_ = Weapon, t_ = 0, returns = AtOnce, say("down");
            }
            break;
        default:
            break;
    }
    burn(dt);
    answer(in, p, world);
    if (endless) fill();
    feel(in, p);
    show();
}

void Neon::show() {
    slots[AbilityC] = {lanes_, 1, lanes_ > 0 || hands_ == Lane, hands_ == Lane};
    slots[AbilityQ] = {bolts_, 1, bolts_ > 0 || hands_ == Bolt, hands_ == Bolt};
    slots[AbilityE] = {slides_, 1, fuel_ >= kLeast, sprints_ || hands_ == Slide};
    slots[AbilityX] = {summoned_ ? 1 : 0, 1, summoned_ || ultimate.now >= ultimate.most, hands_ == Beam};
    timer = summoned_ || sprints_ || fuel_ < 1 ? Timer{fuel_, 1, slides_ > 0 && (sprints_ || hands_ == Beam) ? "[ ALT FIRE TO SLIDE ]" : ""} : Timer{};
    ultimate.active = summoned_;
    ammo = hands_ == Beam || (hands_ == Slide && back_ == Beam) ? bullets_ : -1;
    magazine = kMagazine;
}
