// The deathmatch: everybody against everybody in the whole map, until somebody gets to the kills or the clock runs out. Whoever dies comes
// back somewhere quiet, and a kill gives the life back. Only rules: no video, sound or window.
// Each bot knows only what it saw and heard by itself (Mind). It goes around the map with the aim on the corner somebody would come out of,
// goes after what it hears or waits for it, leaves to reload, and comes back from another side.
#pragma once
#include "game/drills/drill.h"
#include "game/drills/instincts.h"
#include "game/maps/ways.h"
#include <memory>
#include <random>

class Deathmatch : public Drill {
public:
    static constexpr int kKills = 40, kMostBots = 13;
    static constexpr float kSeconds = 540, kBack = 2, kShown = 7;  // until the player comes back; how long the end stays
    static constexpr int kPlayer = -1;

    Deathmatch(const World& world, std::shared_ptr<const Ways> ways, const Vec3& start, int bots);
    static DrillPlace place(int bots);

    struct Standing {
        int who = kPlayer;  // place in the list of the bots
        int agent = -1;     // as in Bot
        int kills = 0, deaths = 0, assists = 0, best = 0;
        int score = 0;  // of combat
        bool alive = true;
    };
    std::vector<Standing> table() const;  // the one who wins first
    int rank() const;  // of the player, from 1
    int streakOf(int who) const { return body(who).streak; }
    // Comp_TimedKillStreak: each kill gives some seconds for the next one. What is left of them, and how many they were.
    struct Window { float left = 0, whole = 1; };
    Window window() const { return {me_.time, me_.whole}; }
    // Comp_RespawnAfterDeath: nothing hurts who has just come back, until it moves or shoots.
    bool isShielded(int who) const { return !hasRounds() && body(who).shield > 0; }
    void playerHurt(int by, float taken) { wound(by, kPlayer, taken); }
    void playerKilled(int by);  // before playerDied
    void playerLooks(float yaw) { me_.yaw = yaw; }
    float lasted() const { return kSeconds - left_; }
    struct Spot { Vec3 pos; float yaw = 0; };
    std::optional<Spot> playerSpot();  // where the player comes back
    // The matches in rounds: where the player starts the one being played, and the one after it.
    virtual bool hasRounds() const { return false; }
    virtual Spot start() const { return {}; }
    virtual void nextRound() {}
    bool finished() const { return ended_ && sinceEnd_ > kShown; }
    bool ended() const { return ended_; }
    size_t spots() const { return spots_.size(); }
    const std::vector<Vec3>& spotList() const { return spots_; }

    void reset(unsigned seed) override;
    void playerDied() override;
    void playerBack() override;
    Command steer(Command c) const override;
    void confine(Player& p) override;
    void heard(const Vec3& from) override;
    void fired(size_t which, BotGun gun, const Vec3& from) override;
    bool guards(size_t which) const override { return which < bodies_.size() && isShielded(int(which)); }
    void struck(size_t which, int by, float taken, bool killed) override;
    int agentOf(size_t which) const override { return which < minds_.size() ? minds_[which].agent : -1; }
    int number() const override { return me_.streak; }
    std::vector<std::pair<const char*, std::string>> columns() const override { return {}; }
    bool over() const override { return !ended_ && me_.out && me_.since > kBack; }
    bool holds() const override { return wait_ > 0 || ended_; }
    std::optional<std::pair<int, int>> score() const override;  // the player, and the best of the others
    std::optional<float> clock() const override { return left_; }
    int remaining() const override { return -1; }
    News news() const override;

    void tick(float dt) override;
    std::optional<Vec3> appear(size_t which, const std::vector<Bot>& list, const Vec3& eye) override;
    void prepare(size_t which, Bot& b, float dt) override;
    Command drive(size_t which, const Bot& b, float dt) override;
    bool arrived(size_t which, const Bot& b) override;  // fell where there is no way out of: it comes back somewhere else
    void died(size_t which) override;
protected:
    struct Mind;
    // What another match played by the same bots changes (SpikeMatch, Skirmish).
    virtual bool areFoes(int a, int b) const { return a != b; }
    virtual void scored(int by) { if (body(by).kills >= kKills) ended_ = true; }
    virtual void roam(Mind& m, const Vec3& feet);  // with nobody around: where it goes next
    virtual bool chases(const Mind&, const Vec3& /*at*/) { return true; }  // may leave what it does for somebody there
    virtual bool busy(size_t /*which*/) const { return false; }  // it has its hands full: it neither thinks nor moves
    size_t placeIn(const Mind& m) const { return size_t(&m - minds_.data()); }
    static constexpr float kNever = 99;
    struct Score { int kills = 0, deaths = 0, assists = 0, streak = 0, best = 0; float damage = 0; };
    // What everybody can be seen or heard doing, in this step.
    struct Body : Score {
        Vec3 feet, vel;
        float eye = 155, yaw = 0, steps = 0, since = 0;  // steps: until the next one is heard; since: dead for
        bool out = true;
        float shield = 0, time = 0, whole = 1;  // seconds left of both; see isShielded and window
        std::vector<float> from;  // what each one took from it in this life, by placeOf
    };
    // What one of them knows of another.
    struct Memory {
        Vec3 at, way;  // where it was, and how it moved
        float seen = kNever, heard = kNever;  // seconds ago
        bool inSight = false;
    };
    enum class Does { Roams, Hunts, Holds, Hides };
    struct Mind {
        int agent = -1;
        BotGun gun = BotGun::Vandal;
        float talent = 1, bold = .5f;  // bold: how much it goes for the others, from 0 to 1
        bool placed = false;
        std::vector<Memory> of;  // of each bot and, at the end, of the player
        int foe = -2;  // -2: nobody
        Does does = Does::Roams;
        SpikeRun run;
        bool runs = false;
        Vec3 goal, looks;  // where it goes; what it looks at
        bool hasLook = false, quiet = false;
        float holds = 0, since = 0;  // seconds to wait, and doing this
        float thinks = 0, glances = 0, glance = 0;  // until it thinks; until it looks to a side, and for how long
        Vec3 aside;
        float swings = 0, lost = kNever, hurt = kNever, hides = 0;  // goes on moving after seeing somebody; without sight; since it was hit; until it may hide again
        float astray = 0;  // seconds out of them
        int hurtBy = -2;
        bool fights = false;
        Instincts hand;
    };
    size_t placeOf(int who) const { return who < 0 ? minds_.size() : size_t(who); }
    Body& body(int who) { return who < 0 ? me_ : bodies_[size_t(who)]; }
    const Body& body(int who) const { return who < 0 ? me_ : bodies_[size_t(who)]; }
    void arrives(size_t which, const Vec3& at, BotGun gun);
    BotGun drawnGun();
    void noise(int who, const Vec3& at, float reach);
    void look(size_t which, const Bot& b);
    void think(size_t which, Bot& b);
    void choose(size_t which, Bot& b);
    bool go(Mind& m, const Vec3& from, const Vec3& to, Does does, float most = 9000);
    bool hunt(Mind& m, const Vec3& feet, const Vec3& at);
    bool hide(Mind& m, const Vec3& feet, const Vec3& from);
    void hold(Mind& m, float seconds, std::optional<Vec3> at = {});
    void watchWay(size_t which, const Bot& b);
    Vec3 open(const Vec3& eyes) const;  // the longest way to look from there
    std::optional<Vec3> quiet(const std::vector<Vec3>& away);  // a place to come back, far from those
    void wound(int by, int who, float taken);
    void kill(int by, int who);
    void runs(Body& b, float dt);  // the clocks of who is alive
    float between(float a, float b) { return std::uniform_real_distribution<float>(a, b)(rng_); }

    const World* world_;
    std::shared_ptr<const Ways> ways_;
    std::vector<int> main_;  // the points of the ways one can go to and come back from
    std::vector<char> isMain_;  // of each point of the ways
    std::vector<Vec3> spots_;
    std::mt19937 rng_{1};
    std::vector<Mind> minds_;
    std::vector<Body> bodies_;
    Body me_;
    std::vector<Vec3> lately_;  // where the last ones came back
    float left_ = kSeconds, sinceEnd_ = 0;
    bool ended_ = false, thought_ = false;  // thought_: one of them, in this step
};
