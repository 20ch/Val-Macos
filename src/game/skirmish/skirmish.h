// One against one in a small arena: each round both start at one end, and whoever falls gives it to the other. The ends change after each round,
// and the first to ten wins. Only rules: no video, sound or window. How the bot sees, hears and fights is the one of the deathmatch.
#pragma once
#include "game/deathmatch/deathmatch.h"
#include <array>

class Skirmish : public Deathmatch {
public:
    static constexpr int kToWin = 10;
    static constexpr float kReady = 6, kFirst = 10, kRound = 75, kTold = 25, kAfter = 2.6f;  // kTold: the last seconds, when both know where the other is

    Skirmish(const World& world, std::shared_ptr<const Ways> ways, const std::array<Spot, 2>& ends);
    static DrillPlace place();
    enum class Phase { Ready, Live, Over };
    Phase phase() const { return phase_; }
    bool told() const { return phase_ == Phase::Live && left_ < kTold; }
    int round() const { return won_[0] + won_[1] + drawn_ + 1; }
    bool isLast() const { return won_[0] == kToWin - 1 || won_[1] == kToWin - 1; }
    void arm(BotGun gun);  // what the player brings, and the bot too

    bool hasRounds() const override { return true; }
    Spot start() const override { return ends_[size_t(end_)]; }
    void nextRound() override;
    void reset(unsigned seed) override;
    void playerDied() override;
    void tick(float dt) override;
    std::optional<Vec3> appear(size_t which, const std::vector<Bot>& list, const Vec3& eye) override;
    void prepare(size_t which, Bot& b, float dt) override;
    bool arrived(size_t, const Bot&) override { return false; }
    void died(size_t which) override;
    bool attacks() const override { return end_ == 0; }
    bool over() const override { return phase_ == Phase::Over && since_ > kAfter && !ended_; }
    std::optional<std::pair<int, int>> score() const override { return std::pair{won_[0], won_[1]}; }
    int remaining() const override { return phase_ == Phase::Live ? 1 : 0; }
    News news() const override;
private:
    void scored(int) override {}
    void roam(Mind& m, const Vec3& feet) override;
    void begin();
    void finish(int who);  // 0: the player; 1: the bot; 2: nobody
    std::array<Spot, 2> ends_;
    BotGun gun_ = BotGun::Vandal;
    Phase phase_ = Phase::Ready;
    int won_[2]{}, drawn_ = 0, last_ = 0, end_ = 0;
    float since_ = 0;
};
