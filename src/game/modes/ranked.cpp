#include "game/modes/ranked.h"
#include <algorithm>
#include <cmath>

int Ranked::rankAt(int points) { return std::clamp(kFirst + std::max(points, 0) / kEach, kFirst, kLast); }

int Ranked::inRank() const { return !isPlaced() ? 0 : points - (rank() - kFirst) * kEach; }

std::string Ranked::division(int rank) {
    static constexpr const char* kNames[]{"IRON", "BRONZE", "SILVER", "GOLD", "PLATINUM", "DIAMOND", "ASCENDANT", "IMMORTAL"};
    return rank < kFirst ? "UNRANKED" : rank >= kLast ? "RADIANT" : kNames[(rank - kFirst) / 3];
}

std::string Ranked::name(int rank) { return division(rank) + (rank < kFirst || rank >= kLast ? "" : ' ' + std::to_string((rank - kFirst) % 3 + 1)); }

// Most of it is the result; the rest, the kills for each death.
float Ranked::earned(const Played& m) {
    const float each = float(m.kills) / float(std::max(m.deaths, 1)), duels = each / (each + 1);
    if (m.players > 1) return .7f * (1 - float(m.place) / float(m.players - 1)) + .3f * duels;
    const float rounds = float(std::max(m.won + m.lost, 1));
    return .45f * float(m.win) + .25f * float(m.won) / rounds + .3f * duels;
}

int Ranked::settle(const Played& m) {
    const float expected = 1 / (1 + std::pow(10.f, (levelOf(m.bots) - level) / 400));
    // everybody against everybody, the first half goes up
    const bool up = m.players > 1 ? m.place * 2 < m.players : m.win;
    const float went = up ? std::max(earned(m) - expected, 0.f) : std::min(earned(m) - expected, 0.f);
    level = std::clamp(level + (isPlaced() ? 90.f : 320.f) * went, 0.f, 2600.f);
    if (!isPlaced()) {
        if (++played < kPlacements) return 0;
        points = std::clamp(int(level), 0, (21 - kFirst) * kEach);  // nobody is placed over ASCENDANT 1
        best = std::max(best, points);
        return 0;
    }
    const float pull = std::clamp((level - float(points)) / 20, -12.f, 12.f), well = std::clamp(went * 20, -8.f, 8.f);
    int change = up ? std::clamp(int(std::lround(18 + pull + well)), 8, 38) : -std::clamp(int(std::lround(18 - pull - well)), 8, 32);
    const int floor = (rank() - kFirst) * kEach, before = points;
    points += change;
    if (points < floor) {
        // it stops once at the bottom of its rank; from there it falls into the one below, not at its end
        if (!held || floor == 0) points = floor, held = true;
        else points = floor - 30, held = false;
    } else {
        held = points == floor;
        if (up && points >= floor + kEach && points < floor + kEach + 10 && rank() < kLast) points = floor + kEach + 10;  // a new rank starts with something
    }
    best = std::max(best, points);
    return points - before;
}
