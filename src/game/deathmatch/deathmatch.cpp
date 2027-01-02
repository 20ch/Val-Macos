#include "game/deathmatch/deathmatch.h"
#include <algorithm>
#include <cmath>
#include <queue>

namespace {
    constexpr float kShield = 5;
    constexpr float kEyes = 165, kHead = 150, kChest = 100, kView = .98f;  // cm; half of what one sees ahead, in radians
    float flat(const Vec3& a, const Vec3& b) { return std::hypot(a.x - b.x, a.y - b.y); }
    float away(const Vec3& v) { return std::sqrt(dot(v, v)); }
    float side(const Vec3& from, const Vec3& to) { return std::atan2(to.y - from.y, to.x - from.x); }
    float apart(float a, float b) { return std::fabs(std::remainder(a - b, 6.2831853f)); }
    Vec3 up(float h) { return {0, 0, h}; }
    bool isClose(BotGun g) {
        return g == BotGun::Shorty || g == BotGun::Bucky || g == BotGun::Judge || g == BotGun::Spectre || g == BotGun::Stinger || g == BotGun::Frenzy;
    }
    // what people bring to a deathmatch, of each 100
    BotGun drawnOf(unsigned luck) {
        static constexpr std::pair<unsigned, BotGun> kShares[]{{38, BotGun::Vandal}, {70, BotGun::Phantom}, {77, BotGun::Sheriff}, {83, BotGun::Operator},
            {88, BotGun::Guardian}, {92, BotGun::Spectre}, {94, BotGun::Ghost}, {96, BotGun::Bulldog}, {97, BotGun::Marshal}, {98, BotGun::Outlaw}, {99, BotGun::Judge}, {100, BotGun::Odin}};
        for (const auto& [until, gun] : kShares)
            if (luck < until) return gun;
        return BotGun::Vandal;
    }
}

BotGun Deathmatch::drawnGun() { return drawnOf(rng_() % 100); }

Deathmatch::Deathmatch(const World& world, std::shared_ptr<const Ways> ways, const Vec3& start, int bots) : world_(&world), ways_(std::move(ways)) {
    if (!ways_ || ways_->empty()) {
        auto own = std::make_shared<Ways>();
        own->find(world, {start});
        ways_ = own;
    }
    const size_t n = ways_->size();
    minds_.resize(size_t(std::clamp(bots, 1, kMostBots)));
    bodies_.resize(minds_.size());
    // a ledge one only falls from, or a hole with no way out, is no place to send anybody
    const int first = ways_->nearest(start);
    if (first < 0) return;
    std::vector<std::vector<int>> back(n);
    for (size_t i = 0; i < n; i++)
        for (int k : ways_->around(int(i))) back[size_t(k)].push_back(int(i));
    const auto reach = [&](auto next) {
        std::vector<char> in(n, 0);
        std::vector<int> all{first};
        in[size_t(first)] = 1;
        for (size_t i = 0; i < all.size(); i++)
            for (int k : next(all[i]))
                if (!in[size_t(k)]) in[size_t(k)] = 1, all.push_back(k);
        return in;
    };
    const auto goes = reach([&](int i) -> const std::vector<int>& { return ways_->around(i); });
    const auto comes = reach([&](int i) -> const std::vector<int>& { return back[size_t(i)]; });
    for (size_t i = 0; i < n; i++)
        if (goes[i] && comes[i]) main_.push_back(int(i));
    isMain_.assign(n, 0);
    for (int i : main_) isMain_[size_t(i)] = 1;
    // with room around, and far from each other
    constexpr float kApart = 700;
    constexpr size_t kRoom = 7;
    std::vector<int> order = main_;
    std::shuffle(order.begin(), order.end(), std::mt19937{5});
    for (int i : order) {
        const Vec3& p = ways_->at(i);
        if (ways_->around(i).size() < kRoom) continue;
        if (std::any_of(spots_.begin(), spots_.end(), [&](const Vec3& s) { return away(s - p) < kApart; })) continue;
        spots_.push_back(p);
    }
}

DrillPlace Deathmatch::place(int bots) {
    DrillPlace p;
    p.bots.living = std::clamp(bots, 1, kMostBots);
    p.bots.everyone = true;
    p.bots.lifelike = true;
    p.bots.hears = false;  // each one hears by itself
    p.bots.respawn = 3;
    p.bots.corpse = 2.5f;
    p.bots.reaction = .6f;
    p.bots.head = .26f;
    return p;
}

void Deathmatch::reset(unsigned seed) {
    rng_.seed(seed);
    wait_ = kCountdown;
    left_ = kSeconds;
    sinceEnd_ = 0;
    ended_ = false;
    me_ = {};
    me_.out = false;
    lately_.clear();
    for (Body& b : bodies_) b = {};
    for (Mind& m : minds_) {
        m = {};
        // some are better than others, and some like to fight more
        m.talent = between(.82f, 1.22f);
        m.bold = between(.25f, .95f);
        m.of.resize(minds_.size() + 1);
    }
}

std::vector<Deathmatch::Standing> Deathmatch::table() const {
    constexpr float kOfKill = 136;  // besides the damage, as the scores of a deathmatch of the game come to
    const auto line = [&](int who, int agent, const Body& b) { return Standing{who, agent, b.kills, b.deaths, b.assists, b.best, int(b.damage + kOfKill * float(b.kills)), !b.out}; };
    std::vector<Standing> r{line(kPlayer, -1, me_)};
    for (size_t i = 0; i < bodies_.size(); i++) r.push_back(line(int(i), minds_[i].agent, bodies_[i]));
    std::stable_sort(r.begin(), r.end(), [](const Standing& a, const Standing& b) { return a.kills != b.kills ? a.kills > b.kills : a.score > b.score; });
    return r;
}

int Deathmatch::rank() const {
    const auto all = table();
    return 1 + int(std::find_if(all.begin(), all.end(), [](const Standing& s) { return s.who == kPlayer; }) - all.begin());
}

std::optional<std::pair<int, int>> Deathmatch::score() const {
    int best = 0;
    for (const Body& b : bodies_) best = std::max(best, b.kills);
    return std::pair{me_.kills, best};
}

Drill::News Deathmatch::news() const {
    if (!ended_) return {};
    const int place = rank();
    static constexpr const char* kEnds[] = {"TH", "ST", "ND", "RD"};
    return {place == 1 ? "VICTORY" : "DEFEAT", std::to_string(place) + kEnds[place < 4 ? place : 0] + " PLACE", place == 1, sinceEnd_, kShown - sinceEnd_};
}

Command Deathmatch::steer(Command c) const {
    if (!holds()) return c;
    c.forward = c.side = 0;
    c.jump = false;
    return c;
}

void Deathmatch::wound(int by, int who, float taken) {
    if (ended_ || by == who) return;
    body(by).damage += taken;
    std::vector<float>& from = body(who).from;
    from.resize(minds_.size() + 1);
    from[placeOf(by)] += taken;
}

void Deathmatch::kill(int by, int who) {
    Body &killer = body(by), &victim = body(who);
    constexpr float kHelps = 50;
    for (size_t k = 0; k < victim.from.size(); k++)
        if (k != placeOf(by) && victim.from[k] >= kHelps) (k < bodies_.size() ? bodies_[k] : me_).assists++;
    victim.from.clear();
    victim.deaths++;
    victim.streak = 0;
    victim.time = 0;
    victim.out = true;
    victim.since = 0;
    for (Mind& m : minds_) {
        m.of[placeOf(who)] = {};
        if (m.foe == who) m.foe = -2;
    }
    if (by == who) return;
    killer.kills++;
    killer.best = std::max(killer.best, ++killer.streak);
    if (!hasRounds()) {
        static constexpr float kSeconds[]{4, 6, 8, 12, 8, 6, 4};  // after the first kill, the second... MakeTimeToAdd
        killer.time = killer.whole = kSeconds[size_t(std::min(killer.streak, 7)) - 1];
    }
    scored(by);
}

void Deathmatch::struck(size_t which, int by, float taken, bool killed) {
    wound(by, int(which), taken);
    Mind& m = minds_[which];
    m.hurt = 0;
    m.hurtBy = by;
    // it feels where it came from, more or less
    Memory& o = m.of[placeOf(by)];
    if (o.seen > .3f) {
        const float off = flat(body(by).feet, bodies_[which].feet) * .12f;
        o.at = body(by).feet + Vec3{between(-off, off), between(-off, off), 0};
        o.way = {};
        o.heard = 0;
    }
    if (killed && !ended_) kill(by, int(which));
}

void Deathmatch::died(size_t which) {
    bodies_[which].out = true;
    bodies_[which].since = 0;
}

void Deathmatch::playerKilled(int by) {
    if (!ended_) kill(by, kPlayer);
}

void Deathmatch::playerDied() { me_.out = true, me_.since = 0; }

void Deathmatch::playerBack() {
    me_.out = false;
    me_.since = 0;
    me_.shield = kShield;
}

void Deathmatch::confine(Player& p) {
    me_.feet = p.pos;
    me_.vel = p.vel;
    me_.eye = p.eye;
    const bool runs = !me_.out && p.onGround && horizontalSpeed(p) > 400;
    me_.steps -= kStep;
    if (runs && me_.steps <= 0) me_.steps = .35f, noise(kPlayer, p.pos, 2200);
}

void Deathmatch::heard(const Vec3& from) {
    me_.shield = 0;
    noise(kPlayer, from - up(kEyes), 4500);
}

void Deathmatch::fired(size_t which, BotGun gun, const Vec3& from) {
    bodies_[which].shield = 0;
    const bool silenced = gun == BotGun::Phantom || gun == BotGun::Ghost || gun == BotGun::Spectre;
    noise(int(which), from - up(kEyes), silenced ? 3000.f : 4500.f);
}

// The farther, the less sure of the place. Who is fighting hears nothing else.
void Deathmatch::noise(int who, const Vec3& at, float reach) {
    constexpr float kFloor = 600;
    for (size_t i = 0; i < minds_.size(); i++) {
        if (int(i) == who || bodies_[i].out || !areFoes(int(i), who)) continue;
        const float far = flat(bodies_[i].feet, at);
        if (far > reach || std::fabs(bodies_[i].feet.z - at.z) > kFloor) continue;
        Memory& o = minds_[i].of[placeOf(who)];
        if (o.seen < .5f || o.heard < .3f) continue;
        const float off = far * .1f;
        o.at = at + Vec3{between(-off, off), between(-off, off), 0};
        o.way = {};
        o.heard = 0;
    }
}

void Deathmatch::tick(float dt) {
    thought_ = false;
    if (wait_ > 0) {
        wait_ = std::max(0.f, wait_ - dt);
        return;
    }
    if (ended_) {
        sinceEnd_ += dt;
        return;
    }
    left_ = std::max(0.f, left_ - dt);
    if (left_ <= 0) ended_ = true;
    if (me_.out) me_.since += dt;
    for (Body& b : bodies_)
        if (b.out) b.since += dt;
    runs(me_, dt);
    for (Body& b : bodies_) runs(b, dt);
    for (Mind& m : minds_)
        for (Memory& o : m.of) o.seen = std::min(o.seen + dt, kNever), o.heard = std::min(o.heard + dt, kNever);
}

void Deathmatch::runs(Body& b, float dt) {
    if (b.out || hasRounds()) return;
    // it goes on for a moment after the first step
    constexpr float kGoes = .4f;
    b.shield = std::max(0.f, b.shield - dt);
    if (std::hypot(b.vel.x, b.vel.y) > 1) b.shield = std::min(b.shield, kGoes);
    if (b.time > 0 && (b.time -= dt) <= 0) b.time = 0, b.streak = 0;
}

// The place farthest from everybody, and out of their sight; not where somebody has just come back.
std::optional<Vec3> Deathmatch::quiet(const std::vector<Vec3>& others) {
    if (spots_.empty()) return {};
    constexpr int kTries = 24;
    constexpr float kEnough = 2600;
    float best = -1e9f;
    Vec3 r;
    for (int n = 0; n < kTries; n++) {
        const Vec3& p = spots_[rng_() % spots_.size()];
        float near = kEnough, worth = 0;
        for (const Vec3& o : others) {
            const float far = away(o - p);
            near = std::min(near, far);
            if (far < 6000 && world_->sees(o + up(kEyes), p + up(kHead))) worth -= 1800 + (6000 - far) * .3f;
        }
        for (const Vec3& l : lately_)
            if (away(l - p) < 900) worth -= 900;
        constexpr float kOnTop = 900;
        if (near < kOnTop) worth -= 9000;
        worth += near + between(0, 500);
        if (worth > best) best = worth, r = p;
    }
    lately_.push_back(r);
    if (lately_.size() > 5) lately_.erase(lately_.begin());
    return r;
}

std::optional<Deathmatch::Spot> Deathmatch::playerSpot() {
    std::vector<Vec3> others;
    for (const Body& b : bodies_)
        if (!b.out) others.push_back(b.feet);
    const auto at = quiet(others);
    if (!at) return {};
    return Spot{*at, side(*at, open(*at + up(kEyes)))};
}

std::optional<Vec3> Deathmatch::appear(size_t which, const std::vector<Bot>& list, const Vec3& eye) {
    if (ended_ || which >= minds_.size()) return {};
    std::vector<Vec3> others;
    for (const Bot& b : list)
        if (b.alive) others.push_back(b.j.pos);
    if (!me_.out) others.push_back(eye - up(kEyes));
    const auto at = quiet(others);
    if (!at) return {};
    arrives(which, *at, drawnGun());
    return at;
}

// Another life: it knows nothing of the one before.
void Deathmatch::arrives(size_t which, const Vec3& at, BotGun gun) {
    Mind& m = minds_[which];
    Mind fresh;
    fresh.agent = m.agent;
    fresh.talent = m.talent;
    fresh.bold = m.bold;
    fresh.of.resize(minds_.size() + 1);
    fresh.gun = gun;
    fresh.thinks = between(0, .1f);
    fresh.glances = between(1, 3);
    fresh.hand.begin(rng_);
    m = std::move(fresh);
    Body& b = bodies_[which];
    b.out = false;
    b.since = 0;
    b.feet = at;
    b.vel = {};
    b.shield = b.deaths ? kShield : 0;
}

Vec3 Deathmatch::open(const Vec3& eyes) const {
    constexpr int kSides = 16;
    constexpr float kFar = 4000;
    float best = 0;
    Vec3 r = eyes + Vec3{kFar, 0, 0};
    for (int k = 0; k < kSides; k++) {
        const float g = float(k) * 6.2831853f / kSides;
        const Vec3 to = eyes + Vec3{std::cos(g) * kFar, std::sin(g) * kFar, 0};
        const RayHit wall = world_->raycast(eyes, to);
        if (const float far = wall.found ? wall.t : 1; far > best) best = far, r = eyes + (to - eyes) * far;
    }
    return r;
}

bool Deathmatch::go(Mind& m, const Vec3& from, const Vec3& to, Does does, float most) {
    const auto path = ways_->walk(*world_, from, to, most);
    if (path.size() < 2) return false;
    SpikeRun run;
    if (!run.begin(path, side(path[path.size() - 2], path.back()))) return false;
    m.run = run;
    m.runs = true;
    m.goal = to;
    m.does = does;
    m.since = 0;
    m.quiet = false;
    return true;
}

void Deathmatch::hold(Mind& m, float seconds, std::optional<Vec3> at) {
    m.runs = false;
    m.does = Does::Holds;
    m.holds = seconds;
    m.since = 0;
    m.hasLook = at.has_value();
    if (at) m.looks = *at;
}

// Somewhere not too near, and rather where the shots come from than where nothing happens.
void Deathmatch::roam(Mind& m, const Vec3& feet) {
    constexpr int kTries = 8;
    std::vector<std::pair<float, Vec3>> all;
    for (int n = 0; n < kTries && !spots_.empty(); n++) {
        const Vec3& p = spots_[rng_() % spots_.size()];
        const float far = flat(p, feet);
        if (far < 900) continue;
        float worth = -std::fabs(far - 2600) * .4f + between(0, 900);
        for (const Memory& o : m.of)
            if (o.heard < 8) worth += std::max(0.f, 2500 - flat(o.at, p)) * m.bold * .5f;
        all.emplace_back(worth, p);
    }
    std::sort(all.begin(), all.end(), [](const auto& a, const auto& b) { return a.first > b.first; });
    for (const auto& [worth, p] : all)
        if (go(m, feet, p, Does::Roams)) return;
    hold(m, between(.5f, 1));
}

// Not straight to it: to somewhere near with that place in sight, from the side that costs less to get to.
bool Deathmatch::hunt(Mind& m, const Vec3& feet, const Vec3& at) {
    constexpr int kTries = 28, kBest = 2;
    std::vector<std::pair<float, Vec3>> posts;
    for (int n = 0; n < kTries && !main_.empty(); n++) {
        const Vec3& p = ways_->at(main_[rng_() % main_.size()]);
        const float far = flat(p, at);
        if (far < 250 || far > 1700 || std::fabs(p.z - at.z) > 500) continue;
        if (!world_->sees(p + up(kEyes), at + up(kHead))) continue;
        posts.emplace_back(flat(p, feet) + between(0, 500), p);
    }
    std::sort(posts.begin(), posts.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
    for (size_t k = 0; k < posts.size() && k < kBest; k++)
        if (go(m, feet, posts[k].second, Does::Hunts, 5000)) {
            m.looks = at + up(kHead);
            m.hasLook = true;
            return true;
        }
    if (!go(m, feet, at, Does::Hunts, 5000)) return false;
    m.looks = at + up(kHead);
    m.hasLook = true;
    return true;
}

// The nearest place by foot that cannot be seen from there.
bool Deathmatch::hide(Mind& m, const Vec3& feet, const Vec3& from) {
    constexpr size_t kMost = 220;
    constexpr float kFar = 900;
    const int first = ways_->nearest(feet);
    if (first < 0) return false;
    std::vector<int> all{first};
    for (size_t i = 0; i < all.size() && all.size() < kMost; i++)
        for (int k : ways_->around(all[i]))
            if (flat(ways_->at(k), feet) < kFar && std::find(all.begin(), all.end(), k) == all.end()) all.push_back(k);
    for (int i : all) {
        const Vec3& p = ways_->at(i);
        if (flat(p, feet) < 60 || world_->sees(from, p + up(kHead)) || world_->sees(from, p + up(kChest))) continue;
        if (!go(m, feet, p, Does::Hides, 1600)) continue;
        m.looks = from;
        m.hasLook = true;
        m.hides = 4;
        return true;
    }
    return false;
}

// Who is in its sight now. Each pair costs one or two rays: it is done some times per second.
void Deathmatch::look(size_t which, const Bot& b) {
    Mind& m = minds_[which];
    const Vec3 eyes = b.j.pos + up(kEyes);
    constexpr float kNear = 180, kFar = 9000;
    for (int who = kPlayer; who < int(bodies_.size()); who++) {
        if (who == int(which) || !areFoes(int(which), who)) continue;
        const Body& o = body(who);
        Memory& k = m.of[placeOf(who)];
        k.inSight = false;
        if (o.out || (who >= 0 && !minds_[size_t(who)].placed)) continue;
        const Vec3 d = o.feet - b.j.pos;
        const float far = away(d);
        if (far > kFar || (far > kNear && apart(std::atan2(d.y, d.x), b.yaw) > kView)) continue;
        if (!world_->sees(eyes, o.feet + up(o.eye)) && !world_->sees(eyes, o.feet + up(kChest))) continue;
        k.inSight = true;
        k.at = o.feet;
        k.way = {o.vel.x, o.vel.y, 0};
        k.seen = 0;
    }
}

// Who it fights: the one in front of it, unless another is much closer, or is the one that is hitting it.
void Deathmatch::choose(size_t which, Bot& b) {
    Mind& m = minds_[which];
    int best = -2;
    float least = 1e9f;
    for (int who = kPlayer; who < int(bodies_.size()); who++) {
        if (who == int(which) || !m.of[placeOf(who)].inSight) continue;
        float cost = flat(body(who).feet, b.j.pos) + 900 * apart(side(b.j.pos, body(who).feet), b.yaw);
        if (who == m.foe) cost *= .55f;
        if (who == m.hurtBy && m.hurt < 1) cost *= .6f;
        // who looks this way is the danger
        if (apart(side(body(who).feet, b.j.pos), body(who).yaw) < .35f) cost *= .8f;
        if (cost < least) least = cost, best = who;
    }
    if (best == -2 || best == m.foe) return;
    m.foe = best;
    b.foe = best;
    b.seesPlayer = true;
    b.tSees = 0;
    b.shooting = false;
    b.knew = false;
    b.guesses = 0;
    m.hand.begin(rng_);
    m.swings = between(0, 1) < .4f ? between(.25f, .6f) : between(0, .2f);
}

void Deathmatch::think(size_t which, Bot& b) {
    Mind& m = minds_[which];
    const Vec3 feet = b.j.pos;
    const Memory* foe = m.foe >= -1 ? &m.of[placeOf(m.foe)] : nullptr;
    const bool sees = foe && foe->inSight, hurt = b.life < 60;
    // a fight it is losing, or with nothing to shoot: behind something, and back
    if (sees && m.does != Does::Hides && m.hides <= 0) {
        const bool empty = b.reloading && flat(feet, foe->at) > 350;
        if ((empty || (hurt && m.hurt < .5f && between(0, 1) > m.bold)) && hide(m, feet, foe->at + up(kEyes))) return;
    }
    // somebody in the way, or nowhere to go: it turns and fights
    if (m.does == Does::Hides && m.runs && (m.run.stuck() || m.since > 2.5f || (sees && flat(feet, foe->at) < 250))) hold(m, .5f);
    if (sees) {
        // right behind it, or out of the corner of the eye
        if (!b.aware) m.looks = foe->at + up(kHead), m.hasLook = true;
        return;
    }
    if (foe && foe->seen > 1.6f) {
        // gone: after them, or the aim stays where they went
        const Vec3 at = foe->at + foe->way * .4f;
        const bool goes = chases(m, at) && between(0, 1) < .25f + .6f * m.bold - (hurt ? .35f : 0);
        m.foe = -2;
        if (m.does == Does::Hides) return;
        if (!b.reloading && goes && hunt(m, feet, at)) return;
        return hold(m, between(.8f, 2.2f), at + up(kHead));
    }
    if (foe) return;

    // with nobody around, a full magazine
    float nearest = kNever;
    for (const Memory& o : m.of) nearest = std::min({nearest, o.seen, o.heard});
    if (!b.reloading && nearest > 1.2f) b.reloads = true;

    // the freshest thing it heard
    const Memory* news = nullptr;
    for (const Memory& o : m.of)
        if (o.heard < .6f && o.heard < o.seen && (!news || flat(o.at, feet) < flat(news->at, feet))) news = &o;
    if (m.hurt < .4f && m.hurtBy >= -1) news = &m.of[placeOf(m.hurtBy)];
    if (news && m.does != Does::Hides) {
        const float far = flat(news->at, feet);
        const bool busy = m.does == Does::Hunts && m.since < 2.5f && flat(m.looks, news->at) < 900;
        if (m.hurt < .4f || far < 900) {
            // right here: turns to it, whatever it was doing
            m.looks = news->at + up(kHead);
            m.hasLook = true;
            if (!m.runs || m.hurt < .4f) {
                if (m.hurt < .4f && hurt && m.hides <= 0 && hide(m, feet, news->at + up(kEyes))) return;
                return hold(m, between(.7f, 1.6f), m.looks);
            }
        } else if (!busy && m.does != Does::Holds && far < 3200 && m.since > 1 && chases(m, news->at)) {
            const float luck = between(0, 1);
            if (luck < .1f + .35f * m.bold) {
                if (hunt(m, feet, news->at)) return;
            } else if (luck < .3f) return hold(m, between(1, 2.5f), towards(*world_, feet + up(kEyes), news->at + up(kHead)));
        }
    }
    if (m.runs && (m.run.stuck() || m.since > 22)) return roam(m, feet);
    if (m.runs && !m.run.there()) {
        // the last steps are not to be heard
        m.quiet = m.does == Does::Hunts && flat(m.goal, feet) < 700 && m.bold < .75f;
        return;
    }
    if (m.runs) {
        // got there
        if (m.does == Does::Hunts) return hold(m, between(.8f, 2), m.looks);
        if (m.does == Does::Hides) return hold(m, b.reloading ? between(1.2f, 2.2f) : between(.4f, 1.2f), m.looks);
        if (between(0, 1) < .34f - .2f * m.bold) return hold(m, between(1.2f, 3.6f), open(feet + up(kEyes)));
        return roam(m, feet);
    }
    if (m.does == Does::Holds && m.since < m.holds) return;
    if (m.does == Does::Holds && m.hasLook && between(0, 1) < .3f * m.bold && chases(m, m.looks - up(kHead)) && hunt(m, feet, m.looks - up(kHead))) return;
    roam(m, feet);
}

// On its way it keeps the aim where its path goes out of sight, which is where somebody would come from; and now and then it looks to a side.
void Deathmatch::watchWay(size_t which, const Bot& b) {
    Mind& m = minds_[which];
    const Vec3 eyes = b.j.pos + up(kEyes);
    if (!m.runs) return;
    if (m.does == Does::Hunts && flat(b.j.pos, m.looks) < 1600 && world_->sees(eyes, m.looks)) return;  // already sees the place
    if (m.glance > 0) {
        m.looks = m.aside;
        m.hasLook = true;
        return;
    }
    const float ahead = m.run.faces(b.j.pos);
    constexpr float kEach = 150, kUntil = 2200;
    Vec3 at = eyes + Vec3{std::cos(ahead) * 600, std::sin(ahead) * 600, 0};
    float walked = 0;
    Vec3 from = b.j.pos;
    bool hidden = false;
    for (const Vec3& p : m.run.left()) {
        const float leg = flat(from, p);
        for (float d = kEach; d < leg && !hidden && walked + d < kUntil; d += kEach) {
            const Vec3 q = from + (p - from) * (d / leg) + up(kHead);
            if (!world_->sees(eyes, q)) hidden = true;
            else if (flat(q, eyes) > 250) at = q;
        }
        walked += leg;
        from = p;
        if (hidden || walked > kUntil) break;
    }
    m.looks = at;
    m.hasLook = true;
    if (m.does == Does::Hides || m.glances > 0) return;
    // an opening to a side
    m.glances = between(1.4f, 3.6f);
    float best = 700;
    for (int k = 0; k < 6; k++) {
        const float g = ahead + between(.9f, 2.3f) * (rng_() & 1 ? 1.f : -1.f);
        const Vec3 to = eyes + Vec3{std::cos(g) * 3000, std::sin(g) * 3000, 0};
        const RayHit wall = world_->raycast(eyes, to);
        if (const float far = (wall.found ? wall.t : 1) * 3000; far > best) best = far, m.aside = eyes + (to - eyes) * (far / 3000), m.glance = .45f;
    }
}

void Deathmatch::prepare(size_t which, Bot& b, float dt) {
    if (which >= minds_.size()) return;
    Mind& m = minds_[which];
    Body& o = bodies_[which];
    o.feet = b.j.pos;
    o.vel = b.j.vel;
    o.yaw = b.yaw;
    o.steps -= dt;
    b.gun = m.gun;
    b.talent = m.talent;
    b.tCalled = 0;
    if (m.agent < 0) m.agent = b.agent;
    if (!m.placed) {
        m.placed = true;
        b.yaw = b.gaze = b.motion.look = b.motion.feet = side(b.j.pos, open(b.j.pos + up(kEyes)));
        b.before = b.motion;
        b.seesPlayer = false;
        b.foe = -1;
    }
    if (wait_ > 0 || ended_) {
        b.dozes = b.holdsFire = true;
        b.seesPlayer = b.aware = false;
        b.faces = b.yaw;
        b.nods = 0;
        return;
    }
    if (b.j.onGround && horizontalSpeed(b.j) > 400 && o.steps <= 0) o.steps = .35f, noise(int(which), b.j.pos, 2200);
    if (busy(which)) {
        b.holdsFire = true;
        return;
    }
    for (float* t : {&m.thinks, &m.glances, &m.glance, &m.hides}) *t -= dt;
    m.since += dt;
    m.hurt = std::min(m.hurt + dt, kNever);
    // one at a time: what some of these cost is not to fall on the same step
    if (m.thinks <= 0 && !std::exchange(thought_, true)) {
        m.thinks = .1f;
        const int point = ways_->nearest(b.j.pos);
        m.astray = point >= 0 && isMain_[size_t(point)] ? 0 : m.astray + m.thinks;
        look(which, b);
        choose(which, b);
        think(which, b);
        if (m.foe < -1 || b.aware) watchWay(which, b);
    }
    b.foe = m.foe >= -1 ? m.foe : b.foe;
    b.dozes = m.foe < -1;
    if (b.dozes) b.seesPlayer = false;
    const bool fights = b.fights();
    m.lost = fights ? 0 : m.lost + dt;
    if (fights) m.swings -= dt;
    if (m.lost > .5f) m.hand.calm();
    m.fights = fights;

    const Vec3 eyes = b.j.pos + up(kEyes), d = m.hasLook ? m.looks - eyes : Vec3{std::cos(b.yaw), std::sin(b.yaw), 0} * 500;
    b.faces = std::atan2(d.y, d.x);
    b.nods = std::clamp(std::atan2(d.z, std::max(120.f, std::hypot(d.x, d.y))), -.7f, .7f);
    const float far = m.foe >= -1 ? flat(body(m.foe).feet, b.j.pos) : 1e9f;
    const bool sprays = isClose(b.gun) && far < 900;  // these are made to be shot on the move
    b.zoomed = isSniper(b.gun) && (fights || (m.does == Does::Holds && m.hasLook)) && horizontalSpeed(b.j) < 60;
    b.holdsFire = !b.j.onGround || (!sprays && horizontalSpeed(b.j) > 60) || (m.does == Does::Hides && m.runs);
}

bool Deathmatch::arrived(size_t which, const Bot&) {
    constexpr float kLost = 5;
    if (which >= minds_.size() || minds_[which].astray < kLost) return false;
    died(which);
    return true;
}

Command Deathmatch::drive(size_t which, const Bot& b, float dt) {
    Command still;
    still.yaw = b.yaw;
    if (which >= minds_.size() || wait_ > 0 || ended_ || busy(which)) return still;
    Mind& m = minds_[which];
    if (m.runs && m.does == Does::Hides) return m.run.move(b, dt);
    if (m.fights && b.j.onGround) {
        const float far = m.foe >= -1 ? flat(body(m.foe).feet, b.j.pos) : 1e9f;
        if (isClose(b.gun) && far > 300 && far < 1400 && m.runs) return m.run.move(b, dt);
        if (m.swings > 0 && m.runs) return m.run.move(b, dt);
        return m.hand.fight(b, *world_, false, dt);
    }
    if (!m.runs || m.run.there()) return still;
    Command c = m.run.move(b, dt);
    c.walk |= m.quiet;
    return c;
}
