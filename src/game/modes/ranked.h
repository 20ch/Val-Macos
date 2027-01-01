// The rank of the player: five matches to be placed, and then a rating of 100 for each rank, which each match moves. Behind it there is a level
// that is not shown, against the one of the bots: the further the rating is from it, the more each match gives or takes.
#pragma once
#include <string>

struct Ranked {
    static constexpr int kPlacements = 5, kEach = 100;
    static constexpr int kFirst = 3, kLast = 27;  // the numbers of the game: 3 is IRON 1 and 27 RADIANT; 0 is UNRANKED

    struct Played {
        bool win = false;
        int won = 0, lost = 0;      // rounds
        int kills = 0, deaths = 0;
        int place = 0, players = 0; // everybody against everybody: 0 is the first one; players 0: it is not that
        int bots = 3;               // how good they are, from 0 (iron) to 8 (radiant)
    };

    int played = 0;     // up to kPlacements
    int points = 0;     // once placed: 0 is IRON 1 with nothing
    int best = -1;      // the most it ever was; -1: none yet
    float level = 450;  // the hidden one, in the same points
    bool held = false;  // it is at the bottom of its rank: the next loss takes it out

    bool isPlaced() const { return played >= kPlacements; }
    int rank() const { return isPlaced() ? rankAt(points) : 0; }
    int bestRank() const { return best < 0 ? 0 : rankAt(best); }
    int inRank() const;  // from 0 to 100; in the last rank, more
    static int rankAt(int points);
    static std::string name(int rank);      // BRONZE 2
    static std::string division(int rank);  // BRONZE

    // One more match. Returns how much the rating moved; 0 while it is being placed
    int settle(const Played& match);
    static float levelOf(int bots) { return float(bots * 3 * kEach + kEach * 3 / 2); }
    static float earned(const Played& match);  // how well it went, from 0 to 1
};
