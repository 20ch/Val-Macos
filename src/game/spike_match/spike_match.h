// Five against five with the spike, as a match of the game: the player and four bots against five. The attackers carry it to a site, plant it and hold
// it; the defenders keep them out, or take it back. First to 13, the sides change after 12 rounds, and at 12 to 12 one round decides. Only rules: no
// video, sound or window. How each bot sees, hears and fights is the one of the deathmatch; here is what they do as a team.
// The squad plays with the player: one of them stays close, and the attackers go to the site the player chooses.
#pragma once
#include "game/deathmatch/deathmatch.h"
#include <algorithm>

class SpikeMatch : public Deathmatch {
public:
    static constexpr int kAllies = 4, kEnemies = 5, kBots = kAllies + kEnemies, kToWin = 13, kHalfTime = 12;
    static constexpr float kBuy = 15, kHalfBuy = 20, kRound = 100, kPlant = 4, kAfter = 6, kCarries = 110;
    static constexpr int kNobody = Spike::kNobody;

    // starts: where the map lets both teams begin, mixed; sites: where the spike goes
    SpikeMatch(const World& world, std::shared_ptr<const Ways> ways, const std::vector<Spot>& starts, const std::vector<BombSite>& sites);
    static DrillPlace place();
    bool isReady() const { return sites_.size() > 1; }  // the map has what it takes

    enum class Phase { Buy, Live, Over };
    enum class How { None, Killed, Time, Exploded, Defused };
    Phase phase() const { return phase_; }
    How how() const { return how_; }
    bool isMine(int who) const { return who < kAllies; }  // plays with the player
    bool attacks() const override { return attack_; }
    std::pair<int, int> won() const { return {won_[0], won_[1]}; }
    int round() const { return won_[0] + won_[1] + 1; }
    bool isLast() const { return won_[0] == kToWin - 1 || won_[1] == kToWin - 1; }  // the match may end in this one
    bool swaps() const { return round() == kHalfTime + 1; }  // the sides have just changed
    int alive(bool mine) const;
    bool isOut(int who) const { return body(who).out; }

    // The spike before it is planted: who has it, or where it lies.
    int carrier() const { return carrier_; }
    std::optional<Vec3> dropped() const { return carrier_ == kNobody && !spike_ ? std::optional(dropped_) : std::nullopt; }
    void drop(const Vec3& at);  // the player leaves it on the ground
    bool canPlant(const Vec3& feet) const;  // of the player, who has it
    void plant() { asksPlant_ = true; }  // on every step the player holds the key
    float planting() const { return planter_ == kPlayer ? planting_ : 0; }
    int planter() const { return planter_; }

    int partner() const { return partner_; }  // the ally that stays close to the player
    size_t target() const { return target_; }  // the site the attackers go to

    bool spotted(int who) const;  // somebody of the team sees that enemy
    bool hasRounds() const override { return true; }
    Spot start() const override;
    void nextRound() override;

    std::optional<Spot> forced;  // tests: the player starts there, whatever its side
    std::optional<bool> first;   // the same: whether it attacks first

    void reset(unsigned seed) override;
    void playerDied() override;
    void playerBack() override;
    Command steer(Command c) const override { return phase_ == Phase::Buy && !ended_ ? c : Deathmatch::steer(c); }  // around its start while it buys
    void confine(Player& p) override;
    void struck(size_t which, int by, float taken, bool killed) override;
    void tick(float dt) override;
    std::optional<Vec3> appear(size_t which, const std::vector<Bot>& list, const Vec3& eye) override;
    void prepare(size_t which, Bot& b, float dt) override;
    bool arrived(size_t, const Bot&) override { return false; }
    void died(size_t which) override;
    bool over() const override { return phase_ == Phase::Over && since_ > kAfter && !ended_; }
    bool holds() const override { return wait_ > 0 || ended_; }
    std::optional<std::pair<int, int>> score() const override { return won(); }
    std::optional<float> clock() const override { return spike_ ? std::nullopt : std::optional(left_); }
    int remaining() const override { return alive(false); }
    int number() const override { return me_.streak; }
    News news() const override;
private:
    struct Site {
        std::string letter;
        std::vector<BombSite> boxes;  // one or more
        bool holds(const Vec3& feet) const { return std::any_of(boxes.begin(), boxes.end(), [&](const BombSite& b) { return b.holds(feet); }); }
        Vec3 middle;
        std::vector<Vec3> plants, guards;  // where the spike goes, and from where the place is held
        std::vector<Vec3> comes;  // the way of the attackers to it
    };
    // What one does for its team in this round.
    struct Task {
        size_t site = 0;
        std::optional<Vec3> post;
        float waits = 0;      // before leaving the start
        bool lurks = false;   // goes around, and comes later
        bool there = false;
    };
    bool areFoes(int a, int b) const override { return isMine(a) != isMine(b); }
    void scored(int) override {}
    void roam(Mind& m, const Vec3& feet) override;
    bool chases(const Mind& m, const Vec3& at) override;
    bool busy(size_t which) const override { return planter_ == int(which) || defuser_ == int(which); }
    bool isAttacker(int who) const { return isMine(who) == attack_; }
    void begin();
    void plan();
    void finish(bool mine, How how);
    void carrySpike(float dt);
    void tell();
    void together(float dt);
    void goTo(size_t site);
    std::optional<Vec3> beside(const Vec3& feet);  // a place next to the player, out of its aim
    std::optional<Vec3> watches(const Vec3& at, float least, float most, const Vec3& feet);  // a place with that one in sight
    std::vector<std::pair<Vec3, float>> starts_[2];  // of the attackers and of the defenders
    std::vector<Site> sites_;
    std::vector<Task> tasks_;
    Phase phase_ = Phase::Buy;
    How how_ = How::None;
    bool attack_ = true, began_ = true, asksPlant_ = false, lastMine_ = false;
    int won_[2]{};
    float since_ = 0;
    size_t target_ = 0;  // the site of this round
    int carrier_ = kNobody, planter_ = kNobody, defuser_ = kNobody, partner_ = kNobody;
    float planting_ = 0, calm_ = 0;
    Vec3 dropped_, plantAt_, inside_;  // inside_: the last place of the player behind the barrier of its start
    float looksAgain_ = 0;  // seconds until the squad looks again at what the player does
    float refuses_ = 0;  // seconds until the player may take again what it dropped
    float plantYaw_ = 0;
    float alarm_[4]{99, 99, 99, 99};  // seconds since the enemy was seen near each site
};
