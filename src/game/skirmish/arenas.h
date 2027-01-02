// The arenas of the skirmish: five places made by code, each one with its own idea. What covers whom is drawn again for every match, and one half
// is always the other one turned around, so that no end is better.
#pragma once
#include "engine/render/renderer.h"
#include <array>
#include <random>
#include <string>
#include <vector>

struct Arena {
    const wchar_t* map;  // the name of its place, as in Level
    const char* title;
};
inline constexpr std::array<Arena, 5> kArenas{{{L"Arena1", "COURTYARD"}, {L"Arena2", "PILLARS"}, {L"Arena3", "TERRACE"}, {L"Arena4", "LANES"}, {L"Arena5", "DEPOT"}}};
int arenaOf(const std::wstring& map);  // its place there; -1: it is none

struct ArenaPlan {
    std::vector<Block> blocks;
    std::array<Vec3, 2> ends;  // where each one starts, looking at the other
};
ArenaPlan planArena(int which, unsigned seed);
