#include "game/spike_match/spike_match.h"
#include <algorithm>
#include <cmath>

namespace {
    constexpr float kEyes = 165, kHead = 150, kChest = 100;
    float flat(const Vec3& a, const Vec3& b) { return std::hypot(a.x - b.x, a.y - b.y); }
    float side(const Vec3& from, const Vec3& to) { return std::atan2(to.y - from.y, to.x - from.x); }
    Vec3 up(float h) { return {0, 0, h}; }
}

DrillPlace SpikeMatch::place() {
    DrillPlace p;
    p.heals = false;
    p.bots.living = kBots;
    p.bots.allies = kAllies;
    p.bots.everyone = true;
    p.bots.lifelike = true;
    p.bots.heals = false;
    p.bots.hears = false;
    p.bots.respawn = 0;
    p.bots.corpse = 20;  // until the next round
    p.bots.reaction = .6f;
    p.bots.head = .24f;
    return p;
}

SpikeMatch::SpikeMatch(const World& world, std::shared_ptr<const Ways> ways, const std::vector<Spot>& starts, const std::vector<BombSite>& sites)
    : Deathmatch(world, std::move(ways), starts.empty() ? Vec3{} : starts[0].pos, kBots) {
    tasks_.resize(kBots);
    if (starts.size() < 2) return;
    // two groups, far from each other: the attackers are the ones who have farther to go
    size_t far = 0;
    for (size_t k = 0; k < starts.size(); k++)
        if (flat(starts[k].pos, starts[0].pos) > flat(starts[far].pos, starts[0].pos)) far = k;
    std::vector<std::pair<Vec3, float>> group[2];
    for (const Spot& s : starts) group[flat(s.pos, starts[0].pos) > flat(s.pos, starts[far].pos)].push_back({s.pos, s.yaw});
    float walks[2]{};
    for (const BombSite& b : sites)
        for (int g = 0; g < 2; g++) walks[g] += flat(group[g][0].first, (b.from + b.to) * .5f);
    const int attacks = walks[0] > walks[1] ? 0 : 1;
    starts_[0] = group[attacks];
    starts_[1] = group[1 - attacks];

    std::vector<Site> all;
    for (const BombSite& b : sites) {
        const std::string letter = b.name.substr(0, 1);
        auto s = std::find_if(all.begin(), all.end(), [&](const Site& q) { return q.letter == letter; });
        if (s == all.end()) s = all.insert(all.end(), Site{letter, {}, {}, {}, {}, {}});
        s->boxes.push_back(b);
    }
    for (Site& s : all) {
        if (sites_.size() >= 4) break;
        constexpr size_t kRoom = 7;
        for (const int i : main_)
            if (const Vec3& p = ways_->at(i); s.holds(p) && ways_->around(i).size() >= kRoom) s.plants.push_back(p);
        if (s.plants.empty()) continue;
        Vec3 mean;
        for (const Vec3& p : s.plants) mean = mean + p;
        mean = mean * (1 / float(s.plants.size()));
        s.middle = *std::min_element(s.plants.begin(), s.plants.end(), [&](const Vec3& a, const Vec3& c) { return flat(a, mean) < flat(c, mean); });
        std::vector<int> order = main_;
        std::shuffle(order.begin(), order.end(), std::mt19937{unsigned(7 + sites_.size())});
        for (const int i : order) {
            const Vec3& p = ways_->at(i);
            const float away = flat(p, s.middle);
            if (away < 250 || away > 1900 || std::fabs(p.z - s.middle.z) > 500 || ways_->around(i).size() < 4) continue;
            if (!world.sees(p + up(kEyes), s.middle + up(kChest))) continue;
            s.guards.push_back(p);
            if (s.guards.size() >= 70) break;
        }
        s.comes = ways_->walk(world, starts_[0][0].first, s.middle, 40000);
        if (!s.guards.empty()) sites_.push_back(std::move(s));
    }
}

int SpikeMatch::alive(bool mine) const {
    int n = mine && !me_.out ? 1 : 0;
    for (size_t i = 0; i < bodies_.size(); i++) n += isMine(int(i)) == mine && !bodies_[i].out;
    return n;
}

SpikeMatch::Spot SpikeMatch::start() const {
    if (forced) return *forced;
    const auto& all = starts_[attack_ ? 0 : 1];
    if (all.empty()) return {};
    return {all[0].first, all[0].second};
}

void SpikeMatch::reset(unsigned seed) {
    Deathmatch::reset(seed);
    won_[0] = won_[1] = 0;
    began_ = attack_ = first.value_or(rng_() & 1);
    for (size_t i = 0; i < minds_.size(); i++) minds_[i].bold = between(.3f, .9f);
    begin();
}

void SpikeMatch::nextRound() {
    if (swaps() || round() > 2 * kHalfTime) attack_ = !attack_;
    begin();
}

void SpikeMatch::begin() {
    phase_ = Phase::Buy;
    how_ = How::None;
    wait_ = won_[0] + won_[1] == 0 || swaps() ? kHalfBuy : kBuy;
    left_ = kRound;
    since_ = sinceEnd_ = 0;
    spike_.reset();
    planter_ = defuser_ = partner_ = kNobody;
    planting_ = calm_ = 0;
    asksPlant_ = false;
    for (float& a : alarm_) a = kNever;
    refuses_ = looksAgain_ = 0;
    inside_ = start().pos;
    me_.out = false;
    me_.since = 0;
    me_.streak = 0;
    me_.from.clear();
    for (Body& b : bodies_) b.out = true, b.streak = 0, b.from.clear();
    std::vector<int> who;
    for (int i = kPlayer; i < kBots; i++)
        if (isAttacker(i)) who.push_back(i);
    carrier_ = forced && attack_ ? kPlayer : who[rng_() % who.size()];
    plan();
}

// Who goes where: the attackers together to one site, and now and then one around; the defenders split.
void SpikeMatch::plan() {
    if (sites_.empty()) return;
    target_ = rng_() % sites_.size();
    plantAt_ = sites_[target_].plants[rng_() % sites_[target_].plants.size()];
    std::vector<size_t> order;
    for (size_t k = 0; k < 5; k++) order.push_back(k < sites_.size() * 2 ? k % sites_.size() : rng_() % sites_.size());
    std::shuffle(order.begin(), order.end(), rng_);
    size_t next = 0;
    const bool lurks = between(0, 1) < .45f;
    bool lurked = false;
    for (int i = 0; i < kBots; i++) {
        Task& t = tasks_[size_t(i)];
        t = {};
        if (isAttacker(i)) {
            t.site = target_;
            t.waits = between(0, 1.2f);
            if (lurks && !lurked && i != carrier_) t.lurks = lurked = true;
        } else t.site = order[next++ % order.size()];
        const auto& guards = sites_[t.site].guards;
        t.post = guards[rng_() % guards.size()];
    }
}

void SpikeMatch::finish(bool mine, How how) {
    if (phase_ == Phase::Over) return;
    phase_ = Phase::Over;
    how_ = how;
    since_ = 0;
    lastMine_ = mine;
    won_[mine ? 0 : 1]++;
    planter_ = defuser_ = kNobody;
}

void SpikeMatch::playerDied() {
    Deathmatch::playerDied();
    if (phase_ == Phase::Over && how_ == How::Exploded) me_.deaths++;  // nobody did it
    partner_ = kNobody;
}

void SpikeMatch::playerBack() { Deathmatch::playerBack(); }

void SpikeMatch::struck(size_t which, int by, float taken, bool killed) {
    if (phase_ == Phase::Over && !killed) return;
    if (by < kPlayer) return void(bodies_[which].deaths++);  // the explosion
    Deathmatch::struck(which, by, taken, killed);
}

void SpikeMatch::died(size_t which) {
    Deathmatch::died(which);
    if (planter_ == int(which)) planter_ = kNobody;
    if (defuser_ == int(which)) defuser_ = kNobody;
}

bool SpikeMatch::canPlant(const Vec3& feet) const {
    if (phase_ != Phase::Live || carrier_ != kPlayer || spike_) return false;
    return std::any_of(sites_.begin(), sites_.end(), [&](const Site& s) { return s.holds(feet); });
}

void SpikeMatch::confine(Player& p) {
    constexpr float kRoom = 450;
    if (phase_ == Phase::Buy && !starts_[0].empty()) {
        const auto& all = starts_[attack_ ? 0 : 1];
        if (std::any_of(all.begin(), all.end(), [&](const auto& s) { return flat(s.first, p.pos) < kRoom; }) || flat(start().pos, p.pos) < kRoom) inside_ = p.pos;
        else p.pos = inside_, p.vel = {};
    }
    Deathmatch::confine(p);
    if (asksPlant_ && planter_ == kNobody && canPlant(p.pos) && p.onGround) planter_ = kPlayer, planting_ = 0;
    if (planter_ == kPlayer && (!asksPlant_ || !canPlant(p.pos) || me_.out)) planter_ = kNobody, planting_ = 0;
    asksPlant_ = false;
}

void SpikeMatch::drop(const Vec3& at) {
    if (carrier_ != kPlayer || spike_ || phase_ != Phase::Live) return;
    carrier_ = planter_ = kNobody;
    planting_ = 0;
    dropped_ = at;
    refuses_ = 2;
}

bool SpikeMatch::spotted(int who) const {
    for (size_t i = 0; i < size_t(kAllies) && i < minds_.size(); i++)
        if (!bodies_[i].out && !minds_[i].of.empty() && minds_[i].of[placeOf(who)].inSight) return true;
    return false;
}

// From hand to hand, to the ground, and into it.
void SpikeMatch::carrySpike(float dt) {
    if (spike_) return;
    if (carrier_ != kNobody && body(carrier_).out) {
        dropped_ = body(carrier_).feet;
        carrier_ = planter_ = kNobody;
        planting_ = 0;
    }
    if (carrier_ == kNobody) {
        for (int i = kPlayer; i < kBots; i++)
            if (isAttacker(i) && !body(i).out && !(i == kPlayer && refuses_ > 0) && flat(body(i).feet, dropped_) < kCarries && std::fabs(body(i).feet.z - dropped_.z) < 160) {
                carrier_ = i;
                break;
            }
        return;
    }
    if (planter_ == kNobody) return;
    planting_ += dt;
    if (planting_ < kPlant) return;
    const Body& b = body(planter_);
    spike_.emplace(SpikeSpot{b.feet, b.yaw, Spike::kFuse}, attack_);
    carrier_ = planter_ = kNobody;
    planting_ = 0;
    // everybody knows
    for (Task& t : tasks_) t.post.reset(), t.there = false;
    for (Mind& m : minds_)
        if (m.does != Does::Hides && m.foe < -1) m.runs = false, m.does = Does::Roams;
}

// What one sees, the others know: where the enemy comes, and who is near goes to help.
void SpikeMatch::tell() {
    constexpr float kHelps = 1600;
    for (size_t i = 0; i < minds_.size(); i++) {
        if (bodies_[i].out) continue;
        for (int who = kPlayer; who < kBots; who++) {
            const Memory& o = minds_[i].of.empty() ? Memory{} : minds_[i].of[placeOf(who)];
            if (!o.inSight) continue;
            for (size_t k = 0; k < sites_.size() && !isAttacker(int(i)); k++)
                if (flat(o.at, sites_[k].middle) < 2600) alarm_[k] = 0;
            for (size_t n = 0; n < minds_.size(); n++) {
                if (n == i || bodies_[n].out || isMine(int(n)) != isMine(int(i)) || flat(bodies_[n].feet, bodies_[i].feet) > kHelps) continue;
                if (Memory& q = minds_[n].of[placeOf(who)]; q.seen > 1 && q.heard > 1.5f) q.at = o.at, q.way = {}, q.heard = .2f;
            }
        }
    }
}

// The attackers change their mind: everybody to that one.
void SpikeMatch::goTo(size_t site) {
    target_ = site;
    plantAt_ = sites_[site].plants[rng_() % sites_[site].plants.size()];
    for (size_t i = 0; i < minds_.size(); i++) {
        if (!isAttacker(int(i))) continue;
        Task& t = tasks_[i];
        t.site = site;
        t.post = sites_[site].guards[rng_() % sites_[site].guards.size()];
        t.lurks = t.there = false;
        if (Mind& m = minds_[i]; m.does == Does::Roams || (m.does == Does::Holds && m.foe < -1)) m.runs = false, m.does = Does::Roams;
    }
}

// What the squad does because of the player, some times per second.
void SpikeMatch::together(float dt) {
    if (partner_ != kNobody && (me_.out || body(partner_).out || partner_ == carrier_)) partner_ = kNobody;
    if (me_.out || sites_.empty() || (looksAgain_ -= dt) > 0) return;
    looksAgain_ = .25f;
    if (partner_ == kNobody) {
        float least = 1e9f;
        for (int i = 0; i < kAllies; i++) {
            if (bodies_[size_t(i)].out || i == carrier_ || busy(size_t(i))) continue;
            if (const float d = flat(bodies_[size_t(i)].feet, me_.feet); d < least) least = d, partner_ = i;
        }
    } else if (Mind& m = minds_[size_t(partner_)]; m.foe < -1 && m.hurt > 1 && flat(m.runs ? m.goal : bodies_[size_t(partner_)].feet, me_.feet) > 900 && (!m.runs || m.does == Does::Roams))
        m.runs = false, m.does = Does::Roams;  // the player went on

    // what the player has in front, the ones around know too
    constexpr float kSight = 50 * 3.1415927f / 180, kFar = 7000, kHelps = 2400;
    const Vec3 eyes = me_.feet + up(me_.eye);
    for (int who = kAllies; who < kBots; who++) {
        const Body& o = bodies_[size_t(who)];
        if (o.out || flat(o.feet, me_.feet) > kFar || std::fabs(std::remainder(side(me_.feet, o.feet) - me_.yaw, 6.2831853f)) > kSight) continue;
        if (!world_->sees(eyes, o.feet + up(kHead)) && !world_->sees(eyes, o.feet + up(kChest))) continue;
        for (size_t n = 0; n < size_t(kAllies); n++) {
            if (bodies_[n].out || minds_[n].of.empty() || flat(bodies_[n].feet, me_.feet) > kHelps) continue;
            if (Memory& q = minds_[n].of[placeOf(who)]; q.seen > 1 && q.heard > 1.5f) q.at = o.feet, q.way = {}, q.heard = .2f;
        }
    }

    // the site the player goes to is the one of the attack, unless it is already being planted or too late
    if (!attack_ || spike_ || planter_ != kNobody || flat(me_.feet, start().pos) < 1200) return;
    const bool has = carrier_ == kPlayer;
    if (!has && carrier_ != kNobody && flat(body(carrier_).feet, sites_[target_].middle) < 1200) return;
    size_t to = target_;
    float least = flat(me_.feet, sites_[target_].middle) - 700;
    for (size_t k = 0; k < sites_.size(); k++)
        if (const float d = flat(me_.feet, sites_[k].middle); k != target_ && d < least && d < (has ? 4000.f : 2800.f)) least = d, to = k;
    if (to != target_) goTo(to);
}

std::optional<Vec3> SpikeMatch::beside(const Vec3& feet) {
    constexpr size_t kMost = 260;
    constexpr float kNear = 170, kAway = 560, kAim = .5f;
    const int first = ways_->nearest(me_.feet);
    if (first < 0) return {};
    std::vector<int> all{first};
    std::optional<Vec3> best;
    float worth = 1e9f;
    for (size_t i = 0; i < all.size(); i++) {
        const Vec3& p = ways_->at(all[i]);
        if (all.size() < kMost)
            for (const int k : ways_->around(all[i]))
                if (flat(ways_->at(k), me_.feet) < kAway && std::find(all.begin(), all.end(), k) == all.end()) all.push_back(k);
        if (!isMain_[size_t(all[i])] || flat(p, me_.feet) < kNear || !world_->sees(me_.feet + up(kEyes), p + up(kChest))) continue;
        const bool inTheWay = std::fabs(std::remainder(side(me_.feet, p) - me_.yaw, 6.2831853f)) < kAim;
        if (const float cost = flat(p, feet) + between(0, 250) + (inTheWay ? 900 : 0); cost < worth) worth = cost, best = p;
    }
    return best;
}

void SpikeMatch::tick(float dt) {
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
    for (float& a : alarm_) a = std::min(a + dt, kNever);
    for (Task& t : tasks_) t.waits -= dt;
    refuses_ = std::max(0.f, refuses_ - dt);
    if (spike_) {
        if (defuser_ != kNobody) spike_->hold(defuser_);
        spike_->step(dt);
    }
    if (phase_ == Phase::Over) {
        since_ += dt;
        constexpr float kSeen = 3.5f;
        if (since_ > kSeen && (won_[0] >= kToWin || won_[1] >= kToWin)) ended_ = true;
        return;
    }
    carrySpike(dt);
    tell();
    together(dt);
    if (!spike_) left_ = std::max(0.f, left_ - dt);
    if (spike_ && spike_->state() == Spike::Defused) return finish(!attack_, How::Defused);
    if (spike_ && spike_->state() == Spike::Exploded) return finish(attack_, How::Exploded);
    const int attackers = alive(attack_), defenders = alive(!attack_);
    if (!defenders) return finish(attack_, How::Killed);
    if (!attackers && !spike_) return finish(!attack_, How::Killed);
    if (!spike_ && left_ <= 0 && planter_ == kNobody) finish(!attack_, How::Time);
}

std::optional<Vec3> SpikeMatch::appear(size_t which, const std::vector<Bot>&, const Vec3&) {
    if (which >= minds_.size() || phase_ != Phase::Buy || ended_) return {};
    const auto& all = starts_[isAttacker(int(which)) ? 0 : 1];
    if (all.empty()) return {};
    // the player has the first place of its side
    const size_t k = isMine(int(which)) ? which + 1 : which - kAllies;
    const Vec3 at = all[k % all.size()].first;
    arrives(which, at, drawnGun());
    return at;
}

std::optional<Vec3> SpikeMatch::watches(const Vec3& at, float least, float most, const Vec3& feet) {
    constexpr int kTries = 40;
    std::optional<Vec3> best;
    float worth = 1e9f;
    for (int n = 0; n < kTries && !main_.empty(); n++) {
        const Vec3& p = ways_->at(main_[rng_() % main_.size()]);
        const float away = flat(p, at);
        if (away < least || away > most || std::fabs(p.z - at.z) > 500 || !world_->sees(p + up(kEyes), at + up(40))) continue;
        if (const float cost = flat(p, feet) + between(0, 900); cost < worth) worth = cost, best = p;
    }
    return best;
}

bool SpikeMatch::chases(const Mind& m, const Vec3& at) {
    const size_t which = placeIn(m);
    const Task& t = tasks_[which];
    if (phase_ != Phase::Live) return false;
    if (int(which) == partner_ && !spike_ && !me_.out) return flat(at, me_.feet) < 2200;  // does not leave the player
    if (spike_) return flat(at, spike_->pos()) < 2200;
    if (isAttacker(int(which))) return carrier_ != int(which) && flat(at, sites_[t.site].middle) < 2600;
    return flat(at, sites_[t.site].middle) < 2300;  // does not leave its site alone
}

void SpikeMatch::roam(Mind& m, const Vec3& feet) {
    const size_t which = placeIn(m);
    const int who = int(which);
    Task& t = tasks_[which];
    if (sites_.empty()) return Deathmatch::roam(m, feet);
    if (phase_ != Phase::Live) return hold(m, 1);
    constexpr float kHere = 130, kFar = 40000;
    const auto goes = [&](const Vec3& to) { return go(m, feet, to, Does::Roams, kFar); };
    const auto guards = [&](size_t site) { return sites_[site].guards[rng_() % sites_[site].guards.size()]; };

    // next to the player: where it goes, and covering the other side when it stops
    const auto joins = [&] {
        if (who != partner_ || me_.out || carrier_ == who) return false;
        constexpr float kClose = 620;
        if (flat(feet, me_.feet) > kClose || std::fabs(feet.z - me_.feet.z) > 250) {
            if (const auto p = beside(feet); p && goes(*p)) return true;
            return goes(me_.feet);
        }
        const Vec3 eyes = feet + up(kEyes), ahead = eyes + Vec3{std::cos(me_.yaw), std::sin(me_.yaw), 0} * 2500;
        hold(m, between(.6f, 1.5f), between(0, 1) < .5f ? towards(*world_, eyes, ahead) : open(eyes));
        return true;
    };

    if (spike_) {
        const Vec3& at = spike_->pos();
        if (isAttacker(who)) {
            if (t.post && flat(*t.post, feet) < kHere) return t.post.reset(), hold(m, between(5, 11), at + up(kChest));
            t.post = watches(at, 350, 1700, feet);
            if (t.post && goes(*t.post)) return;
            return hold(m, between(1, 2.5f), at + up(kChest));
        }
        // the nearest one goes for it, and the others stay around
        int nearest = kNobody;
        float least = 1e9f;
        for (int i = 0; i < kBots; i++)
            if (!isAttacker(i) && !bodies_[size_t(i)].out)
                if (const float d = flat(bodies_[size_t(i)].feet, at); d < least) least = d, nearest = i;
        const bool playerHas = spike_->holder() == kPlayer && !attack_;
        if (nearest == who && !playerHas) {
            if (flat(feet, at) < Spike::kReach - 50) return hold(m, .3f, at + up(40));
            if (goes(at)) return;
        }
        if (t.post && flat(*t.post, feet) < kHere) return t.post.reset(), hold(m, between(2, 5), playerHas ? open(feet + up(kEyes)) : at + up(kChest));
        t.post = watches(at, 250, 1200, feet);
        if (t.post && goes(*t.post)) return;
        return hold(m, between(.6f, 1.5f), at + up(kChest));
    }

    if (isAttacker(who)) {
        if (t.waits > 0 && who != partner_) return hold(m, t.waits + .05f);
        if (const auto lies = dropped()) {
            bool first = true;
            for (int i = 0; i < kBots; i++)
                if (i != who && isAttacker(i) && !bodies_[size_t(i)].out && flat(bodies_[size_t(i)].feet, *lies) < flat(feet, *lies)) first = false;
            if (first && goes(*lies)) return;
        }
        if (joins()) return;
        if (carrier_ == who) {
            // behind the others, unless there is nobody left or no time
            int ahead = 0, others = 0;
            for (int i = 0; i < kBots; i++)
                if (i != who && isAttacker(i) && !bodies_[size_t(i)].out) others++, ahead += flat(bodies_[size_t(i)].feet, plantAt_) < flat(feet, plantAt_) + 200;
            const float away = flat(feet, plantAt_);
            if (away < 60) return hold(m, .4f);
            if (others && !ahead && left_ > 45 && away < 3500 && away > 1500) return hold(m, between(.5f, 1.2f), open(feet + up(kEyes)));
            if (goes(plantAt_)) return;
            plantAt_ = sites_[target_].plants[rng_() % sites_[target_].plants.size()];
            return hold(m, .3f);
        }
        if (t.lurks) {
            // another way first
            t.lurks = false;
            if (!spots_.empty())
                for (int n = 0; n < 12; n++)
                    if (const Vec3& p = spots_[rng_() % spots_.size()]; flat(p, sites_[t.site].middle) > 2500 && flat(p, feet) > 1800 && goes(p)) return;
        }
        if (t.post && flat(*t.post, feet) > kHere && goes(*t.post)) return;
        const bool holdsIt = t.post && flat(*t.post, feet) <= kHere;
        t.post = guards(t.site);
        if (holdsIt) return hold(m, between(2, 5), open(feet + up(kEyes)));
        if (goes(*t.post)) return;
        return hold(m, between(.5f, 1));
    }

    // the defenders: to their place, and to the other site when that is where the enemy is
    if (joins()) return;
    constexpr float kFresh = 5, kQuiet = 9;
    for (size_t k = 0; k < sites_.size(); k++)
        if (k != t.site && alarm_[k] < kFresh && alarm_[t.site] > kQuiet && left_ < kRound - 8 && between(0, 1) < .45f) {
            t.site = k;
            t.post = guards(k);
            break;
        }
    if (t.post && flat(*t.post, feet) > kHere && goes(*t.post)) return;
    if (!t.post || between(0, 1) < .25f) {
        t.post = guards(t.site);
        if (goes(*t.post)) return;
    }
    // the aim where the attackers would come out
    const Vec3 eyes = feet + up(kEyes);
    std::optional<Vec3> watch;
    const auto& way = sites_[t.site].comes;
    for (size_t k = way.size(); k-- > 1 && !watch;) {
        const Vec3 a = way[k], b = way[k - 1];
        const float leg = flat(a, b);
        for (float d = 0; d < leg; d += 200) {
            const Vec3 p = a + (b - a) * (d / std::max(leg, 1.f)) + up(kHead);
            if (flat(p, feet) < 500 || flat(p, sites_[t.site].middle) < 500) continue;
            if (world_->sees(eyes, p) && !world_->sees(eyes, p + (b - a) * (250 / std::max(leg, 1.f)))) {
                watch = p;
                break;
            }
        }
    }
    hold(m, between(5, 10), watch ? *watch : open(eyes));
}

void SpikeMatch::prepare(size_t which, Bot& b, float dt) {
    Deathmatch::prepare(which, b, dt);
    if (which >= minds_.size()) return;
    b.defuses = false;
    if (phase_ != Phase::Live || bodies_[which].out) return;
    const int who = int(which);
    Mind& m = minds_[which];
    bool sees = false;
    for (const Memory& o : m.of) sees |= o.inSight || o.seen < .5f;
    // the one with the spike, at its place
    if (carrier_ == who && !spike_ && b.j.onGround) {
        const bool here = flat(b.j.pos, plantAt_) < 90 && sites_[target_].holds(b.j.pos);
        const bool hurries = left_ < 12;
        if (planter_ == who && sees && planting_ < kPlant * .7f && !hurries) planter_ = kNobody, planting_ = 0;
        else if (planter_ == kNobody && here && (!sees || hurries) && m.lost > .8f) planter_ = who, planting_ = 0, plantYaw_ = b.yaw;
    }
    if (spike_ && spike_->state() == Spike::Planted && !isAttacker(who) && b.j.onGround) {
        const float needs = Spike::kDefuse - (spike_->holder() == who ? spike_->progress() : spike_->half() ? Spike::kHalf : 0), spare = spike_->left() - needs;
        const bool near = spike_->reaches(b.j.pos), taken = spike_->holder() != kNobody && spike_->holder() != who, hurries = spare < 3;
        if (defuser_ == who && (!near || taken || spare < -1 || (sees && !hurries && spike_->progress() < Spike::kDefuse - 1.2f))) defuser_ = kNobody;
        else if (defuser_ == kNobody && near && !taken && spare > 0 && (hurries || (!sees && m.lost > 1))) defuser_ = who;
    }
    if (!busy(which)) return;
    m.runs = false;
    b.defuses = true;
    b.plants = planter_ == who;
    b.holdsFire = true;
    const Vec3 at = defuser_ == who ? spike_->pos() : b.j.pos + Vec3{std::cos(plantYaw_), std::sin(plantYaw_), 0} * 60;
    b.faces = side(b.j.pos, at);
    b.nods = b.plants ? 0 : -.6f;
}

Drill::News SpikeMatch::news() const {
    if (phase_ != Phase::Over) return {};
    if (ended_) {
        const bool good = won_[0] > won_[1];
        return {good ? "VICTORY" : "DEFEAT", std::to_string(won_[0]) + " - " + std::to_string(won_[1]), good, sinceEnd_, kShown - sinceEnd_};
    }
    const char* why = how_ == How::Exploded ? "SPIKE DETONATED" : how_ == How::Defused ? "SPIKE DEFUSED" : how_ == How::Time ? "TIME OUT" : lastMine_ ? "ENEMY TEAM ELIMINATED" : "YOUR TEAM WAS ELIMINATED";
    return {lastMine_ ? "WON" : "LOST", why, lastMine_, since_, kAfter - since_};
}
