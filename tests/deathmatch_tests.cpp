#include "game/deathmatch/deathmatch.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <set>
static int failures = 0;

static void verifies(const char* name, float v, float lo, float hi) {
    const bool ok = v >= lo && v <= hi;
    std::printf("%s %-62s %.3f (expected %.3f to %.3f)\n", ok ? "ok   " : "FAIL", name, v, lo, hi);
    failures += !ok;
}

int main() {
    // a yard of 60 x 60 m with walls to go around, and a pit with no way out
    World m;
    m.add(Box{{-3000, -3000, -50}, {3000, 2000, 0}});
    m.add(Box{{-3000, 2000, -50}, {3000, 3000, -400}});
    for (int x = -2; x <= 2; x++)
        for (int y = -2; y <= 1; y++) m.add(Box{{float(x) * 1100 - 250, float(y) * 1000 - 20, 0}, {float(x) * 1100 + 250, float(y) * 1000 + 20, 300}});
    for (const Box& b : {Box{{-3050, -3050, -400}, {-3000, 3050, 400}}, Box{{3000, -3050, -400}, {3050, 3050, 400}}, Box{{-3050, -3050, -400}, {3050, -3000, 400}}}) m.add(b);
    m.prepare();
    const Vec3 start{0, 500, 1};
    auto ways = std::make_shared<Ways>();
    ways->find(m, {start});
    Deathmatch d(m, ways, start, 9);
    verifies("places to come back to", float(d.spots()), 15, 90);

    BotSkeleton e;
    e.names = {"Root"};
    e.parents = {-1};
    e.boxes = {{0, Body, {0, 0, 100}, {0, 0, 130}, 20}, {0, Head, {0, 0, 155}, {0, 0, 155}, 12}, {0, Leg, {0, 0, 20}, {0, 0, 70}, 12}};
    const Bone o{{}, {}, {1, 1, 1}};
    for (auto& body : e.base) body = {o};
    e.add("Idle_LB", {0, 1, {0}, {{{o}}, {{o}}}});
    Bots b;
    b.init(e, {});
    for (int i = 0; i < 12; i++) b.agents.push_back(0);
    b.pilot = &d;
    b.rules = Deathmatch::place(9).bots;
    const MovementSettings mov;
    Player player;
    player.pos = {0, 500, 0};
    player.eye = 175;
    player.onGround = true;

    // alone with the others: the player is out, and nothing of it is touched
    b.reset(3);
    d.reset(3);
    d.playerDied();
    b.rules.playerOut = true;
    float t = 0, hurt = 0, near = 1e9f;
    int kills = 0, wounds = 0;
    std::vector<int> agents(9, -1);
    std::vector<char> alive(9, 0);
    bool kept = true, itself = false;
    float fallen = 0, inPit = 0;
    for (; t < Deathmatch::kSeconds + Deathmatch::kCountdown + 1 && !d.ended(); t += kStep) {
        b.step(m, player, mov);
        if (t < Deathmatch::kCountdown - .1f) kills += int(b.shots.size());  // nobody shoots before it starts
        for (const BotShot& s : b.shots) hurt += s.damage;
        for (const BotWound& w : b.wounds) wounds++, kills += w.killed, itself |= w.by == w.who;
        b.shots.clear();
        b.wounds.clear();
        b.steps.clear();
        for (size_t i = 0; i < b.list.size(); i++) {
            const Bot& q = b.list[i];
            if (q.alive && !alive[i])
                for (size_t k = 0; k < b.list.size(); k++)
                    if (k != i && alive[k] && t > 10) near = std::min(near, std::hypot(b.list[k].j.pos.x - q.j.pos.x, b.list[k].j.pos.y - q.j.pos.y));
            alive[i] = q.alive;
            if (!q.alive) continue;
            inPit += q.j.pos.z < -200 ? kStep : 0;
            fallen += kStep;
            if (agents[i] < 0) agents[i] = q.agent;
            kept &= agents[i] == q.agent;
        }
    }
    int sum = 0, falls = 0, best = 0;
    const auto table = d.table();
    for (const Deathmatch::Standing& s : table) sum += s.kills, falls += s.deaths, best = std::max(best, s.kills);
    verifies("everybody is in the table", float(table.size()), 10, 10);
    verifies("they kill each other", float(kills), 60, 400);
    verifies("   and the table counts every kill", float(sum - kills), 0, 0);
    verifies("   and every death", float(falls - kills), 0, 0);
    verifies("   with more than one shot, most times", float(wounds) / float(std::max(kills, 1)), 1.1f, 8);
    verifies("nobody hits itself", itself, 0, 0);
    verifies("the player, who is out, is not hit", hurt, 0, 0);
    verifies("each one keeps its agent", kept, 1, 1);
    verifies("   and nobody else has it", float(std::set<int>(agents.begin(), agents.end()).size()), 9, 9);
    verifies("nobody stays in the pit, which has no way out", inPit / fallen, 0, .01f);
    verifies("nobody comes back on top of another", near, 350, 1e6f);
    verifies("it ends by the kills or by the clock", d.ended(), 1, 1);
    verifies("   and the first one has them, or the time is over", best == Deathmatch::kKills || *d.clock() <= 0, 1, 1);
    verifies("   and the one who wins is the first of the table", float(table[0].kills - best), 0, 0);

    // the player in the middle of it
    b.reset(5);
    d.reset(5);
    b.rules.playerOut = false;
    b.rules.reaction = .3f;
    float life = 150;
    int by = -5;
    for (t = 0; t < 90 && life > 0; t += kStep) {
        d.confine(player);
        b.step(m, player, mov);
        for (const BotShot& s : b.shots)
            if (life > 0 && (life -= s.damage) <= 0) by = s.who;
        b.shots.clear();
        b.wounds.clear();
        b.steps.clear();
    }
    verifies("somebody finds the player and kills them", life, -500, 0);
    d.playerKilled(by);
    d.playerDied();
    int given = 0;
    for (const Deathmatch::Standing& s : d.table()) given = s.who == by ? s.kills : given;
    verifies("   and the kill is theirs", float(given), 1, 40);
    verifies("the player does not come back at once", d.over(), 0, 0);
    b.rules.playerOut = true;
    for (t = 0; t < Deathmatch::kBack + .1f; t += kStep) b.step(m, player, mov);
    verifies("   but soon", d.over(), 1, 1);
    const auto spot = d.playerSpot();
    float close = 1e9f;
    for (const Bot& q : b.list)
        if (q.alive && spot) close = std::min(close, std::hypot(q.j.pos.x - spot->pos.x, q.j.pos.y - spot->pos.y));
    verifies("   and away from everybody", close, 500, 1e6f);
    d.playerBack();
    verifies("   alive", d.over(), 0, 0);
    verifies("   and nothing hurts it while it stands still", d.isShielded(Deathmatch::kPlayer), 1, 1);
    Player still;
    still.pos = spot->pos;
    d.confine(still);
    for (t = 0; t < 4.5f; t += kStep) d.tick(kStep);
    verifies("   for five seconds", d.isShielded(Deathmatch::kPlayer), 1, 1);
    still.vel = {300, 0, 0};
    d.confine(still);
    for (t = 0; t < .3f; t += kStep) d.tick(kStep);
    const bool stays = d.isShielded(Deathmatch::kPlayer);
    for (t = 0; t < .2f; t += kStep) d.tick(kStep);
    verifies("   or until a moment after it moves", float(stays) - float(d.isShielded(Deathmatch::kPlayer)), 1, 1);
    d.playerDied();
    d.playerBack();
    d.heard(still.pos);
    verifies("   or shoots", d.isShielded(Deathmatch::kPlayer), 0, 0);

    // the kills of the player
    const auto line = [&](int who) { for (const auto& s : d.table()) if (s.who == who) return s; return Deathmatch::Standing{}; };
    const int had = d.score()->first, points = line(Deathmatch::kPlayer).score;
    const auto killed = [&](size_t who) { d.struck(who, Deathmatch::kPlayer, 150, true); };
    killed(0);  // and what the others had done to it in the match is forgotten
    const int helped = line(4).assists;
    d.struck(0, 4, 60, false);
    killed(0);
    const int helps = line(4).assists - helped;
    killed(1);
    verifies("the kills of the player count", float(d.score()->first - had), 3, 3);
    verifies("   and give points, with the damage", float(line(Deathmatch::kPlayer).score - points), 3 * (150 + 130), 3 * (150 + 140));
    verifies("who had hurt one of them gets an assist", float(helps), 1, 1);
    verifies("the kills of the player are a streak", float(d.number()), 3, 3);
    verifies("   with eight seconds for the fourth", d.window().whole, 8, 8);
    for (t = 0; t < 7.8f; t += kStep) d.tick(kStep);
    verifies("   which are enough", float(d.number()), 3, 3);
    for (t = 0; t < .4f; t += kStep) d.tick(kStep);
    verifies("   and not one more", float(d.number()), 0, 0);
    for (int i = 0; i < Deathmatch::kKills; i++) d.struck(0, Deathmatch::kPlayer, 150, true);
    verifies("the player wins with enough of them", d.ended() && d.rank() == 1 && d.news().good, 1, 1);
    for (t = 0; t < Deathmatch::kShown + .2f; t += kStep) d.tick(kStep);
    verifies("   and then it is over", d.finished(), 1, 1);
    return failures != 0;
}
