// The rank: the placements, how each match moves it, and that it goes to where the player belongs.
#include "game/modes/ranked.h"
#include <cmath>
#include <cstdio>
#include <random>

static int failures = 0;
static void verifies(const char* name, float value, float from, float to) {
    const bool ok = value >= from && value <= to;
    std::printf("%s %-64s %.3f (expected %.3f to %.3f)\n", ok ? "ok   " : "FAIL", name, value, from, to);
    failures += !ok;
}

namespace {
    Ranked::Played drill(bool win, int kills, int deaths, int bots = 3) { return {win, win ? 13 : 7, win ? 7 : 13, kills, deaths, 0, 0, bots}; }
    Ranked placedAt(int points) {
        Ranked r;
        r.played = Ranked::kPlacements;
        r.points = r.best = points;
        r.level = float(points);
        return r;
    }

    // Somebody as good as skill, against bots of a level of their own, match after match.
    Ranked season(float skill, int bots, bool deathmatch, unsigned seed, int matches = 200) {
        std::mt19937 dice(seed);
        std::uniform_real_distribution<float> luck(0, 1);
        Ranked r;
        for (int k = 0; k < matches; k++) {
            const float wins = 1 / (1 + std::pow(10.f, (Ranked::levelOf(bots) - skill) / 400));
            if (deathmatch) {
                int ahead = 0;
                for (int b = 0; b < 13; b++) ahead += luck(dice) > wins;
                r.settle({ahead == 0, 0, 0, int(40 * (.3f + wins)), 25, ahead, 14, bots});
            } else r.settle(drill(luck(dice) < wins, int(10 + 16 * wins), 16, bots));
        }
        return r;
    }
}

int main() {
    Ranked r;
    verifies("nobody has a rank at first", float(r.rank()), 0, 0);
    for (int k = 0; k < 4; k++) verifies("the placements move nothing", float(r.settle(drill(true, 20, 10))), 0, 0);
    verifies("   and there is no rank until the last one", float(r.rank()), 0, 0);
    r.settle(drill(true, 20, 10));
    verifies("five won against gold bots place over them", float(r.rank()), 13, 21);
    Ranked bad;
    for (int k = 0; k < 5; k++) bad.settle(drill(false, 4, 18));
    verifies("five lost do not place over where one starts", float(bad.rank()), 3, 7);

    r = placedAt(450);
    verifies("a match won goes up", float(r.settle(drill(true, 18, 14, 1))), 8, 38);
    r = placedAt(450);
    verifies("a match lost goes down", float(r.settle(drill(false, 12, 16, 1))), -32, -8);
    r = placedAt(450);
    Ranked other = r;
    verifies("playing better gives more", float(r.settle(drill(true, 30, 8, 1)) - other.settle(drill(true, 9, 14, 1))), 1, 30);
    r = placedAt(450);
    other = r;
    verifies("better bots give more", float(r.settle(drill(true, 16, 14, 6)) - other.settle(drill(true, 16, 14, 0))), 1, 30);

    r = placedAt(495);
    r.settle(drill(true, 16, 14, 1));
    verifies("a new rank starts with something", float(r.inRank()), 10, 40);
    verifies("   and it is the next one", float(r.rank()), 8, 8);
    r = placedAt(504);
    r.settle(drill(false, 8, 16, 1));
    verifies("the first time it stops at the bottom of the rank", float(r.points), 500, 500);
    r.settle(drill(false, 8, 16, 1));
    verifies("   and the second one it falls", float(r.points), 470, 470);
    verifies("the best one stays", float(r.best), 504, 504);
    r = placedAt(3);
    for (int k = 0; k < 5; k++) r.settle(drill(false, 2, 18, 0));
    verifies("there is nothing under the first rank", float(r.points), 0, 0);

    r = placedAt(950);
    verifies("everybody against everybody: the first one goes up", float(r.settle({true, 0, 0, 40, 20, 0, 14, 3})), 8, 38);
    r = placedAt(950);
    verifies("   and the last one goes down", float(r.settle({false, 0, 0, 10, 34, 13, 14, 3})), -32, -8);

    // who belongs to a rank ends near it, whatever is played
    for (const bool all : {false, true}) {
        float far = 0, apart = 0;
        for (unsigned k = 0; k < 20; k++) {
            const float gold = float(season(1050, 3, all, k).points), better = float(season(1650, 5, all, k).points);
            far += std::fabs(gold - 1050) / 20;
            apart += (better - gold) / 20;
        }
        verifies(all ? "after 200 deathmatches, near where one belongs" : "after 200 matches, near where one belongs", far, 0, 330);
        verifies("   and somebody better is higher", apart, 250, 1100);
    }
    verifies("the names", float(Ranked::name(7) == "BRONZE 2" && Ranked::name(27) == "RADIANT" && Ranked::name(0) == "UNRANKED" && Ranked::name(26) == "IMMORTAL 3"), 1, 1);
    return failures != 0;
}
