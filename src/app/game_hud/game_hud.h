// The HUD of the game over the image: life, shield, ammo, inventory, killfeed, and where the damage and the danger come from. The
// places, sizes, colors and curves are those of the panels in /Game/UI/InGame/HUD, on a screen of 1080 lines.
#pragma once
#include "app/game_hud/hud_art.h"
#include "engine/physics/collision.h"
#include "game/ui/chat_log.h"
#include <array>
#include <string>
#include <vector>

class GameHud {
public:
    HudArt art;

    struct Fighter {
        std::string name, face;  // face: file of the agent
        bool me = false, ally = false;  // ally: plays with me
    };

    struct Kill {
        Fighter killer, victim;
        std::string weapon;
        bool head = false, wall = false;
        int inRound = 0;  // kills of the killer, this one included
    };

    // What the player has in one of the places of the inventory.
    struct Item {
        std::string weapon, title, skin, key;
    };

    struct Side {
        int score = 0;
        std::vector<std::string> alive;  // files of the agents
        std::vector<float> life;  // of each one, from 0 to 1, when it is known
    };

    enum class Role { None, Attacker, Defender };
    enum class Ultimate { None, Ready, Active };

    struct Top {
        Side mine, theirs;
        bool me = true;  // the player is the first of its side
        double clock = 0;  // seconds
        bool spike = false;  // planted: it takes the place of the clock
        Role role = Role::None;  // of the player
        Ultimate ultimate = Ultimate::None;  // the same
        double now = 0;  // seconds, of what moves
    };

    // One of those who play a deathmatch, at the top of the screen.
    struct Seat {
        std::string face;
        int kills = 0;
        bool me = false, alive = true;
    };

    // A column of the scoreboard: its values side by side, or the weapon in hand.
    struct Column {
        const char* title;
        float width;
        std::vector<std::string> values;
        std::string weapon;
    };

    struct Board {
        static constexpr float kColumns = 534;  // width all of them share
        std::string face, name, place;
        bool alive = true;
        std::vector<Column> columns;
    };

    // One line of the scoreboard of a deathmatch.
    struct Standing {
        std::string face, name;
        int kills = 0, deaths = 0, best = 0;
        bool me = false, alive = true;
    };

    // The end of a round.
    struct Outcome {
        std::string title, detail;
        bool good = false;
        float since = 0, left = 0;  // seconds on the screen and until it leaves
    };

    void begin(ImVec2 screen, double now);  // before the ones below
    void killed(const Kill& kill, double now);
    void hurt(const Vec3& from, double now);
    void danger(int who, const Vec3& from, double now);  // who: the same one moves its mark instead of adding another
    void clear();  // new match

    void drawLife(float health, float armor, float fullArmor);
    void drawAmmo(const std::string& weapon, int bullets, int magazine, int reserve, bool reloading);  // reserve below 0: there is none
    // FFAKillstreak_Burndown: the kills in a row of a deathmatch, and how much is left of the time for the next one (from 1 to 0)
    void drawStreak(int kills, float left);
    // primary, secondary and knife; spike: the key that uses it, while it is carried, or nothing
    void drawInventory(const std::array<Item, 3>& items, int inHand, const std::string& spike = "");
    // One of the abilities at the bottom of the screen.
    struct Slot {
        int charges = 0, most = 1;
        bool ready = false, held = false;
        int key = 0;
    };
    struct Abilities {
        std::string agent;
        std::array<Slot, 4> slots;  // the last one is the ultimate
        std::array<int, 2> uses{};  // the keys of what is in the hands
        int points = 0, pointsMost = 0;
        int kills = -1, killsNeeded = 0;  // of the third one; below 0: it does not need any now
        float left = -1;  // of the bar over them, from 0 to 1; below 0: none
        std::string says;  // under it
    };
    void drawAbilities(const Abilities& a);
    void drawKills();
    // Of what is at hand. place: where a point of the panel, in units from its center, is on the screen
    void drawDefuse(int key, float progress, bool plants = false);  // progress: from 0 to 1, or below 0 while it can be done and is not
    void drawUse(int key, const std::string& what, bool ready, const std::function<ImVec2(ImVec2)>& place);
    void drawTop(const Top& top);
    void drawEverybody(const std::vector<Seat>& all, int most, double left);  // most: the kills that win; left: seconds
    void drawBoard(const Board& board);
    void drawStandings(const std::vector<Standing>& rows, const std::string& place);  // the first one wins
    // The scoreboard of two teams.
    struct TeamRow {
        std::string face, name, weapon;
        int score = 0, kills = 0, deaths = 0, assists = 0;
        bool me = false, alive = true, spike = false;
    };
    void drawTeams(const std::vector<TeamRow>& mine, const std::vector<TeamRow>& theirs, int won, int lost, bool attacks, const std::string& place);
    void drawChat(const ChatLog& chat, bool open, bool popups, const std::string& hint);  // popups: what comes while closed; hint: in the bar
    void scrollChat(float notches);  // up, to what is older
    void drawVersion(const std::string& version);  // in the corner; it can be empty
    void drawOutcome(const Outcome& outcome);
    // The panel of the announcements of the game: what is behind it out of focus, a line above and another below, with their ends.
    void drawFrame(ImVec2 at, ImVec2 size, const HudColor& tint, float alpha = 1);
    void drawStats(const std::vector<std::pair<std::string, std::string>>& stats);
    struct Report {
        struct Side { float damage = 0; std::array<int, 3> hits{}; };  // in the head, the body and the legs
        struct Row { std::string face, name, gun; Side out, in; bool killed = false, killedMe = false, alive = true; };
        std::vector<Row> rows;  // first, who killed the player
        const HudImage* card = nullptr;
    };
    void drawReport(const Report& r, float seen);
    struct ShotError { double at = 0; float moves = 0, fires = 0; };  // degrees
    void drawErrors(float y, double now, const std::vector<ShotError>& shots);
    void drawGraph(float y, const char* name, const std::string& now, const std::vector<float>& past, size_t most);  // at the right of the screen
    void drawDamage(const Vec3& eye, float yaw);
    static constexpr float kWeak = 35;  // life under which it is about to end
    void drawWeak(bool weak);  // once per frame
    void drawDanger(const Vec3& eye, float yaw, float fov);  // fov: how much of the world the screen shows sideways, in degrees

private:
    void drawClock(double left);
    struct Mark {
        int who = 0;
        Vec3 from;
        double at = 0, last = 0;  // when it came up and its last shot
    };
    struct Row : Kill { double at = 0; };
    float drawFighter(const Row& r, bool left, float edge, float y, float alpha);  // the width it takes; edge: the outer one
    float fighterWidth(const Row& r, bool left) const;
    double now_ = 0;
    float chatScroll_ = 0;  // units up from the newest line
    void drawUltimate(const Top& top, float x);
    Ultimate ultimate_ = Ultimate::None;
    double ultimateSince_ = 0;
    std::vector<Row> rows_;
    std::vector<Mark> hits_, dangers_;
    int abilityKills_ = -1;
    double abilityKillAt_ = -9;
    struct AbilityFlash { int charges = 0; bool held = false; double front = -9, back = -9; };
    std::array<AbilityFlash, 4> abilityFlash_;
    int lifeState_ = 0, handShown_ = -1, lastBullets_ = -1;
    float weak_ = 0;
    static constexpr ImVec2 kGraph{116, 42};
    ImVec2 graphBox(float y, const char* name, const std::string& most, const std::string& least);  // where the box starts
    int streakShown_ = 0;
    double streakSince_ = -9;
    double weakAt_ = 0, lifeSince_ = 0, ammoLowSince_ = -1, inventorySince_ = -9, refilledAt_ = -9;
    std::string lastWeapon_;
    std::array<Item, 3> shown_;
};
