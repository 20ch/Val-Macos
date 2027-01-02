#include "game/skirmish/skirmish.h"
#include <algorithm>
#include <cmath>

namespace {
    float flat(const Vec3& a, const Vec3& b) { return std::hypot(a.x - b.x, a.y - b.y); }
}

Skirmish::Skirmish(const World& world, std::shared_ptr<const Ways> ways, const std::array<Spot, 2>& ends) : Deathmatch(world, std::move(ways), ends[0].pos, 1), ends_(ends) {}

DrillPlace Skirmish::place() {
    DrillPlace p = Deathmatch::place(1);
    p.heals = false;
    p.bots.heals = false;
    p.bots.respawn = 0;
    p.bots.corpse = 20;
    return p;
}

void Skirmish::reset(unsigned seed) {
    Deathmatch::reset(seed);
    won_[0] = won_[1] = drawn_ = 0;
    end_ = int(rng_() & 1);
    begin();
}

void Skirmish::nextRound() {
    end_ = 1 - end_;
    begin();
}

void Skirmish::arm(BotGun gun) {
    gun_ = gun;
    if (phase_ == Phase::Ready)
        for (Mind& m : minds_) m.gun = gun;
}

void Skirmish::begin() {
    phase_ = Phase::Ready;
    wait_ = round() == 1 ? kFirst : kReady;
    left_ = kRound;
    since_ = sinceEnd_ = 0;
    me_.out = false;
    me_.since = me_.steps = 0;
    me_.streak = 0;
    me_.from.clear();
    for (Body& b : bodies_) b.out = true, b.streak = 0, b.from.clear();
}

void Skirmish::finish(int who) {
    if (phase_ == Phase::Over) return;
    phase_ = Phase::Over;
    since_ = 0;
    last_ = who;
    if (who < 2) won_[who]++;
    else drawn_++;
}

void Skirmish::playerDied() {
    Deathmatch::playerDied();
    if (phase_ == Phase::Live) finish(1);
}

void Skirmish::died(size_t which) {
    Deathmatch::died(which);
    if (phase_ == Phase::Live) finish(0);
}

void Skirmish::tick(float dt) {
    thought_ = false;
    if (wait_ > 0) {
        wait_ = std::max(0.f, wait_ - dt);
        if (wait_ <= 0) phase_ = Phase::Live;
        return;
    }
    if (ended_) {
        sinceEnd_ += dt;
        return;
    }
    for (Body& b : bodies_)
        if (b.out) b.since += dt;
    if (me_.out) me_.since += dt;
    for (Mind& m : minds_)
        for (Memory& o : m.of) o.seen = std::min(o.seen + dt, kNever), o.heard = std::min(o.heard + dt, kNever);
    if (phase_ == Phase::Over) {
        since_ += dt;
        if (since_ > kAfter && (won_[0] >= kToWin || won_[1] >= kToWin)) ended_ = true;
        return;
    }
    left_ = std::max(0.f, left_ - dt);
    if (told())
        for (Mind& m : minds_)
            if (Memory& o = m.of[placeOf(kPlayer)]; o.seen > 1 && o.heard > 1.5f) o.at = me_.feet, o.way = {}, o.heard = 0;
    if (left_ <= 0) finish(2);
}

std::optional<Vec3> Skirmish::appear(size_t which, const std::vector<Bot>&, const Vec3&) {
    if (which >= minds_.size() || phase_ != Phase::Ready || ended_) return {};
    const Vec3 at = ends_[size_t(1 - end_)].pos;
    arrives(which, at, gun_);
    return at;
}

void Skirmish::prepare(size_t which, Bot& b, float dt) {
    const bool first = which < minds_.size() && !minds_[which].placed;
    Deathmatch::prepare(which, b, dt);
    if (!first) return;
    // it looks into the arena
    b.yaw = b.gaze = b.motion.look = b.motion.feet = ends_[size_t(1 - end_)].yaw;
    b.before = b.motion;
}

// Nobody knows where the other goes: first towards the middle by one of the sides, and from then on to wherever it was not yet.
void Skirmish::roam(Mind& m, const Vec3& feet) {
    const Vec3& theirs = ends_[size_t(end_)].pos;
    const Vec3 middle = (ends_[0].pos + ends_[1].pos) * .5f;
    constexpr int kTries = 14;
    std::vector<std::pair<float, Vec3>> all;
    for (int n = 0; n < kTries && !main_.empty(); n++) {
        const Vec3& p = ways_->at(main_[rng_() % main_.size()]);
        const float away = flat(p, feet);
        if (away < 350) continue;
        const float wants = m.bold * flat(p, left_ > kRound - 12 ? middle : theirs) * .6f;
        all.emplace_back(wants + between(0, 700), p);
    }
    std::sort(all.begin(), all.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
    for (const auto& [cost, p] : all)
        if (go(m, feet, p, Does::Roams)) return;
    hold(m, between(.4f, .9f));
}

Drill::News Skirmish::news() const {
    if (phase_ != Phase::Over) return {};
    const std::string score = std::to_string(won_[0]) + " - " + std::to_string(won_[1]);
    if (ended_) return {won_[0] > won_[1] ? "VICTORY" : "DEFEAT", score, won_[0] > won_[1], sinceEnd_, kShown - sinceEnd_};
    return {last_ == 0 ? "WON" : last_ == 1 ? "LOST" : "DRAW", last_ == 2 ? "TIME OUT" : score, last_ == 0, since_, kAfter - since_};
}
