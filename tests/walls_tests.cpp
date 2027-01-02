// Bullets through walls, what moves or breaks in a map, and the noise of the feet.
#include "game/maps/map_parts.h"
#include "game/player/footsteps.h"
#include "game/weapons/penetration.h"
#include <array>
#include <cmath>
#include <cstdio>
#include <string>

static int failures = 0;

static void verifies(const char* name, float value, float lo, float hi) {
    const bool ok = value >= lo && value <= hi;
    std::printf("%s %-46s %.3f (expected %.3f to %.3f)\n", ok ? "ok   " : "FAIL", name, value, lo, hi);
    failures += !ok;
}

enum { Hard, Soft, Nothing, Never };  // surfaces of the test
static const WallRules kRules{{1, .25f, 0, 100000}, {{0.f, 1.f}, {1.f, .9f}, {25.f, .6f}, {50.f, .5f}, {99.f, .3f}, {100.f, 0.f}}};

static Box slab(float from, float until) { return {{from, -500, -500}, {until, 500, 500}}; }

static World create(std::initializer_list<std::pair<Box, int>> walls) {
    World m;
    for (const auto& [box, surface] : walls) m.add(box, 0, surface);
    m.prepare();
    return m;
}

static BulletPath shoot(const World& m, const BulletForce& force = {}, const WallRules& rules = kRules) {
    return crossWalls(m, {0, 3, 7}, {1, 0, 0}, 5000, rules, force);
}

static std::string kinds(const BulletPath& p) {
    std::string r;
    for (const Touch& t : p.touches) r += "FfNnE"[t.kind];
    return r;
}

static void same(const char* name, const BulletPath& p, const char* expected) {
    const bool ok = kinds(p) == expected;
    std::printf("%s %-46s %s (expected %s)\n", ok ? "ok   " : "FAIL", name, kinds(p).c_str(), expected);
    failures += !ok;
}

// one face, looking back at the shooter
static void sheet(World& m, float x, int surface, bool turned = false) {
    const Vec3 a{x, -500, -500}, b{x, 500, -500}, c{x, 500, 500}, d{x, -500, 500};
    for (const auto& [p, q, r] : {std::array{a, b, c}, std::array{a, c, d}}) turned ? m.add(p, r, q, 0, surface) : m.add(p, q, r, 0, surface);
}

static void walls() {
    const World none = create({{slab(-900, -800), Hard}});
    verifies("no wall: goes the whole range", shoot(none).until, 5000, 5000);
    const World thin = create({{slab(100, 125), Hard}});
    BulletPath p = shoot(thin);
    same("25 of a hard wall: goes through", p, "FE");
    verifies("  full damage before it", p.left(99), 1, 1);
    verifies("  damage after it", p.left(200), .599f, .601f);
    verifies("  comes out on the other side", p.touches[1].dist, 124.9f, 125.1f);
    verifies("  the way out looks along the bullet", p.touches[1].n.x, 1, 1);
    verifies("  the way in looks at the shooter", p.touches[0].n.x, -1, -1);
    const World thick = create({{slab(100, 220), Hard}});
    p = shoot(thick);
    same("120 of a hard wall: stops", p, "f");
    verifies("  at its face", p.until, 99.9f, 100.1f);
    same("  a weapon that goes farther passes", shoot(thick, {1.5f, 1.2f}), "FE");
    verifies("strong weapon: more damage left", shoot(thin, {1, 1.2f}).left(200), .719f, .721f);
    verifies("never more than the full damage", shoot(create({{slab(100, 100.5f), Hard}}), {1, 1.2f}).left(200), 1, 1);
    verifies("weak weapon", shoot(thin, {.5f, .8f}).left(200), .399f, .401f);
    verifies("soft wall: a quarter of the cost", shoot(create({{slab(100, 200), Soft}})).left(300), .599f, .601f);
    p = shoot(create({{slab(100, 125), Hard}, {slab(300, 325), Hard}, {slab(500, 560), Hard}}));
    same("walls add up until one stops it", p, "FENEn");
    verifies("  damage after two", p.left(400), .499f, .501f);
    verifies("  the third stops it", p.until, 499.9f, 500.1f);
    same("two boxes together are one wall", shoot(create({{slab(100, 125), Hard}, {slab(125, 150), Hard}})), "FE");
    p = shoot(create({{slab(100, 140), Hard}, {slab(110, 130), Soft}}));
    same("a box inside another", p, "FE");
    verifies("  the hardest one counts", p.left(200), .539f, .541f);
    same("impenetrable, however thin", shoot(create({{slab(100, 101), Never}})), "f");
    p = shoot(create({{slab(100, 900), Nothing}}));
    same("what does not hold bullets", p, "FE");
    verifies("  takes nothing from them", p.left(2000), 1, 1);
    p = shoot(thin, {}, {});
    same("without rules the first wall stops it", p, "f");

    World m;
    sheet(m, 100, Hard);
    m.prepare();
    same("lone face of something hard: stops", shoot(m), "f");
    m = {};
    sheet(m, 100, Soft);
    m.prepare();
    same("lone face of something soft: goes through", shoot(m), "F");
    m = {};
    sheet(m, 100, Hard);
    sheet(m, 130, Hard, true);
    m.prepare();
    p = shoot(m);
    same("the two sides of a wall in separate models", p, "FE");
    verifies("  as thick as the space between them", p.left(200), .579f, .581f);
    m = {};
    sheet(m, 98, Hard);
    m.add(slab(100, 125), 0, Hard);
    m.prepare();
    verifies("a covering costs nothing", shoot(m).left(300), .599f, .601f);
    m = {};
    m.add(slab(100, 125), 1, Hard);
    m.prepare();
    same("invisible wall of the player", shoot(m), "");
}

// Between somebody who pushes and a thin wall, nobody comes out at the other side.
static void squeezed() {
    const MovementSettings a;
    World room;
    room.add(Box{{-500, -500, -50}, {500, 500, 0}});
    for (const float x : {100.f, -500.f}) {
        room.add(Vec3{x, -500, 0}, Vec3{x, 500, 0}, Vec3{x, 500, 400});
        room.add(Vec3{x, -500, 0}, Vec3{x, 500, 400}, Vec3{x, -500, 400});
    }
    room.prepare();
    float worst = -500, lowest = 0;
    for (int from = -40; from <= 55; from += 5)
        for (const bool jumps : {false, true}) {
            Player p;
            p.pos = {57, 0, 1};
            for (int i = 0; i < 20; i++) stepMovement(p, {}, a, room);
            Command c;
            c.forward = 1;
            c.jump = jumps;
            const std::vector<OtherBody> others{{{float(from), 3, 0}, 196}, {{float(from) - 30, -20, 40}, 196}};
            for (int i = 0; i < 256; i++) {
                stepMovement(p, c, a, room, kStep, &others);
                c.jump = false;
                worst = std::max(worst, p.pos.x);
                lowest = std::min(lowest, p.pos.z);
            }
        }
    verifies("nobody is pushed through a wall", worst, 0, 60);
    verifies("   or through the floor", lowest, -1, 0);
}

static void feet() {
    const MovementSettings a;
    World ground;
    ground.add(Box{{-9000, -9000, -50}, {9000, 9000, 0}});
    ground.prepare();
    struct Heard { int runs = 0, jumps = 0, lands = 0; };
    const auto listen = [&](Command c, float seconds, float height = 1) {
        Player now;
        now.pos.z = height;
        Footsteps f;
        Heard h;
        if (height < 2)
            for (int i = 0; i < 200; i++) {
                Command rests = c;
                rests.jump = false;
                stepMovement(now, rests, a, ground);
            }
        for (int i = 0; i < int(seconds / kStep); i++) {
            const Player before = now;
            stepMovement(now, c, a, ground);
            const Foot foot = f.step(before, now, a, kStep);
            h.runs += foot == Foot::Run;
            h.jumps += foot == Foot::Jump;
            h.lands += foot == Foot::Land;
            c.jump = false;
        }
        return h;
    };
    Command c;
    c.forward = 1;
    verifies("steps in 3 s of running", float(listen(c, 3).runs), 9, 10);
    c.walk = true;
    verifies("walking is silent", float(listen(c, 3).runs), 0, 0);
    c.walk = false;
    c.crouch = true;
    verifies("crouching is silent", float(listen(c, 3).runs), 0, 0);
    verifies("standing is silent", float(listen({}, 3).runs), 0, 0);
    verifies("a high fall is heard", float(listen({}, 2, 150).lands), 1, 1);
    verifies("a low one is not", float(listen({}, 2, 60).lands), 0, 0);
    // listen gives the jump after the ground, and keeps the other keys
    Command soft;
    soft.jump = true;
    verifies("a jump is heard", float(listen(soft, 1).jumps), 1, 1);
    for (bool Command::* quiet : {&Command::crouch, &Command::walk}) {
        Command q = soft;
        q.*quiet = true;
        verifies("   not one that leaves crouched or walking", float(listen(q, 1).jumps), 0, 0);
        verifies("   but its landing is", float(listen(q, 1).lands), 1, 1);
    }
    // a jump
    Player now;
    now.pos.z = 1;
    for (int i = 0; i < 64; i++) stepMovement(now, {}, a, ground);
    Footsteps f;
    int jumps = 0, lands = 0, others = 0;
    for (int i = 0; i < 256; i++) {
        const Player before = now;
        Command j;
        j.jump = i == 10;
        stepMovement(now, j, a, ground);
        const Foot foot = f.step(before, now, a, kStep);
        jumps += foot == Foot::Jump;
        lands += foot == Foot::Land;
        others += foot == Foot::Run;
    }
    verifies("a jump is heard once", float(jumps), 1, 1);
    verifies("and its landing", float(lands), 1, 1);
    verifies("with no step in between", float(others), 0, 0);
}

// A door with a switch, 200 thick from x 1000, and behind it a glass that breaks when somebody goes through.
static void doors() {
    MapCpu map;
    const auto put = [&](const Box& b, int part) {
        World alone;
        const Vec3 &p = b.min, &q = b.max;
        const Vec3 v[8]{{p.x, p.y, p.z}, {q.x, p.y, p.z}, {p.x, q.y, p.z}, {q.x, q.y, p.z}, {p.x, p.y, q.z}, {q.x, p.y, q.z}, {p.x, q.y, q.z}, {q.x, q.y, q.z}};
        static const int f[] = {0,1,3,0,3,2, 4,7,5,4,6,7, 0,5,1,0,4,5, 2,3,7,2,7,6, 0,2,6,0,6,4, 1,7,3,1,5,7};
        for (int i = 0; i < 36; i += 3) map.collision.add(v[f[i]], v[f[i + 1]], v[f[i + 2]], 0, Soft, part);
    };
    const Box door{{1000, -100, 0}, {1200, 100, 300}}, glass{{2000, -100, 0}, {2004, 100, 300}};
    put(door, 0);
    put(glass, 1);
    map.collision.add(Box{{3000, -500, -500}, {3100, 500, 500}}, 0, Hard);
    map.collision.prepare();
    map.parts.resize(2);
    map.parts[0].opens = {0, 0, 420};
    map.parts[0].beginsAt = 1;
    map.parts[0].openTime = map.parts[0].closeTime = map.parts[0].wait = 5;
    map.parts[0].life = 500;
    map.parts[0].switches.resize(1);
    map.parts[0].switches[0].place = {900, 150, 150};
    map.parts[0].box = door;
    map.parts[1].life = 1;
    map.parts[1].touch = true;
    map.parts[1].box = glass;
    MapParts parts;
    parts.init(map);
    const auto ahead = [&](float z) { return map.collision.raycast({0, 0, z}, {2900, 0, z}); };
    const Vec3 far{0, 0, 0};
    verifies("doors start open: the glass is the first", ahead(150).t * 2900, 1999, 2001);
    verifies("   and says who it is", float(ahead(150).part), 1, 1);
    verifies("the open door is up there", ahead(500).t * 2900, 999, 1001);
    verifies("the switch is at hand", float(parts.atHand({850, 100, 165}).part), 0, 0);
    verifies("   and not from afar", float(parts.atHand({500, 100, 165}).part), -1, -1);
    parts.use(0);
    for (int i = 0; i < 300; i++) parts.step(.01f, far, 42, 196);
    verifies("it is closing after 3 s", ahead(150).t * 2900, 1999, 2001);
    parts.use(0);  // too soon
    for (int i = 0; i < 210; i++) parts.step(.01f, far, 42, 196);
    verifies("closed after 5 s", ahead(150).t * 2900, 999, 1001);
    verifies("   and stops who walks", map.collision.deeper({970, 0, 0}, 42, 196).background, 11, 13);
    parts.damage(0, 499);
    verifies("499 of damage do not break it", float(ahead(150).part), 0, 0);
    parts.damage(0, 2);
    verifies("2 more do", float(ahead(150).part), 1, 1);
    verifies("   and nobody is stopped", map.collision.deeper({970, 0, 0}, 42, 196).background, 0, 0);
    parts.step(.01f, {1970, 0, 0}, 42, 196);
    verifies("the glass breaks when touched", float(parts.broken(1)), 1, 1);
    verifies("   and lets everything through", float(ahead(150).found), 0, 0);
    int breaks = 0;
    for (const MapParts::News& n : parts.takeNews()) breaks += n.what == MapParts::Breaks;
    verifies("both told", float(breaks), 2, 2);
    parts.reset();
    verifies("another round: all in its place", float(ahead(150).part), 1, 1);
}

// A door that turns, one that opens alone for who comes out, and one that falls when its target breaks.
static void otherDoors() {
    MapCpu map;
    const auto put = [&](const Box& b, int part) {
        const Vec3 &p = b.min, &q = b.max;
        const Vec3 v[8]{{p.x, p.y, p.z}, {q.x, p.y, p.z}, {p.x, q.y, p.z}, {q.x, q.y, p.z}, {p.x, p.y, q.z}, {q.x, p.y, q.z}, {p.x, q.y, q.z}, {q.x, q.y, q.z}};
        static const int f[] = {0,1,3,0,3,2, 4,7,5,4,6,7, 0,5,1,0,4,5, 2,3,7,2,7,6, 0,2,6,0,6,4, 1,7,3,1,5,7};
        for (int i = 0; i < 36; i += 3) map.collision.add(v[f[i]], v[f[i + 1]], v[f[i + 2]], 0, Soft, part);
    };
    const Box all[]{{{990, -300, 0}, {1010, 300, 400}}, {{2000, -140, 0}, {2010, 140, 300}}, {{3000, -10, 100}, {3010, 10, 120}}, {{4000, -200, 600}, {4050, 200, 900}}};
    map.parts.resize(4);
    for (int k = 0; k < 4; k++) put(all[k], k), map.parts[size_t(k)].box = all[k];
    PartCpu &stone = map.parts[0], &slides = map.parts[1], &target = map.parts[2], &falls = map.parts[3];
    stone.turn = -3.1415927f;
    stone.hinge = {1000, 0, 0};
    stone.openTime = stone.closeTime = 8;
    slides.opens = {0, 280, 0};
    slides.openTime = slides.closeTime = .3f;
    slides.zoneAt = {1900, 0, 150};
    slides.zoneHalf = {90, 200, 170};
    slides.out = {1, 0, 0};
    slides.delay = 3;
    target.life = 125;
    falls.opens = {0, 0, -600};
    falls.openTime = 1.75f;
    falls.starter = 2;
    for (int k = 0; k < 4; k++) map.collision.reach(k, map.parts[size_t(k)].opens, map.parts[size_t(k)].turn, map.parts[size_t(k)].hinge);
    map.collision.prepare();
    MapParts parts;
    parts.init(map);
    const auto run = [&](float time, const Vec3& who) { for (float t = 0; t < time; t += .01f) parts.step(.01f, who, 42, 196); };
    const auto hit = [&](float x0, float x1, float y, float z) { return map.collision.raycast({x0, y, z}, {x1, y, z}); };
    const Vec3 away{0, 5000, 0};
    verifies("the stone door is closed", float(hit(0, 1500, 200, 150).part), 0, 0);
    parts.use(0);
    run(4, away);
    verifies("half a turn later one passes at its side", float(hit(0, 1500, 200, 150).found), 0, 0);
    const RayHit edge = hit(0, 1500, 0, 150);
    verifies("   and sees its edge ahead", edge.t * 1500, 690, 712);
    verifies("   that looks back", edge.n.x, -1.01f, -.99f);
    verifies("   and it stops who walks into it", map.collision.deeper({1000, 30, 0}, 42, 196).background, 10, 100);
    run(4.1f, away);
    verifies("and then it is closed again", float(hit(0, 1500, 200, 150).part), 0, 0);
    run(1, {2100, 0, 0});
    verifies("nobody goes in through the door of the way out", float(hit(1500, 2500, 0, 150).part), 1, 1);
    run(1, {1900, 0, 0});
    verifies("who comes out opens it", float(hit(1500, 2500, 0, 150).found), 0, 0);
    verifies("   to the side", float(hit(1500, 2500, 280, 150).part), 1, 1);
    run(2, away);
    verifies("it waits", float(hit(1500, 2500, 0, 150).found), 0, 0);
    run(2, away);
    verifies("   and closes", float(hit(1500, 2500, 0, 150).part), 1, 1);
    verifies("under the raised door one passes", float(hit(3500, 4500, 0, 150).found), 0, 0);
    parts.damage(2, 124);
    run(2, away);
    verifies("   also with its target almost broken", float(hit(3500, 4500, 0, 150).found), 0, 0);
    parts.damage(2, 2);
    run(2, away);
    verifies("the target breaks and the door falls", float(hit(3500, 4500, 0, 150).part), 3, 3);
    parts.reset();
    verifies("another round: raised again", float(hit(3500, 4500, 0, 150).found), 0, 0);
}

int main() {
    walls();
    doors();
    otherDoors();
    squeezed();
    feet();
    std::printf("%d failures\n", failures);
    return failures != 0;
}
