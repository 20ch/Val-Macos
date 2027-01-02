// Fixed step player movement. Unit: 1 uu = 1 cm, Z up.
// Independent of window, video and FPS.
#pragma once
#include "engine/physics/collision.h"
#include <array>

struct MovementSettings {
    float maxSpeed = 675, acceleration = 3675, friction = 4.75f, minFriction = 900, braking = 3000;
    float overspeedDecay = 1300;
    float weaponFactor = 0.8f;
    float walkFactor = 0.6f, crouchFactor = 0.35f, airFactor = 1.1f;
    float airLimit = 75;  // in the air, only accelerates up to this speed in the requested direction
    float airCounter = 0.5f;  // and with half the strength when it is nearly opposite (150 degrees or more)
    float crouchedJump = 0.975f;
    float jumpHeight = 115, jumpTime = 0.675f, airControl = 0.45f;
    float radius = 42, height = 196, crouchedHeight = 156, stair = 45;
    float standingEye = 175, crouchedEye = 135, crouchTime = 0.275f;
    float slowOnLanding = 1, slowWhenHit = 1;  // 0 turns off, 1 is the game value
};

struct Command {
    float forward = 0, side = 0;  // -1 to 1
    float yaw = 0;  // radians
    bool jump = false, crouch = false, walk = false;
    bool jumpHeld = false;
    // of the abilities: added to the speed after everything else (uu/s2), and times the gravity and the most speed
    Vec3 force;
    float gravity = 1, top = 1;
    float aside = 0, slanted = 0;  // running fast: the acceleration to the sides, and between two ways; 0 leaves it as it is
    float pitch = 0;  // radians; only the ropes look at it
    bool use = false;  // takes a rope or lets it go
};

// What a bullet that hits does to the speed. Each kind has its own strength and time; with several at once the slowest wins.
enum class Tag { Bullet, FarPellet, ThroughWall };

struct Player {
    Vec3 pos, vel;  // pos is at the feet
    float height = 196, eye = 175;
    bool onGround = false;
    bool softly = false;  // the last time it was on the ground, it walked or was crouched
    float groundZ = 0;  // height of the support point
    float smooth = 0;  // camera deviation that hides the jump when going up or down a step
    float smoothSpeed = 0, climb = 0;  // of that deviation; how fast the ground walked on goes up
    float output = 0, apex = 0;  // middle of the body when leaving the ground and at the highest point
    float peakFeet = -1e30f;  // greatest feet height since leaving the ground
    float tLanded = 9, landingForce = 0;  // seconds since landing
    Vec3 wall;  // speed that the wall touched in this step took; zero without one
    int rope = -1;  // the one it holds (game/player/rope)
    float along = 0, ride = 0, ropeWait = 0;  // where on it, how fast, and seconds until the key works again
    Vec3 aside;  // from the rope, right after taking it
    std::array<float, 3> tTagged{9, 9, 9};  // seconds since the last hit of each kind of Tag
    void tag(Tag t) { tTagged[size_t(t)] = 0; }
};

// another living character: blocks the way
struct OtherBody {
    Vec3 pos;
    float height = 196;
};

inline constexpr float kStep = 1.0f / 128.0f;

float horizontalSpeed(const Player& j);
float landingSlowdown(float t);  // fraction of the speed, t in seconds after landing
float tagSlowdown(Tag tag, float t);  // same, after being hit
float tagged(const Player& j);  // from 0 to 1, how much of the speed the hits are taking now
void stepMovement(Player& j, const Command& c, const MovementSettings& a, const World& world, float dt = kStep,
    const std::vector<OtherBody>* bodies = nullptr);
