// Neon: the numbers of her abilities, and every way one of them meets another.
#include "game/abilities/neon.h"
#include <cmath>
#include <cstdio>
#include <functional>

static int failures = 0;

static void verifies(const char* name, float value, float lo, float hi) {
    const bool ok = value >= lo && value <= hi;
    std::printf("%s %-62s %.3f (expected %.3f to %.3f)\n", ok ? "ok   " : "FAIL", name, value, lo, hi);
    failures += !ok;
}

struct Match {
    World world;
    Player p;
    Neon kit;
    AbilityInput in;
    float t = 0;

    explicit Match(std::initializer_list<Box> boxes) {
        for (const Box& b : boxes) world.add(b);
        world.prepare();
        p.pos.z = 1;
        run(.5f);
    }
    void step() {
        MovementSettings a;
        a.weaponFactor = kit.takesHands() ? kit.weaponFactor() : .8f;
        Command c = in.moves;
        kit.push(c, p, world, kStep);
        stepMovement(p, c, a, world);
        in.eye = p.pos + Vec3{0, 0, p.eye};
        kit.step(in, p, world, kStep);
        in.clicked = {};
        in.moves.jump = false;
        t += kStep;
    }
    void run(float seconds, const std::function<void()>& each = {}) {
        for (int k = int(std::lround(seconds / kStep)); k > 0; k--) {
            step();
            if (each) each();
        }
    }
    void press(AbilityKey k) { in.clicked[size_t(k)] = true; }
    int heard(const std::string& name) const {
        int n = 0;
        for (const AbilityEvent& e : kit.events) n += e.name == name;
        return n;
    }
};

static const Box kFloor{{-9000, -9000, -50}, {9000, 9000, 0}};

static void sprint() {
    Match m{{kFloor}};
    m.in.moves.forward = 1;
    m.press(AbilityE);
    m.run(.4f);
    verifies("running takes the hands", m.kit.takesHands(), 1, 1);
    m.press(AbilityE);
    m.run(.1f);
    verifies("   and nothing stops it while it gets ready", m.kit.sprinting(), 1, 1);
    m.run(1);
    verifies("running is 35 % faster than with the knife", horizontalSpeed(m.p), 675 * 1.35f - 12, 675 * 1.35f + 5);
    const float fuel = m.kit.fuel();
    m.run(4);
    verifies("the fuel lasts sixteen seconds", 4 / (fuel - m.kit.fuel()), 15.7f, 16.3f);
    m.in.fire = true;
    m.run(.02f);
    m.in.fire = false;
    verifies("firing brings the weapon back", m.kit.takesHands(), 0, 0);
    const float left = m.kit.fuel();
    m.run(5);
    verifies("standing still it comes back in a minute", 5 / (m.kit.fuel() - left), 59, 61);
    m.press(AbilityE);
    m.run(17);
    verifies("without fuel she stops", m.kit.sprinting(), 0, 0);
    verifies("   and says it", float(m.heard("fuel.out") + m.heard("fuel.low")), 2, 2);
}

// ForceModule_Sprinter_E_StrafeReduction
static void aside() {
    Match m{{kFloor}};
    m.in.moves.side = 1;
    m.press(AbilityE);
    m.run(2);
    verifies("to the sides she is no faster than anyone", horizontalSpeed(m.p), 655, 680);
    m.in.moves.forward = 1;
    m.run(2);
    verifies("   and between two ways, somewhat more", horizontalSpeed(m.p), 780, 805);
    m.in.moves.side = 0;
    m.run(2);
    verifies("   but ahead, all of it", horizontalSpeed(m.p), 675 * 1.35f - 12, 675 * 1.35f + 5);
}

static void slide() {
    Match m{{kFloor}};
    m.in.moves.forward = 1;
    m.in.burst = true;
    m.run(.1f);
    verifies("nobody slides with the weapon", m.kit.sliding(), 0, 0);
    m.in.burst = false;
    m.press(AbilityE);
    m.run(1.2f);
    const Vec3 from = m.p.pos;
    m.in.burst = true;
    m.step();
    verifies("the slide", m.kit.sliding(), 1, 1);
    float fast = 0, low = 999;
    m.run(.6f, [&] { fast = std::max(fast, horizontalSpeed(m.p)), low = std::min(low, m.p.height); });
    verifies("   goes at 1200, less what the floor takes in each step", fast, 1080, 1210);
    verifies("   crouched", low, 150, 160);
    verifies("   for 0.6 seconds", m.p.pos.x - from.x, 640, 760);
    m.run(.25f);
    verifies("   and the weapon is back 0.2 later, at once", float(!m.kit.takesHands()) + float(m.heard("slide")), 2, 2);
    m.in.burst = false;
    m.press(AbilityE);
    m.run(1);
    m.in.burst = true;
    m.run(.1f);
    verifies("there is only one", float(m.heard("slide")), 1, 1);
    m.in.burst = false;
    m.kit.killed(false);
    m.run(.02f);
    verifies("one kill does not bring it back", float(m.kit.slots[AbilityE].charges), 0, 0);
    m.kit.killed(false);
    m.run(.02f);
    verifies("two do", float(m.kit.slots[AbilityE].charges), 1, 1);
    Match wall{{kFloor, {{1200, -500, 0}, {1300, 500, 400}}}};
    wall.in.moves.forward = 1;
    wall.press(AbilityE);
    wall.run(1);
    wall.in.burst = true;
    wall.run(.5f);
    verifies("a wall stops it", wall.kit.sliding(), 0, 0);
}

static void lane() {
    Match m{{kFloor, {{3000, -2000, 0}, {3100, 2000, 800}}}};
    m.press(AbilityC);
    m.step();
    verifies("the lane takes the hands", m.kit.takesHands(), 1, 1);
    verifies("   and has two walls", m.kit.lanes.size() == 1 ? float(m.kit.lanes[0].walls[0].size()) : 0, 22, 26);
    verifies("   3.5 m apart", m.kit.lanes[0].walls[0][3].at.y - m.kit.lanes[0].walls[1][3].at.y, 349, 351);
    verifies("   up to the wall in front", m.kit.lanes[0].walls[0].back().at.x, 2700, 3000);
    m.run(.3f);
    verifies("nothing rises yet", m.kit.lanes[0].height(0), 0, 0);
    m.run(.9f);
    verifies("they are 6.75 m tall", m.kit.lanes[0].height(2500), 674, 676);
    verifies("   and hurt", m.kit.lanes[0].hurts, 1, 1);
    verifies("the weapon is back after a second", m.kit.takesHands(), 0, 0);
    m.world.curtains = {{m.kit.lanes[0].walls[0][2].at, m.kit.lanes[0].walls[0][9].at, 675, 675}};
    verifies("nobody sees through them", m.world.sees({600, 0, 150}, {600, 900, 150}), 0, 0);
    verifies("   but over them", m.world.sees({600, 0, 1500}, {600, 900, 900}), 1, 1);
    verifies("   and along them", m.world.sees({0, 0, 150}, {1500, 0, 150}), 1, 1);
    m.run(3.9f);
    verifies("they last four seconds", m.kit.lanes.empty() ? 0.f : float(m.kit.lanes[0].hides), 0, 0);
    m.run(2);
    verifies("   and are gone two later", float(m.kit.lanes.size()), 0, 0);
}

static void bolt() {
    Match m{{kFloor, {{2000, -3000, 0}, {2100, 3000, 900}}}};
    m.press(AbilityQ);
    m.step();
    float first = -1, second = -1, t = 0;
    std::vector<Vec3> bursts;
    m.run(4, [&] {
        t += kStep;
        for (const AbilityShock& s : m.kit.shocks) {
            (bursts.empty() ? first : second) = t;
            bursts.push_back(s.at);
        }
        m.kit.shocks.clear();
    });
    verifies("the bolt bursts twice", float(bursts.size()), 2, 2);
    if (bursts.size() != 2) return;
    verifies("   a second after it hits the wall 20 m away", first, 1.45f, 1.55f);
    verifies("   under it, out of the wall", bursts[0].x, 1880, 1920);
    verifies("   on the ground", std::fabs(bursts[0].z) + std::fabs(bursts[1].z), 0, 2);
    verifies("   and again where it goes after the bounce", second - first, .05f, 2.5f);
    verifies("there is one of them", float(m.kit.slots[AbilityQ].charges), 0, 0);
    Match run{{kFloor}};
    run.in.moves.forward = 1;
    run.press(AbilityE);
    run.run(1);
    run.press(AbilityQ);
    run.run(.4f);
    verifies("thrown while she runs, she does not stop", horizontalSpeed(run.p), 890, 920);
    run.run(.5f);
    verifies("   and goes on afterwards", run.kit.sprinting(), 1, 1);
}

static void overdrive() {
    Match m{{kFloor}};
    m.in.moves.forward = 1;
    m.press(AbilityX);
    m.in.fire = true;
    m.run(.9f);
    verifies("the beam needs a second", float(m.kit.shots.size()), 0, 0);
    m.run(1.1f);
    verifies("twenty shots for each second", float(m.kit.shots.size()), 19, 21);
    bool straight = true;
    for (const AbilityShot& s : m.kit.shots) straight &= s.dir.x > .9999f;
    verifies("   straight ahead, also running", straight, 1, 1);
    verifies("   which is as fast as high gear", horizontalSpeed(m.p), 890, 920);
    m.run(1.2f);
    verifies("forty of them", float(m.kit.shots.size()), 40, 40);
    m.run(.5f);
    verifies("   and then it cools for a second", float(m.heard("beam.empty")), 1, 1);
    m.in.fire = false;
    m.run(2);
    verifies("they come back by themselves", float(m.kit.ammo), 30, 40);
    const float fuel = m.kit.fuel();
    m.run(1);
    verifies("it lasts ten seconds", 1 / (fuel - m.kit.fuel()), 9.8f, 10.2f);
    m.kit.killed(true);
    verifies("   and each kill fills it again", m.kit.fuel(), 1, 1);
    m.in.burst = true;
    m.step();
    verifies("she slides with it", m.kit.sliding(), 1, 1);
    m.in.burst = false;
    m.run(.7f);
    verifies("   and still holds it", float(m.kit.ammo >= 0), 1, 1);
    m.in.leaves = true;
    m.step();
    m.in.leaves = false;
    verifies("it can be put away", m.kit.takesHands(), 0, 0);
    m.press(AbilityX);
    m.run(.4f);
    verifies("   and taken again", float(m.kit.ammo >= 0), 1, 1);
    m.run(11);
    verifies("until it ends", float(m.kit.takesHands()) + float(m.kit.overdrive()), 0, 0);
    m.press(AbilityX);
    m.run(.1f);
    verifies("   and there is no other without points", m.kit.overdrive(), 0, 0);
    for (int k = 0; k < 8; k++) m.kit.killed(false);
    m.press(AbilityX);
    m.run(.1f);
    verifies("   which are eight kills", m.kit.overdrive(), 1, 1);
    Match both{{kFloor}};
    both.in.moves.forward = 1;
    both.press(AbilityX);
    both.run(1.1f);
    both.in.fire = true;
    both.run(.1f);
    both.in.burst = true;
    both.step();
    both.in.burst = false;
    verifies("with the beam she slides too", both.kit.sliding(), 1, 1);
    both.kit.shots.clear();
    both.run(.3f);
    verifies("   and goes on firing", float(both.kit.shots.size()), 5, 7);
    Match air{{kFloor}};
    air.press(AbilityX);
    air.run(1.1f);
    air.in.moves.jump = true;
    air.in.fire = true;
    air.step();
    air.kit.shots.clear();
    air.run(.4f);
    float off = 0;
    for (const AbilityShot& s : air.kit.shots) off = std::max(off, std::acos(std::min(1.f, s.dir.x)) * 57.29578f);
    verifies("in the air it scatters", off, 2, 7.1f);
}

static void falls() {
    Match m{{kFloor}};
    for (const AbilityKey k : {AbilityE, AbilityC, AbilityQ, AbilityX}) {
        m.kit.refill();
        m.press(k);
        m.run(.3f);
        m.kit.drop();
        verifies("whoever dies holds nothing", float(m.kit.takesHands()) + float(m.kit.sprinting()) + float(m.kit.overdrive()), 0, 0);
    }
    m.kit.refill();
    verifies("another round brings everything back", float(m.kit.slots[AbilityC].charges + m.kit.slots[AbilityQ].charges + m.kit.slots[AbilityE].charges) + m.kit.fuel(), 4, 4);
}

int main() {
    sprint();
    aside();
    slide();
    lane();
    bolt();
    overdrive();
    falls();
    std::printf("%d failures\n", failures);
    return failures != 0;
}
