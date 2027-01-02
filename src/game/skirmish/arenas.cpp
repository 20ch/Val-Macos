#include "game/skirmish/arenas.h"
#include <algorithm>
#include <cmath>

namespace {
    constexpr int kConcrete = 1, kMetal = 5, kWood = 6;
    constexpr float kLong = 1750, kWide = 1100, kTall = 460, kStep = 34;  // halves of the floor; the walls; a step one climbs without a jump

    struct Colors { Vec3 floor, wall, trim, cover, crate; };
    constexpr Colors kLooks[]{
        {{.43f, .40f, .36f}, {.64f, .55f, .44f}, {.30f, .27f, .24f}, {.55f, .47f, .38f}, {.68f, .36f, .18f}},
        {{.34f, .38f, .42f}, {.52f, .58f, .62f}, {.18f, .24f, .30f}, {.36f, .46f, .54f}, {.20f, .52f, .56f}},
        {{.40f, .42f, .34f}, {.58f, .60f, .48f}, {.24f, .28f, .20f}, {.46f, .50f, .38f}, {.62f, .52f, .24f}},
        {{.36f, .33f, .38f}, {.50f, .44f, .54f}, {.24f, .18f, .28f}, {.42f, .36f, .48f}, {.64f, .28f, .34f}},
        {{.42f, .42f, .43f}, {.60f, .60f, .60f}, {.26f, .27f, .28f}, {.50f, .50f, .52f}, {.74f, .50f, .14f}}};

    // Each piece goes in twice: as it is, and turned around the middle.
    class Maker {
    public:
        Maker(ArenaPlan& plan, const Colors& look, unsigned seed) : plan_(plan), look(look), rng_(seed) {}
        float between(float a, float b) { return std::round(std::uniform_real_distribution<float>(a, b)(rng_) / 10) * 10; }
        bool flips() { return rng_() & 1; }
        void box(float x0, float y0, float x1, float y1, float tall, const Vec3& color, int surface = kConcrete, float from = 0) {
            const Box b{{std::min(x0, x1), std::min(y0, y1), from}, {std::max(x0, x1), std::max(y0, y1), from + tall}};
            plan_.blocks.push_back({b, color, -.35f, surface});
            const Box turned{{-b.max.x, -b.max.y, b.min.z}, {-b.min.x, -b.min.y, b.max.z}};
            if (std::fabs(turned.min.x - b.min.x) + std::fabs(turned.min.y - b.min.y) > 1) plan_.blocks.push_back({turned, color, -.35f, surface});
        }
        void around(float x, float y, float halfX, float halfY, float tall, const Vec3& color, int surface = kConcrete) { box(x - halfX, y - halfY, x + halfX, y + halfY, tall, color, surface); }
        void crate(float x, float y, float tall = 110) { around(x, y, 65, 65, tall, look.crate, kWood); }  // 110: one jumps on it, and sees over it
    private:
        ArenaPlan& plan_;
    public:
        const Colors& look;
    private:
        std::mt19937 rng_;
    };

    // A block in the middle with two low walls, and corners to peek from.
    void courtyard(Maker& m) {
        const float in = m.between(150, 210);
        m.around(0, 0, 130, in, 320, m.look.cover);
        const float y = m.between(520, 640), x = m.between(430, 560);
        m.box(-x - 35, y - 190, -x + 35, y + 130, 300, m.look.wall);
        m.box(-x - 35, y + 60, -x + 260, y + 130, 300, m.look.wall);
        m.around(-m.between(700, 820), -m.between(160, 320), 35, 170, 105, m.look.cover);
        m.crate(-m.between(950, 1050), -m.between(640, 780), 190);
        m.crate(-m.between(120, 260), m.between(700, 820));
        m.box(-1330, -230, -1270, 230, 330, m.look.wall);
    }

    // Columns in rows that are never quite in line.
    void pillars(Maker& m) {
        for (const float x : {1180.f, 660.f})
            for (const float y : {-690.f, -230.f, 230.f, 690.f}) {
                const float half = m.between(60, 100);
                m.around(-x + m.between(-90, 90), y + m.between(-70, 70), half, half, 400, m.look.cover);
            }
        m.around(0, 0, 60, 130, 400, m.look.trim, kMetal);  // neither end sees the other
        for (const float y : {520.f, 300.f}) m.around(m.between(-120, 0), y + m.between(-50, 50), 80, 80, 400, m.look.trim, kMetal);
        m.around(-m.between(880, 960), m.between(-40, 40), 120, 25, 100, m.look.crate, kMetal);
        m.around(-m.between(300, 380), -m.between(860, 920), 25, 120, 100, m.look.crate, kMetal);
    }

    // A terrace across the middle, with steps at both sides and the ground free under nobody.
    void terrace(Maker& m) {
        constexpr int kSteps = 4;
        const float half = m.between(260, 320), gap = m.between(560, 640);
        const float top = kStep * kSteps;
        m.around(0, 0, half, gap, top, m.look.cover);
        for (int k = 1; k < kSteps; k++) {
            const float out = half + 60 * float(kSteps - k);
            m.box(-out, gap - 330, -half, gap - 20, kStep * float(k), m.look.trim);
        }
        m.around(0, 0, 30, m.between(150, 210), top + 250, m.look.wall);
        m.box(-half, -gap, -half + 30, -gap + 380, top + 100, m.look.wall);
        m.box(-1250, 330, -1190, 330 + m.between(300, 420), 300, m.look.wall);
        m.box(-1250, -700, -1190, -m.between(180, 280), 300, m.look.wall);
        m.crate(-m.between(760, 860), -m.between(60, 160));
        m.crate(-m.between(560, 660), m.between(860, 940), 190);
    }

    // Three lanes, with doors from one to the other.
    void lanes(Maker& m) {
        const float y = 340, door = m.between(170, 220), at = m.between(360, 520);
        m.box(-1150, y - 30, -at - door, y + 30, 340, m.look.wall);
        m.box(-at, y - 30, at - 60, y + 30, 340, m.look.wall);
        m.box(at + door - 60, y - 30, 1150, y + 30, 340, m.look.wall);
        m.around(0, 0, 50, 180, 340, m.look.cover);
        m.around(-m.between(560, 700), m.flips() ? 190.f : -190.f, 45, 110, 105, m.look.crate, kMetal);
        m.around(-m.between(0, 200), m.between(620, 700), 40, 130, 340, m.look.cover);
        m.crate(-m.between(760, 940), m.between(880, 980));
        m.box(-1400, -260, -1340, 260, 340, m.look.wall);
    }

    // Goods left anywhere: what one sees changes with each step.
    void depot(Maker& m) {
        m.around(0, 0, 210, 75, 260, m.look.trim, kMetal);
        m.box(-210, -75, -80, 75, 130, m.look.crate, kMetal, 260);
        for (int k = 0; k < 2; k++) {
            const float x = k ? -m.between(420, 560) : -m.between(900, 1040), y = k ? m.between(430, 560) : -m.between(420, 560);
            const bool along = m.flips();
            m.around(x, y, along ? 230.f : 75.f, along ? 75.f : 230.f, 260, k ? m.look.cover : m.look.trim, kMetal);
            m.crate(x + (along ? 295.f : 140.f), y + (along ? 10.f : 120.f), m.flips() ? 110.f : 190.f);
        }
        m.crate(-m.between(600, 760), -m.between(20, 120));
        m.crate(-m.between(160, 320), -m.between(820, 940), 190);
        m.crate(-m.between(1020, 1120), m.between(640, 820));
        m.box(-1350, -200, -1290, 200, 260, m.look.wall);
    }
}

int arenaOf(const std::wstring& map) {
    for (size_t k = 0; k < kArenas.size(); k++)
        if (map == kArenas[k].map) return int(k);
    return -1;
}

ArenaPlan planArena(int which, unsigned seed) {
    ArenaPlan p;
    which = std::clamp(which, 0, int(kArenas.size()) - 1);
    const Colors& look = kLooks[size_t(which)];
    Maker m(p, look, seed * 7919 + unsigned(which));
    p.blocks.push_back({{{-kLong, -kWide, -50}, {kLong, kWide, 0}}, look.floor});
    m.box(-kLong - 60, -kWide - 60, -kLong, kWide + 60, kTall, look.wall);
    m.box(-kLong, -kWide - 60, kLong, -kWide, kTall, look.wall);
    // a band over the walls, to know how high they are
    m.box(-kLong - 70, -kWide - 70, -kLong + 10, kWide + 70, 30, look.trim, kMetal, kTall);
    m.box(-kLong, -kWide - 70, kLong, -kWide + 10, 30, look.trim, kMetal, kTall);
    void (*const kMakers[])(Maker&) = {courtyard, pillars, terrace, lanes, depot};
    kMakers[which](m);
    p.ends = {Vec3{-kLong + 180, 0, 0}, Vec3{kLong - 180, 0, 0}};
    return p;
}
