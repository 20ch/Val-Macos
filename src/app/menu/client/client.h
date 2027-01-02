// What the main menu remembers from one place to the next: who plays, the drill chosen, the match being looked for and how the last one ended.
#pragma once
#include "app/menu/client/client_art.h"
#include "game/modes/ranked.h"
#include <algorithm>
#include <array>
#include <ctime>
#include <filesystem>
#include <map>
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
    std::string name = "Player", tag = "VAL", card = "Default", title;
    long xp = 0;
    bool closedParty = true;
    bool showsRank = true;  // the best rank of the act, on the card
    std::string seen;  // the last version whose news were read
    int mode = 0;  // of Client::kModes
    std::string drill;  // the name of its file; empty: a different one each time
    static constexpr size_t kSprays = 4;
    std::map<std::string, std::string> buddies;  // what hangs from each weapon
    std::array<std::string, kSprays> sprays{"FacePalmBrim", "ThumbsUp_KJ", "CryingJett", "LaughingFrog"};  // from the top, clockwise

    // the missions of the week, and the four checkpoints of the day, each one with four steps
    enum Count { Abilities, Kills, Damage, kCounts };
    std::array<long, kCounts> counts{};
    std::array<bool, kCounts> paid{};
    static constexpr int kCheckpoints = 4, kSteps = 4;
    int steps = 0;      // of the day
    long credits = 0;   // KC
    long day = 0, week = 0;  // the ones they are of

    // What is won in the matches, for the page of the career.
    enum Medal { MVP, Masterful, TopFrag, Aces, Clutches, KillsMedal, DamageMedal, Trades, Assists, Headshots, FirstBloods, Plants, kMedals };
    std::array<long, kMedals> medals{};
    Ranked ranked;
    std::string wins;  // one letter for each match won: the rank it was won with, from 'a'
    int mastery(const std::string& agent) const;  // its level, by what was played with it

    struct Match {
        std::string map, mode, agent;
        int won = 0, lost = 0, kills = 0, deaths = 0, score = 0, headshots = 0;  // headshots: of each 100 hits
        long when = 0;
        int seconds = 0, assists = 0;
        bool defends = false;
        int change = 0, rank = 0;  // of the rating, and the rank it left
        struct Row { std::string agent, name; int score = 0, kills = 0, deaths = 0, assists = 0; bool me = false, ally = false; };
        std::vector<Row> rows;  // everybody in a match, the first one first; empty in a drill
        bool isWin() const { return won > lost; }
        // of a deathmatch, won and lost are the kills of the player and of the best of the others
        bool isDeathmatch() const { return mode == "DEATHMATCH"; }
        int kind() const { return isDeathmatch() ? 1 : mode == "SPIKE 5V5" ? 4 : mode == "SKIRMISH" ? 5 : 0; }  // of Client::kModes: the drills have their own names
        bool isBest() const { return isDeathmatch() ? !rows.empty() && rows[0].me : score >= 250; }  // the MVP
        long xp() const { return isDeathmatch() ? 900 : long(won + lost) * 100; }
    };
    std::vector<Match> matches;  // the newest first

    struct Mission { const char* name; long goal, xp; };
    static constexpr std::array<Mission, kCounts> kMissions{{{"Use Your Abilities", 200, 26400}, {"Kill Enemies", 100, 26400}, {"Deal Damage", 18000, 26400}}};
    static constexpr long kLevel = 5000;  // XP
    int level() const { return 1 + int(xp / kLevel); }
    long toGo() const { return kLevel - xp % kLevel; }

    void load(const std::filesystem::path& file);
    void save(const std::filesystem::path& file) const;
    void turnPages();  // the missions of a day, or of a week, that ended start again
    void count(Count what, long more);
    void step(int more);  // towards the checkpoints of the day
    void remember(Match& m, int bots, bool counts, bool left);  // a match that has just ended: its medals and, when it counts, its rank. bots: as in kRanks; left: in the middle of it
};

struct Client {
    enum Screen { Lobby, Progression, Agents, Career, Store, Custom };
    struct Mode { const char *id, *name, *group; const wchar_t* place; };  // id: of its pictures; place: opened at once, with nothing to look for
    static constexpr std::array<Mode, 6> kModes{{{"drills", "DRILLS", "CORE", nullptr}, {"deathmatch", "DEATHMATCH", "WARM UP", nullptr},
        {"range", "SKINS RANGE", "WARM UP", L"Skins"}, {"rhythm", "RHYTHM", "ARCADE", L"Rhythm"},
        {"spike", "SPIKE 5V5", "MATCHES", nullptr}, {"skirmish", "SKIRMISH", "MATCHES", nullptr}}};
    static constexpr std::array<int, 6> kShown{4, 5, 0, 1, 2, 3};  // the order of the list; the numbers are kept in the profile
    static constexpr int kRounds = 13;  // to win
    const Mode& mode() const { return kModes[size_t(me.mode)]; }
    bool isDeathmatch() const { return me.mode == 1; }
    bool isSpikeMatch() const { return me.mode == 4; }
    bool isSkirmish() const { return me.mode == 5; }
    bool isMatch() const { return isDeathmatch() || isSpikeMatch() || isSkirmish(); }  // against bots of a rank, and not a drill

    ClientArt art;
    Profile me;
    std::filesystem::path file;
    Screen screen = Lobby;
    bool choosing = false, picksCard = false, renames = false, news = false;  // what is open over the screen
    int tab = 0;     // of the career
    int place = 0;   // the map looked at in it
    int filter = 0;  // of the history: 0 all of them, then the ones of Client::kModes with no place of their own
    std::string role;  // the only one of the agents that are shown; empty: all of them
    std::string told;  // at the bottom, for a moment
    double toldAt = -9;
    void tell(std::string text, double now) { told = std::move(text), toldAt = now; }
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
    static constexpr double kFoundLasts = 5.6;  // seconds of its screen: the voice is heard whole, and the music goes on with both teams
    double leavesPlace = -1;  // when the picture of the map found started to go
    std::wstring lastMap;        // of the last match that was found
    std::optional<Going> going;  // until the player comes back to the menu
    bool opened = false;         // the picture the program opens with was already seen
    bool intro = false;          // the screen with both teams has to be seen

    std::optional<Profile::Match> result;  // just ended
    double resultAt = -1;
    bool resultSeen = false;  // the page of the victory, before the one with everybody
    int summaryTab = 1;  // of the one of a deathmatch
    std::mt19937 rng{std::random_device{}()};
    char typed[32]{}, chat[128]{}, wanted[48]{};  // wanted: the spray being looked for

    bool picks() const { return picksCard || picksSpray >= 0 || news; }
    bool searches() const { return since >= 0; }
    void go(Screen s, double now) { if (screen != s) screen = s, screenAt = now; choosing = false; }
};
