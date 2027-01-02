// The matches in rounds: five against five with the spike, and the skirmish of one against one.
#include "game/skirmish/skirmish.h"
#include "game/spike_match/spike_match.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
static int failures = 0;

static void verifies(const char* name, float v, float lo, float hi) {
    const bool ok = v >= lo && v <= hi;
    std::printf("%s %-66s %.3f (expected %.3f to %.3f)\n", ok ? "ok   " : "FAIL", name, v, lo, hi);
    failures += !ok;
}

static World yard() {
    // 100 x 60 m, with walls to go around
    World m;
    m.add(Box{{-5000, -3000, -50}, {5000, 3000, 0}});
    for (int x = -3; x <= 3; x++)
        for (int y = -2; y <= 2; y++) m.add(Box{{float(x) * 1200 - 220, float(y) * 1100 - 20, 0}, {float(x) * 1200 + 220, float(y) * 1100 + 20, 300}});
    for (const float x : {-2400.f, 600.f, 1700.f})  // long ones, with a door at each side
        for (const auto& [from, to] : {std::pair{-3000.f, -2300.f}, {-1900.f, 1900.f}, {2300.f, 3000.f}}) m.add(Box{{x - 20, from, 0}, {x + 20, to, 300}});
    for (const Box& b : {Box{{-5050, -3050, 0}, {-5000, 3050, 400}}, Box{{5000, -3050, 0}, {5050, 3050, 400}}, Box{{-5050, -3050, 0}, {5050, -3000, 400}}, Box{{-5050, 3000, 0}, {5050, 3050, 400}}}) m.add(b);
    m.prepare();
    return m;
}

static BotSkeleton person() {
    BotSkeleton e;
    e.names = {"Root"};
    e.parents = {-1};
    e.boxes = {{0, Body, {0, 0, 100}, {0, 0, 130}, 20}, {0, Head, {0, 0, 155}, {0, 0, 155}, 12}, {0, Leg, {0, 0, 20}, {0, 0, 70}, 12}};
    const Bone o{{}, {}, {1, 1, 1}};
    for (auto& body : e.base) body = {o};
    e.add("Idle_LB", {0, 1, {0}, {{{o}}, {{o}}}});
    return e;
}

static void spikeMatch(const World& m) {
    std::vector<SpikeMatch::Spot> starts;
    for (int k = 0; k < 5; k++) starts.push_back({{-4700, float(k) * 200 - 400, 0}, 0}), starts.push_back({{4000, float(k) * 200 - 400, 0}, 3.14f});
    const std::vector<BombSite> sites{{"Yard", "A", {2200, 1600, -5}, {3000, 2400, 5}}, {"Yard", "B", {2200, -2400, -100}, {3000, -1600, 200}}};
    auto ways = std::make_shared<Ways>();
    ways->find(m, {starts[0].pos});
    SpikeMatch d(m, ways, starts, sites);
    verifies("the map has what it takes", d.isReady(), 1, 1);
    Bots b;
    b.init(person(), {});
    for (int i = 0; i < 14; i++) b.agents.push_back(0);
    b.pilot = &d;
    b.rules = SpikeMatch::place().bots;
    const MovementSettings mov;
    Player player;
    player.eye = 175;
    player.onGround = true;
    b.reset(5);
    d.first = true;
    d.reset(5);
    player.pos = d.start().pos;
    verifies("the attackers are the ones who start farther from the sites", player.pos.x, -4700, -4700);
    verifies("the first time to buy is longer", d.wait(), SpikeMatch::kHalfBuy, SpikeMatch::kHalfBuy);

    const auto step = [&] {
        b.step(m, player, mov);
        d.confine(player);
        b.shots.clear();
        b.steps.clear();
    };
    for (int k = 0; k < 20; k++) step();
    verifies("everybody is there", float(d.alive(true) * 10 + d.alive(false)), 55, 55);
    player.pos.x += 3000;
    step();
    verifies("nobody leaves its start while it buys", player.pos.x, -4700, -4700);

    // a whole match, with the player out
    int friendly = 0, rounds = 0, kept = 0, plants = 0, swapped = 0;
    bool attack = d.attacks(), planted = false;
    d.playerDied();
    b.rules.playerOut = true;
    for (long k = 0; k < 128 * 60 * 90 && !d.ended(); k++) {
        step();
        for (const BotWound& w : b.wounds) friendly += d.isMine(w.by) == d.isMine(w.who);
        b.wounds.clear();
        if (d.spike() && !std::exchange(planted, true)) plants++;
        if (!d.over()) continue;
        const int before = d.round();
        rounds++;
        if (std::getenv("V")) std::printf("   %s %s, %.0f s left\n", d.news().text.c_str(), d.news().with.c_str(), d.clock().value_or(-1));
        d.nextRound();
        kept += d.round() == before;
        swapped += std::exchange(attack, d.attacks()) != d.attacks();
        if (d.round() == SpikeMatch::kHalfTime + 1) verifies("the sides change after twelve rounds", d.attacks(), 0, 0);
        b.list.clear();
        d.playerDied();
        planted = false;
    }
    const auto [won, lost] = d.won();
    verifies("the match ends", d.ended(), 1, 1);
    verifies("   with thirteen rounds for one of the teams", float(std::max(won, lost)), SpikeMatch::kToWin, SpikeMatch::kToWin);
    verifies("   and not both", float(std::min(won, lost)), 0, SpikeMatch::kToWin - 1);
    verifies("nobody hurts its own", float(friendly), 0, 0);
    verifies("the spike is planted", float(plants), 1, 25);
    verifies("the sides change once, or once more for the round that decides", float(swapped), 1, 2);
    verifies("each round counts once", float(rounds - kept), 0, 0);

    // the player plants
    b.list.clear();
    b.rules.playerOut = false;
    d.forced = SpikeMatch::Spot{{2600, 2000, 0}, 0};
    d.reset(9);
    player.pos = d.start().pos;
    verifies("a new match starts from zero", float(d.won().first + d.won().second), 0, 0);
    while (d.phase() == SpikeMatch::Phase::Buy) step();
    verifies("the one with the spike can plant on a site", d.canPlant(player.pos), 1, 1);
    verifies("   and not out of it", d.canPlant({0, 0, 0}), 0, 0);
    float t = 0;
    for (; !d.spike() && t < 6; t += kStep) d.plant(), step();
    verifies("planting takes four seconds", t, SpikeMatch::kPlant - .02f, SpikeMatch::kPlant + .05f);
    verifies("   and the clock stops", d.clock().has_value(), 0, 0);

    // the squad plays with the player
    d.forced.reset();
    d.first = true;
    int close = 0, looked = 0, followed = 0, tried = 0;
    for (unsigned seed = 20; seed < 36; seed++) {
        b.list.clear();
        d.reset(seed);
        player.pos = d.start().pos;
        while (d.phase() == SpikeMatch::Phase::Buy) step();
        const size_t wants = 1 - d.target();  // the other site
        const Vec3 to{2600, wants ? -2000.f : 2000.f, 0};
        const auto path = ways->walk(m, player.pos, to, 40000);
        size_t at = 1;
        float still = 0;
        for (int k = 0; k < 128 * 60 && d.phase() == SpikeMatch::Phase::Live && !d.spike(); k++) {
            if (at < path.size()) {
                const Vec3 way = path[at] - player.pos;
                const float far = std::hypot(way.x, way.y), pace = 540 * kStep;
                if (far <= pace) at++;
                else player.pos = player.pos + way * (pace / far);
            }
            step();
            b.wounds.clear();
            if (at < path.size() || (still += kStep) < 4 || d.partner() == SpikeMatch::kNobody) continue;
            const Vec3 off = b.list[size_t(d.partner())].j.pos - player.pos;
            looked++, close += std::hypot(off.x, off.y) < 1600;
        }
        tried++, followed += d.target() == wants;
    }
    verifies("one of the squad is with the player once it stops", float(close) / float(std::max(1, looked)), .6f, 1);
    verifies("the attackers go to the site the player chooses", float(followed) / float(tried), .6f, 1);
}

static void skirmish(const World& m) {
    const std::array<Skirmish::Spot, 2> ends{{{{-4700, 0, 0}, 0}, {{4700, 0, 0}, 3.14f}}};
    auto ways = std::make_shared<Ways>();
    ways->find(m, {ends[0].pos});
    Skirmish d(m, ways, ends);
    Bots b;
    b.init(person(), {});
    for (int i = 0; i < 14; i++) b.agents.push_back(0);
    b.pilot = &d;
    b.rules = Skirmish::place().bots;
    const MovementSettings mov;
    Player player;
    player.eye = 175;
    player.onGround = true;
    b.reset(5);
    d.arm(BotGun::Sheriff);
    d.reset(5);
    player.pos = d.start().pos;
    int rounds = 0, same = 0, draws = 0;
    float other = 0, wrong = 0, life = 150;
    bool first = true;
    for (long k = 0; k < 128 * 60 * 40 && !d.ended(); k++) {
        b.step(m, player, mov);
        d.confine(player);
        if (d.wait() < Skirmish::kReady - .5f && !b.list.empty() && std::exchange(first, false)) other = std::max(other, std::fabs(b.list[0].j.pos.x + player.pos.x)), wrong += b.list[0].gun != BotGun::Sheriff;
        for (const BotShot& s : b.shots)
            if (s.damage > 0 && life > 0 && (life -= s.damage) <= 0) d.playerKilled(0), d.playerDied();
        b.shots.clear();
        b.steps.clear();
        if (!d.over()) continue;
        rounds++;
        draws += d.news().text == "DRAW";
        const float was = d.start().pos.x;
        d.nextRound();
        same += d.start().pos.x == was;
        player.pos = d.start().pos;
        b.list.clear();
        life = 150;
        first = true;
    }
    verifies("the skirmish ends", d.ended(), 1, 1);
    verifies("   at ten", float(d.score()->second), Skirmish::kToWin, Skirmish::kToWin);
    verifies("the ends change after each round", float(same), 0, 0);
    verifies("the bot starts at the other end", other, 0, 30);
    verifies("   with the weapon of the player", wrong, 0, 0);
    verifies("a round that runs out of time is of nobody", float(rounds - draws), Skirmish::kToWin - 1, Skirmish::kToWin);
}

int main() {
    const World m = yard();
    spikeMatch(m);
    skirmish(m);
    std::printf(failures ? "%d failures\n" : "all good\n", failures);
    return failures;
}
