// What hangs from a weapon: it points down, swings when the weapon moves, calms down and stays where its ring lets it.
#include "game/weapons/buddy.h"
#include <algorithm>
#include <cmath>
#include <cstdio>

static int failures = 0;
static void verifies(const char* name, float value, float from, float to) {
    const bool ok = value >= from && value <= to;
    std::printf("%s %-60s %.3f (expected %.3f to %.3f)\n", ok ? "ok   " : "FAIL", name, value, from, to);
    failures += !ok;
}

namespace {
    constexpr float kStep = 1 / 120.f;
    Matrix at(const Vec3& p, Quat q = {}) { return matrix({q, p, {1, 1, 1}}); }
    Quat around(const Vec3& axis, float a) { return {axis.x * std::sin(a / 2), axis.y * std::sin(a / 2), axis.z * std::sin(a / 2), std::cos(a / 2)}; }
    Vec3 hangs(const Matrix& ring) { return {-ring[8], -ring[9], -ring[10]}; }
}

int main() {
    BuddySwing s;
    Matrix m{};
    for (int k = 0; k < 120; k++) m = s.step(at({0, 0, 0}), kStep);
    verifies("still, it points down", hangs(m).z, -1.001f, -.999f);
    verifies("   and stays in its place", std::hypot(m[12], m[13], m[14]), 0, 1e-4f);

    // the weapon starts to go to the left at once
    float most = 0, left = 0;
    for (int k = 1; k <= 30; k++) {
        m = s.step(at({-float(k) * 540 * kStep, 0, 0}), kStep);
        most = std::max(most, hangs(m).x);
    }
    verifies("it stays behind when the weapon leaves", most, .1f, .999f);
    for (int k = 0; k < 360; k++) {
        m = s.step(at({-30 * 540 * kStep, 0, 0}), kStep);
        if (k > 240) left = std::max(left, 1 + hangs(m).z);
    }
    verifies("   and calms down", left, 0, .002f);

    // a weapon that leans: what hangs goes on pointing down, as far as the ring turns
    BuddySwing leaning;
    for (int k = 0; k < 240; k++) m = leaning.step(at({}, around({0, 1, 0}, 1)), kStep);
    verifies("from a weapon that leans it still points down", hangs(m).z, -1.001f, -.995f);
    BuddySwing over;
    for (int k = 0; k < 240; k++) m = over.step(at({}, around({0, 1, 0}, 3.1415927f)), kStep);
    verifies("upside down, the ring stops it", -hangs(m).z, -1, -.05f);

    // the side of the weapon is +Y
    BuddySwing pushed;
    float into = -1;
    for (int k = 0; k < 240; k++) into = std::max(into, hangs(pushed.step(at({0, -float(k % 20) * 9, 0}), kStep)).y);
    verifies("it does not go into the weapon", into, -1, .13f);

    // in the left hand everything is seen in a mirror
    BuddySwing other;
    for (int k = 0; k < 120; k++) m = other.step(mirrored(at({0, 0, 0})), kStep);
    verifies("in the left hand it points down too", hangs(m).z, -1.001f, -.999f);
    verifies("   and is still a mirror", isMirrored(m), 1, 1);

    for (int k = 0; k < 60; k++) m = s.step(at({-float(k) * 5000, 0, 0}), .5f);
    verifies("nothing breaks it", m[0] == m[0] && std::fabs(hangs(m).z) <= 1.001f, 1, 1);
    return failures != 0;
}
