// The abilities of an agent, without video or sound. Each agent has its own rules on top of this; the application only knows the kit:
// it hands in the keys, moves the player with what the kit asks for and plays the events by their names, which are the ones in the
// file of the agent (tools/extractor/Weapons/Weapon.Abilities.cs).
#pragma once
#include "game/player/movement.h"
#include <array>
#include <memory>
#include <string>
#include <vector>

enum AbilityKey { AbilityC, AbilityQ, AbilityE, AbilityX, kAbilities };

struct AbilitySlot {
    int charges = 0, most = 1;
    bool ready = false;  // can be used now, or is being used
    bool held = false;   // what is in the hands
};

struct AbilityInput {
    std::array<bool, kAbilities> down{}, clicked{};
    bool fire = false, burst = false;  // the two buttons of the mouse
    bool leaves = false;  // a weapon was asked for
    Vec3 eye, look{1, 0, 0};
    Command moves;  // what the feet were asked to do
};

// What sight does not go through, and bullets do.
struct SmokeCloud {
    int id = 0;
    Vec3 center;
    float age = 0;
    float radius() const;
    float left() const;  // seconds until it starts to vanish
    bool gone() const;
};

// Two walls that hide what is behind them and hurt whoever goes through (Neon).
struct ElectricLane {
    int id = 0;
    struct Point { Vec3 at; float along = 0; };  // on the ground; cm from where it was cast
    std::array<std::vector<Point>, 2> walls;  // the one to the right first
    Vec3 along{1, 0, 0};
    float length = 0, age = 0;
    float lowered = 0, fade = 0, tells = 0;  // how far its waves went, and how much of it is gone; from 0 to 1
    bool hides = false, hurts = false;
    float opened = -1;  // seconds since its walls began to rise; below 0: not yet
    float height(float along) const;  // now, at so many cm from its start
};

// What a burst does to whoever is near.
struct AbilityShock {
    Vec3 at;
    float radius = 0, seconds = 0;
};

// Something thrown that is still in the air.
struct Thrown {
    int id = 0;
    Vec3 pos, before, vel;
    float age = 0;
    Vec3 apart;  // it is seen that far from where it is
    float yawing = 0, pitching = 0;  // how much it has been turning; from 1 on it sounds the same
};

// Shots of an ability that hits as a bullet does.
struct AbilityShot {
    int count = 1;
    float spread = 0;  // degrees
    Vec3 from, dir;
    int first = 0;  // which of what is held left first: the hands may already have something else
    bool wild = false;  // of the beam, in the air: loose shots and not one line
    enum Kind { Dagger, Lightning } kind = Dagger;
};

struct AbilityEvent {
    std::string name;
    int id = 0;  // of the thing it is about
    Vec3 at;
    float strength = 1;  // of its sounds
    float yaw = 0;  // how its effects are turned in the world
};

// A number of the materials of its effects, by its name in the file of the agent: a place, a way or only the first of the four.
struct AbilityDial {
    std::string name;
    std::array<float, 4> value{};
};

class AbilityKit {
public:
    virtual ~AbilityKit() = default;
    virtual const char* file() const = 0;  // of what is seen and heard of it
    virtual void refill() = 0;  // another round: everything is back
    virtual void drop() = 0;    // the player died: what was in the hands is lost
    // Before a step of the movement: what the abilities do to it. It changes nothing, because the camera asks for it between two steps.
    virtual void push(Command& c, const Player& player, const World& world, float dt) const = 0;
    virtual void step(const AbilityInput& in, const Player& player, const World& world, float dt) = 0;  // after it
    virtual void killed(bool byAbility) = 0;
    virtual bool takesHands() const = 0;  // the weapon is away
    virtual bool blocksWeapons() const = 0;  // and cannot be asked for
    virtual float weaponFactor() const { return 1; }  // of the speed, while it takes the hands
    virtual float runs() const { return 1; }          // the same, for what goes by how fast one runs
    virtual bool rays() const { return false; }       // a beam leaves the hand now
    virtual const char* holding() const = 0;          // the first word of the clips of what is in the hands; empty: nothing that goes on

    bool endless = false;  // nothing is spent. In a match it always is, and only the round and the kills give it back
    enum Returns { AsUsual, Quickly, AtOnce } returns = AsUsual;  // how the weapon comes back; as usual: quickly after what blocked it
    std::array<AbilitySlot, kAbilities> slots;
    struct Points { int now = 0, most = 0; bool active = false; } ultimate;
    struct Kills { int now = 0, needed = 0; } recharge;  // of the ability that comes back with kills
    struct Timer { float left = 0, whole = 0; const char* says = ""; } timer;  // of the bar over the abilities; whole 0: none
    float turning = 0;  // from 0, looking straight ahead, to 1, turning: the air sounds different
    int ammo = -1, magazine = 0;  // of what is in the hands; -1: nothing that is counted
    std::vector<SmokeCloud> clouds;
    std::vector<Thrown> thrown;
    std::vector<AbilityEvent> events;  // whoever reads them empties the list
    std::vector<AbilityShot> shots;    // the same
    std::vector<AbilityDial> dials;    // the same
    std::vector<AbilityShock> shocks;  // the same
    std::vector<ElectricLane> lanes;
};

std::unique_ptr<AbilityKit> kitOf(const std::string& agent);  // by the name of its file; null: none yet

// A piece of a curve of the game: two points with their slopes.
float curvePiece(float t, float t0, float v0, float s0, float t1, float v1, float s1);
