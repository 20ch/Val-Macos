// Neon: Fast Lane (C), Relay Bolt (Q), High Gear (E) and Overdrive (X). Every number is the game's, except where it says "ours".
#pragma once
#include "game/abilities/ability_kit.h"
#include <random>

class Neon : public AbilityKit {
public:
    static constexpr int kMagazine = 40;
    Neon() { refill(); }
    const char* file() const override { return "Neon.abilities"; }
    void refill() override;
    void drop() override;
    void push(Command& c, const Player& player, const World& world, float dt) const override;
    void step(const AbilityInput& in, const Player& player, const World& world, float dt) override;
    void killed(bool byAbility) override;
    bool takesHands() const override { return hands_ != Weapon; }
    bool blocksWeapons() const override { return hands_ == Lane || hands_ == Bolt || hands_ == Slide || (hands_ == Sprint && t_ < kEquip) || (hands_ == Beam && t_ < ready_); }
    float weaponFactor() const override { return factor(); }
    float runs() const override { return hands_ == Weapon ? 1 : factor(); }
    const char* holding() const override { return hands_ == Beam || (hands_ == Slide && back_ == Beam) ? "beam" : hands_ == Sprint || hands_ == Slide ? "sprint" : ""; }
    bool rays() const override { return fires_ && !wild_; }
    bool sprinting() const { return sprints_; }
    bool sliding() const { return slide_ < kSlide; }
    bool firing() const { return fires_; }
    float fuel() const { return fuel_; }
    bool overdrive() const { return summoned_; }

private:
    enum Hands { Weapon, Lane, Bolt, Sprint, Slide, Beam };
    static constexpr float kEquip = .6f, kSlide = .6f;
    // Buff_Sprinter_E_Sprint_SpeedBoost: running, or with the beam in the hands
    float factor() const { return sprints_ || hands_ == Beam || (hands_ != Weapon && back_ == Beam) ? 1.35f : 1; }
    void say(const std::string& name, int id = 0, const Vec3& at = {}) { events.push_back({name, id, at, 1}); }
    void take(Hands what);
    void giveBack();
    void stopSprint(const char* why);
    void answer(const AbilityInput& in, const Player& p, const World& world);
    void feel(const AbilityInput& in, const Player& p);
    void tell(const std::string& name, const Vec3& v) { dials.push_back({name, {v.x, v.y, v.z, 0}}); }
    void openLane(const AbilityInput& in, const World& world);
    void stepLanes(float dt);
    void throwBolt(const AbilityInput& in);
    void fly(const World& world, float dt);
    void burst(const Vec3& at, const Vec3& normal, bool last, const World& world);
    void beam(const AbilityInput& in, const Player& p, float dt);
    void burn(float dt);
    void fill();
    void show();

    Hands hands_ = Weapon, back_ = Weapon;  // back: what they return to
    float t_ = 0;
    bool sprints_ = false;
    float fuel_ = 1, ran_ = 0;  // ran: seconds of this sprint
    bool low_ = false;
    int slides_ = 1, lanes_ = 1, bolts_ = 1;
    float slide_ = 9, asksSlide_ = 0;  // seconds of it, and that it still waits for the ground
    Vec3 dash_;
    bool wasBurst_ = false;
    struct Flight { int id; Vec3 vel; int bounces = 0; };
    std::vector<Flight> flights_;
    struct Zone { int id; Vec3 at; float left; };
    std::vector<Zone> zones_;  // about to burst
    int lastId_ = 0;
    bool summoned_ = false, fires_ = false, drawn_ = false;
    bool wild_ = false, bars_ = false;  // wild: the beam, in the air; bars: the sides of the screen are lit
    int runs_ = 0;  // what the air does around her: 0 nothing, 1 she runs, 2 ahead, 3 backwards
    struct Mark { float along; int lane; Vec3 at; float yaw; };
    std::vector<Mark> marks_;  // what the lines of the lane will leave on the ground
    float ready_ = 0, shot_ = 0, rest_ = 0, hot_ = 0, refill_ = 0;  // until it can fire; until the next shot; since the last; until it cools; bullets owed
    int bullets_ = kMagazine;
    std::array<float, kAbilities> asked_{};
    std::mt19937 rng_{5};
};
