// What the main menu remembers from one place to the next: who plays, the party, the queue chosen, the match being looked for and how the last one ended.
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

// Who plays on this computer. Kept in data/profile.txt.
struct Profile {
    std::string name = "Player", tag = "VAL", card = "Phoenix1", title = "Initiate";
    long xp = 0;
    bool liveHome = false;  // the video of the season behind the home, and not the picture
    bool closedParty = true;
    std::vector<int> party{1, 0};  // places in Client::kFriends

    enum Count { Abilities, Damage, Games, Purchases, Headshots, kCounts };
    std::array<long, kCounts> counts{};
    std::array<bool, kCounts> paid{};
    long day = 0, week = 0;  // the ones the counts are of

    struct Match {
        std::string map, mode, agent;
        int won = 0, lost = 0, kills = 0, deaths = 0, score = 0, headshots = 0;  // headshots: of each 100 hits
        long when = 0;
        bool isWin() const { return won > lost; }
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

struct Queue {
    const char *id, *name, *about;  // id: of its picture
    const char* icon;
    int rounds;  // to win
    const char* minutes;
};

struct Friend {
    const char *name, *card, *title, *agent;
    int level, rank;
};

struct Client {
    enum Screen { Home, Lobby, Agents, Career, Store, Custom };
    static const std::vector<Queue> kQueues;
    static const std::vector<Friend> kFriends;  // nobody is on the other side: they are bots, and say so

    ClientArt art;
    Profile me;
    std::filesystem::path file;
    Screen screen = Home;
    int queue = 1;
    bool choosing = false, social = true, picksCard = false, renames = false;  // what is open over the screen
    double openedAt = -9, screenAt = -9;
    std::string agent;  // looked at in the page of the agents
    int power = -1;     // of its abilities; -1: what it says of itself

    // a match being looked for, and the one found
    double since = -1, lasts = 0, found = -1;
    struct Going {
        std::wstring map;
        std::filesystem::path drill;
        std::string mode, title;
        bool defends = false;
        int rounds = 13;
    };
    std::optional<Going> going;  // until the player comes back to the menu
    bool intro = false;          // the screen with both teams has to be seen

    std::optional<Profile::Match> result;  // just ended
    double resultAt = -1;
    std::mt19937 rng{std::random_device{}()};
    VideoPlayer video;
    bool videoTried = false;
    char typed[32]{}, chat[128]{};

    const Queue& chosen() const { return kQueues[size_t(queue)]; }
    bool searches() const { return since >= 0; }
    void go(Screen s, double now) { if (screen != s) screen = s, screenAt = now; choosing = picksCard = false; }
};
