// What hangs from a weapon: a mount fixed to it, and a charm in the ring of the mount, which swings as the weapon moves. Read from a file of
// tools/extractor/Weapons/Weapon.Buddy.cs.
#pragma once
#include "game/weapons/hands.h"
#include <filesystem>
#include <memory>

struct BotClip;

struct Buddy {
    static constexpr const char* kVersion = "TRY1";
    std::string name;
    Hands look;  // its model is the mount
    Model charm;
    std::shared_ptr<const BotClip> moves;  // what the charm does all the time, if it has bones
    int ring = 0;                          // of the mount
};
std::shared_ptr<const Buddy> readBuddy(ID3D11Device* d, const std::filesystem::path& file);  // throws when it cannot be read

// A pendulum in the world: it feels its weight and how the weapon pulls from it. The ring only turns as far as the one of the game does, and
// what hangs does not go into the weapon.
class BuddySwing {
public:
    // ring: where it is at rest, from its own space to the world. The same, turned to where the charm hangs now
    Matrix step(const Matrix& ring, float dt);
    void still() { isNew_ = true; }
private:
    Vec3 to_{0, 0, -1}, speed_, at_, going_, pull_;  // to_: where it hangs, one unit long
    bool isNew_ = true;
};
