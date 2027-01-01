// The ropes one climbs and the cables one rides: who holds one goes along it, up when looking up, and lets go with the key or with a jump.
// Independent of window, video and FPS, like the movement.
#pragma once
#include "engine/assets/map_file.h"
#include "game/player/movement.h"

// The rope this body can take, or -1.
int ropeAtHand(const Player& j, const std::vector<RopeCpu>& ropes);
Vec3 ropePoint(const RopeCpu& r, float along);  // along: cm from its first point
float ropeNearest(const RopeCpu& r, const Vec3& p);
// Moves who is on a rope, or takes one when asked. false: there is no rope in this step, and the body walks.
bool stepRope(Player& j, const Command& c, const std::vector<RopeCpu>& ropes, float dt);
