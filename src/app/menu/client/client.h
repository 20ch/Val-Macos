// What the main menu remembers from one place to the next: who plays, the drill chosen, the match being looked for and how the last one ended.
#pragma once
#include "app/menu/client/client_art.h"
#include "engine/video/video_player.h"
#include <array>
#include <ctime>
#include <filesystem>
#include <optional>
#include <random>
#include <string>
#include <vector>

struct Profile;
// The wheel of expressions, in the Collection and in a match. r: of the outer circle; lit: the place that stands out, by as much as strong says; -1: none.
void drawExpressions(const Brush& b, const Profile& me, ImVec2 at, float r, int lit, float strong);
// Which place of the wheel a point is over, from its middle; -1: none.
int expressionAt(ImVec2 from, float r);

// Who plays on this computer. Kept in data/profile.txt.
struct Profile {
    std::string name = "Player", tag = "VAL", card = "Phoenix1", title = "Initiate";
    long xp = 0;
    bool liveHome = true;  // the video of the season behind the home, and not the picture
    bool closedParty = true;
    int mode = 0;  // of Client::kModes
    std::string drill;  // the name of its file; empty: a different one each time
    static constexpr size_t kSprays = 4;
    std::array<std::string, kSprays> sprays{"FacePalmBrim", "ThumbsUp_KJ", "CryingJett", "LaughingFrog"};  // from the top, clockwise

    enum Count { Abilities, Damage, Games, Purchases, Headshots, kCounts };
    std::array<long, kCounts> counts{};
    std::array<bool, kCounts> paid{};
    long day = 0, week = 0;  // the ones the counts are of

    struct Match {
        std::string map, mode, agent;
        int won = 0, lost = 0, kills = 0, deaths = 0, score = 0, headshots = 0;  // headshots: of each 100 hits
        long when = 0;
        int seconds = 0;
        struct Row { std::string agent, name; int score = 0, kills = 0, deaths = 0, assists = 0; bool me = false; };
        std::vector<Row> rows;  // everybody in a deathmatch, the first one first
        bool isWin() const { return won > lost; }
        // of a deathmatch, won and lost are the kills of the player and of the best of the others
        bool isDeathmatch() const { return mode == "DEATHMATCH"; }
        long xp() const { return isDeathmatch() ? 900 : long(won + lost) * 100; }
    };
    std::vector<Match> matches;  // the newest first

    struct Mission { const char* name; long goal, xp; bool weekly; };
    static constexpr std::array<Mission, kCounts> kMissions{{{"Use Your Abilities", 200, 8250, true}, {"Deal Damage", 25000, 8100, true},
        {"Play A Game", 10, 12000, true}, {"Purchase Weapons", 20, 2000, false}, {"Get Headshots", 5, 2000, false}}};
    static constexpr long kLevel = 5000;  // XP
    int level() const { return 1 + int(xp / kLevel); }
    long toGo() const { return kLevel - xp % kLevel; }

    void load(const std::filesystem::path& file);
    void save(const std::filesystem::path& file) const;
    void turnPages();  // the missions of a day, or of a week, that ended start again
    void count(Count what, long more);
};

struct Client {
    enum Screen { Home, Lobby, Agents, Career, Store, Custom };
    struct Mode { const char *id, *name, *about, *details; };  // id: of its pictures; details: over the button, when there is nothing to choose
    static constexpr std::array<Mode, 2> kModes{{{"drills", "DRILLS", "Take or hold a part of the map, alone against bots. First to 13 rounds.", ""},
        {"deathmatch", "DEATHMATCH", "Everybody against everybody, in the whole map. First to 40 kills, or 9 minutes.", "FIRST TO 40 KILLS  -  9 MINUTES"}}};
    static constexpr int kRounds = 13;  // to win
    const Mode& mode() const { return kModes[size_t(me.mode)]; }
    bool isDeathmatch() const { return me.mode == 1; }

    ClientArt art;
    Profile me;
    std::filesystem::path file;
    Screen screen = Home;
    bool social = true, choosing = false, picksCard = false, renames = false;  // what is open over the screen
    int picksSpray = -1;  // the place of the wheel being chosen
    double openedAt = -9, screenAt = -9;  // openedAt: of the modes, or of the screen with both teams
    std::string agent;  // looked at in the page of the agents
    int power = -1;     // of its abilities; -1: what it says of itself

    // a match being looked for, and the one found
    double since = -1, lasts = 0, found = -1;
    struct Going {
        std::wstring map;
        std::filesystem::path drill;
        std::string mode, title;
        bool defends = false;
        int rounds = kRounds, against = 5;  // against: the most bots of a round
    };
    static constexpr double kFoundLasts = 3.4;  // seconds of its screen: the voice is heard whole, and the music goes on with both teams
    std::optional<Going> going;  // until the player comes back to the menu
    bool intro = false;          // the screen with both teams has to be seen

    std::optional<Profile::Match> result;  // just ended
    double resultAt = -1;
    int summaryTab = 1;  // of the one of a deathmatch
    std::mt19937 rng{std::random_device{}()};
    VideoPlayer video;
    bool videoTried = false;
    char typed[32]{}, chat[128]{}, wanted[48]{};  // wanted: the spray being looked for

    bool picks() const { return picksCard || picksSpray >= 0; }
    bool searches() const { return since >= 0; }
    void go(Screen s, double now) { if (screen != s) screen = s, screenAt = now; choosing = false; }
};
