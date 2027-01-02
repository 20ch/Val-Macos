// Around a match: it was found, who plays it, and how it ended.
#include "app/app.h"
#include "app/menu/client/client_parts.h"
#include <algorithm>
#include <cmath>
#include <iterator>
#include <tuple>

namespace {
    struct Shown { std::string name, agent, card, title; int level; };
}

// Over the lobby, until the place starts to open. Measured on a recording of the game: seconds since it was found, units of a 1920 x 1080 screen.
namespace {
    constexpr unsigned kFoundRed = 0xEE2B4C, kFoundTeal = 0x66F1D5;

    // The red block over the letters: both ends, and the hole that opens in it.
    struct Cover { float at, left, right, from, to; };
    constexpr Cover kBlock[]{{.13f, 700, 1256, 960, 960}, {.18f, 579, 1372, 960, 960}, {.23f, 511, 1414, 960, 960}, {.28f, 485, 1440, 960, 960}, {.33f, 480, 1450, 963, 967},
        {.38f, 475, 1460, 929, 975}, {.43f, 465, 1471, 858, 1057}, {.48f, 459, 1478, 732, 1185}, {.53f, 454, 1481, 516, 1404}, {.58f, 452, 1483, 452, 1483}};

    // The pieces of the other color over it, each for a moment.
    struct Piece { float from, to, x, y, wide, tall; };
    constexpr Piece kPieces[]{{.13f, .18f, 700, 321, 66, 239}, {.13f, .18f, 766, 440, 122, 120}, {.13f, .18f, 1225, 321, 31, 239}, {.18f, .23f, 1065, 321, 11, 239}, {.18f, .23f, 1154, 350, 172, 60},
        {.23f, .28f, 1006, 321, 4, 239}, {.23f, .28f, 1190, 350, 224, 60}, {.23f, .28f, 628, 512, 163, 31}, {.28f, .33f, 592, 512, 97, 31}, {.38f, .43f, 975, 321, 26, 239}, {.38f, .43f, 1282, 350, 86, 24},
        {.38f, .43f, 1000, 520, 36, 23}, {.43f, .48f, 602, 321, 87, 239}, {.43f, .48f, 1057, 321, 24, 239}, {.43f, .48f, 1081, 517, 175, 26}, {.48f, .53f, 576, 321, 88, 239}, {.48f, .53f, 1185, 321, 19, 239},
        {.53f, .58f, 1404, 321, 14, 239}};

    // The lines under the number, on the right side: how far from the middle, and how high.
    const std::vector<ImVec2> kInside{{15.5f, 902}, {15.5f, 850}, {17, 840}, {21, 833}, {28, 825}, {115, 738}, {120, 731}, {122.5f, 722}, {122.5f, 688}, {188, 621}};
    const std::vector<ImVec2> kOutside{{14, 931}, {22, 923}, {27, 914}, {29, 904}, {29, 820}, {31, 809}, {37, 800}, {138, 699}, {147, 691}, {156, 684}, {168, 680}, {178, 679}, {206, 679}};

    // The first part of a line, as long as says part.
    std::vector<ImVec2> begun(const std::vector<ImVec2>& all, float part) {
        float whole = 0;
        const auto between = [](ImVec2 a, ImVec2 b) { return std::hypot(b.x - a.x, b.y - a.y); };
        for (size_t i = 1; i < all.size(); i++) whole += between(all[i - 1], all[i]);
        std::vector<ImVec2> r{all[0]};
        float left = whole * part;
        for (size_t i = 1; i < all.size() && left > 0; i++) {
            const float d = between(all[i - 1], all[i]), f = std::min(left / d, 1.f);
            r.push_back({all[i - 1].x + (all[i].x - all[i - 1].x) * f, all[i - 1].y + (all[i].y - all[i - 1].y) * f});
            left -= d;
        }
        return r;
    }
}

void App::clientFound() {
    Client& c = *program.client;
    const Brush b{kit, kit.art, c.art};
    HudArt& art = kit.art;
    const float age = float(time - c.found), m = kit.center(), wide = kit.width(), tall = kit.height(), side = m - 960, dy = (tall - 1080) / 2;
    const auto soft = [](float t) { return t = std::clamp(t, 0.f, 1.f), t * t * (3 - 2 * t); };
    const HudColor red = hex(kFoundRed), teal = hex(kFoundTeal);
    if (age > .12f) {
        art.rect({0, 0}, {wide, tall}, hex(0x1A2124, .91f));
        // the strips of both sides, at the top and at the bottom
        const float grown = 153 + 400 * (1 - std::exp(-(age - .12f) * 16)), seen = .55f * (1 - soft((age - .36f) / .2f));
        if (seen > 0)
            for (const float y : {0.f, tall - 27}) {
                const float top = y > 0 ? -31 : 0, low = y > 0 ? 0 : -31;
                b.fill({{0, y}, {grown + top, y}, {grown + low, y + 27}, {0, y + 27}}, hex(0x66F1D5, seen));
                b.fill({{wide - grown - top, y}, {wide, y}, {wide, y + 27}, {wide - grown - low, y + 27}}, hex(kFoundRed, seen));
            }
    }
    if (age > .36f) {
        const float grows = .945f + .055f * soft((age - .36f) / .55f), glow = 1 - .85f * soft((age - .5f) / .6f);
        b.glow({m, dy + 441}, 560, hex(kFoundRed, .3f * glow), .3f, .35f);
        const float points = 130 * 1.285f * grows;
        b.label(HudArt::Title, points * std::min(1.f, 807 * grows / std::max(art.measure(HudArt::Title, points, "MATCH FOUND").x, 1.f)), {m, dy + 441}, "MATCH FOUND", red, Brush::Middle);
    }
    // the block comes in from both ends of the screen, and then grows from the middle and opens over the letters
    if (age < .13f) {
        const float in = std::max(age - .03f, 0.f) / .1f;
        if (in > 0) {
            art.rect({0, dy + 321}, {320 * in, 239}, red);
            art.rect({wide - 560 * in, dy + 321}, {270 * in, 239}, red);
            art.rect({wide - 290 * in, dy + 321}, {41, 239}, teal);
        }
    } else if (age < std::end(kBlock)[-1].at) {
        size_t k = 0;
        while (kBlock[k + 1].at <= age) k++;
        const Cover &p = kBlock[k], &n = kBlock[k + 1];
        const float f = (age - p.at) / (n.at - p.at);
        const auto now = [&](float Cover::*v) { return side + p.*v + (n.*v - p.*v) * f; };
        const float left = now(&Cover::left), right = now(&Cover::right), from = now(&Cover::from), to = now(&Cover::to);
        art.rect({left, dy + 321}, {std::max(from - left, 0.f), 239}, red);
        art.rect({to, dy + 321}, {std::max(right - to, 0.f), 239}, red);
        for (const Piece& q : kPieces)
            if (age >= q.from && age < q.to) {
                const float a = std::max(side + q.x, left), z = std::min(side + q.x + q.wide, right);
                if (z > a) art.rect({a, dy + q.y}, {z - a, q.tall}, teal);
            }
    }
    const int left = std::clamp(int(std::ceil(Client::kFoundLasts - .6 - age)), 0, 5);
    const float lit = soft((age - .42f) / .1f) * (1 - soft((age - .6f) / .5f));
    if (lit > 0) b.glow({m, dy + 690}, 130, hex(0xFFFFFF, .2f * lit));
    b.label(HudArt::Title, 118 * 1.285f, {m, dy + 649}, std::to_string(left), hex(0xFBFBFB), Brush::Middle);

    if (age < .45f) return;
    const float shown = soft((age - .45f) / .12f), dims = soft((age - .75f) / .35f);
    b.diamond({m, dy + 845}, 69, hex(kFoundRed, shown * (.95f - .8f * dims)), 1.3f);
    b.fill({{m - 10.5f, dy + 815}, {m + 10.5f, dy + 815}, {m, dy + 826}}, hex(kFoundRed, .62f * shown));
    for (const float s : {-1.f, 1.f}) {
        b.line({{m + s * 66, dy + 811}, {m + s * 47, dy + 831}}, hex(kFoundRed, .45f * shown), 1.4f);
        for (const auto& [line, from, last] : {std::tuple{&kInside, .95f, .62f}, std::tuple{&kOutside, 1.f, .38f}}) {
            const float part = 1 - std::pow(1 - std::clamp((age - from) / 1.3f, 0.f, 1.f), 2.2f);
            if (part <= 0) continue;
            auto points = begun(*line, part);
            for (ImVec2& q : points) {
                q.x = m + s * q.x;
                q.y += dy;
            }
            b.line(points, hex(kFoundRed, .95f + (last - .95f) * soft((age - from - .3f) / .9f)), 1.8f);
        }
    }
    // the little marks that go by
    const float goes = 1 - std::exp(-(age - .45f) * 3.5f), faint = .7f * (1 - soft((age - .8f) / .6f));
    if (faint > 0) {
        const float bottom = tall - 1080;
        for (const float x : {1690 - 360 * goes, 1772 - 392 * goes})
            for (const float y : {46.f, 62.f}) art.rect({side + x, y}, {4, 4}, hex(0xFFFFFF, faint));
        for (const float x : {20 + 60 * goes, 76 + 62 * goes}) art.rect({side + x, bottom + 998}, {5, 5}, hex(0xFFFFFF, faint));
        art.rect({side + 1800 - 130 * goes, bottom + 1000}, {148, 2}, hex(0xFFFFFF, .5f * faint));
    }
}

// The burst of light a place comes in with: a spark that grows, fills the screen and goes away in white streaks. age: since the picture is there.
void drawBurst(const Brush& b, ImVec2 middle, float wide, float age) {
    if (age < 0 || age > .46f) return;
    const auto part = [&](float from, float to) { return std::clamp((age - from) / (to - from), 0.f, 1.f); };
    const float grows = part(0, .31f), goes = part(.31f, .35f);
    if (goes < 1) {
        const float seen = 1 - goes, wider = grows * grows * grows;
        b.art.rect({0, 0}, {wide, b.art.height()}, hex(0xC98C60, .5f * std::pow(grows, 5.f) * seen));
        b.glow(middle, 40 + 1500 * std::pow(grows, 3.5f), hex(0xD98A4E, .85f * seen), 1, .1f * wider);
        b.glow(middle, 22 + 620 * wider, hex(0xFFC78E, seen), 1.15f, .25f);
        b.glow({middle.x, middle.y + 10}, 9 + 400 * wider, hex(0xFFFBF2, seen), 1.15f, .45f + .2f * grows);
    }
    const float streaks = part(.3f, .34f) * (1 - part(.36f, .46f));
    if (streaks <= 0) return;
    const float out = 1 + .35f * part(.3f, .46f);
    for (int k = 0; k < 90; k++) {
        const float turn = float(k) * 2.39996f, c = std::cos(turn), s = std::sin(turn), from = (330 + float(k * 73 % 330)) * out, to = from + 300 + float(k * 131 % 520);
        b.ray({middle.x + c * from, middle.y + s * from}, {middle.x + c * to, middle.y + s * to}, 8 + float(k * 37 % 34), hex(k % 3 ? 0xFFFFFF : 0xF0CDAE, .34f * streaks));
    }
}

// While the menu opens: the picture of the act, and a bar under the name.
void App::clientBoot(float done, float alpha) {
    Client& c = *program.client;
    const Brush b{kit, kit.art, c.art};
    HudArt& art = kit.art;
    const float wide = art.width(), tall = art.height(), side = wide / 2 - 960;
    const HudColor ink = hex(0xC6A3D2, alpha);
    art.rect({0, 0}, {wide, tall}, hex(0x0C0910, alpha));
    art.cover(c.art.find("boot"), {0, 0}, {wide, tall}, {1, 1, 1, alpha}, 1);
    const float points = 86 * 478 / std::max(art.measure(HudArt::Title, 86, "VAL-MACOS").x, 1.f);
    b.label(HudArt::Title, points, {side + 554, 540}, "VAL-MACOS", ink, Brush::Middle);
    const auto bar = [&](float to, const HudColor& color) {
        const float x = side + 315, y = 629, end = x + to;
        b.fill({{x, y + 8}, {x + 6, y}, {end - 6, y}, {end, y + 8}, {end - 6, y + 16}, {x + 6, y + 16}}, color);
    };
    bar(478, hex(0x120C17, .9f * alpha));
    bar(14 + 464 * std::clamp(done, 0.f, 1.f), ink);
    const HudColor faint = hex(0xFFFFFF, .32f * alpha);
    b.label(HudArt::Medium, 10.5f, {side + 550, 1011}, "Val-Macos is made by fans and is not a product of Riot Games.", faint, Brush::Middle);
    b.label(HudArt::Medium, 10.5f, {side + 550, 1025}, "VALORANT and its pictures belong to Riot Games, Inc., and are read from your own copy.", faint, Brush::Middle);
}

// Both teams, while the map opens. done: how much of it is ready. Measured on a recording of the game.
void App::clientVersus(float, float alpha) {
    Client& c = *program.client;
    const Brush b{kit, kit.art, c.art};
    HudArt& art = kit.art;
    const float wide = art.width(), tall = art.height(), m = wide / 2, age = float(now() - c.openedAt);
    const auto color = [&](unsigned rgb, float a = 1) { return hex(rgb, a * alpha); };
    const std::string map = textOf(level.name);
    art.rect({0, 0}, {wide, tall}, color(0x04080F));
    const HudImage* place = art.find("loading:" + map);
    art.cover(place ? place : art.find("mode:" + map), {0, 0}, {wide, tall}, {.13f, .145f, .175f, alpha}, 1.12f);
    b.shade({0, 0}, {wide, 330}, color(0x02070D, .97f), color(0x02070D, .25f));
    b.shade({0, 330}, {wide, 430}, color(0x02070D, .25f), color(0x02070D, 0));
    b.shade({0, 760}, {wide, tall - 760}, color(0x0A0E1C, 0), color(0x0A0E1C, .85f));
    b.across({0, 0}, {wide * .36f, tall}, color(0x061019, .85f), color(0x061019, 0));
    b.across({wide * .64f, 0}, {wide * .36f, tall}, color(0x0A0A14, 0), color(0x0A0A14, .85f));
    art.image(c.art.find("glow_green"), {0, 280}, {800, 800}, {1, 1, 1, .8f * alpha});
    art.image(c.art.find("glow_red"), {wide - 800, 280}, {800, 800}, {1, 1, 1, .95f * alpha});

    const Client::Going going = c.going.value_or(Client::Going{});
    b.label(HudArt::Title, 86, {m, 199}, mapTitle(level.name), color(0xECE8E1), Brush::Middle);
    b.label(HudArt::Medium, 15.5f, {m, 272}, going.title.empty() ? going.mode : upper(going.title), color(0xECE8E1, .78f), Brush::Middle, 4.2f);
    b.label(HudArt::Medium, 15.5f, {m, 295}, "LOCAL", color(0xECE8E1, .78f), Brush::Middle, 4.2f);
    b.picture(std::string("mode:") + c.mode().id, {m - 23, 314}, {46, 46}, color(0xECE8E1, .85f));

    // the player alone against the bots of the drill, always the same ones
    static constexpr struct { const char *agent, *card, *title; int level; } kRivals[]{{"Killjoy", "KilljoyCard2", "Champion", 56}, {"Breach", "Breach1", "Deadeye", 165},
        {"Clay", "Raze1", "Techie", 29}, {"Gumshoe", "Cypher2", "Initiate", 45}, {"Phoenix", "VandalvsPhantom", "Ballistic", 159}, {"Hunter", "Sova1", "Techie", 83}};
    const std::vector<Shown> mine{{c.me.name, agentInUse, c.me.card, c.me.title, c.me.level()}};
    std::vector<Shown> theirs;
    for (const auto& r : kRivals)
        if (theirs.size() < size_t(std::min(going.against, 5)) && r.agent != agentInUse) theirs.push_back({nameOf(r.agent) + " BOT", r.agent, r.card, r.title, r.level});

    const auto team = [&](const std::vector<Shown>& all, bool left, bool defends) {
        const HudColor side = left ? color(0x53E0BC) : color(0xE9304D), pale = color(0xFFFFFF, .55f);
        const auto x = [&](float v) { return left ? v : wide - v; };  // from the edge of its side
        const auto box = [&](float from, float to, float y, float tall, const HudColor& tint) { art.rect({std::min(x(from), x(to)), y}, {to - from, tall}, tint); };
        b.label(HudArt::Medium, 15.5f, {x(305), 122}, defends ? "DEFENDING" : "ATTACKING", left ? color(0x4FD3B0, .95f) : color(0xD83350, .95f), Brush::Middle, 4.4f);
        box(32, 276, 148.6f, 1.2f, color(0xFFFFFF, .38f));
        box(334, 578, 148.6f, 1.2f, color(0xFFFFFF, .38f));
        for (const float q : {32.f, 578.f}) b.diamond({x(q), 149}, 3.2f, color(0xECE8E1, .9f));
        b.line({{x(276), 149}, {x(295), 149}, {x(305), 154}, {x(315), 149}, {x(334), 149}}, color(0xECE8E1, .95f), 2);
        b.diamond({x(305), 147}, 2.6f, color(0xECE8E1, .95f));
        for (size_t k = 0; k < all.size() && k < 5; k++) {
            const Shown& p = all[k];
            const float y = 177 + 167.1f * float(k);
            box(51, 571, y, 147, color(0x0D141C, .82f));
            box(36.5f, 46.5f, y, 147, k == 0 && left ? color(0xE9C158) : side);
            const ImVec2 face{std::min(x(52), x(166)), y};
            left ? b.across(face, {114, 114}, color(0x2F7D69), color(0x16302F)) : b.across(face, {114, 114}, color(0x3A1420), color(0x8E2637));
            art.image(art.find("face:" + p.agent), face, {114, 114}, {1, 1, 1, alpha}, !left);
            box(52, 166, y + 113, 1.8f, left && k == 0 ? color(0xE9C158, .9f) : side);
            const ImVec2 card{std::min(x(166), x(571)), y};
            art.cover(c.art.find("card:" + p.card + ":W"), card, {405, 114}, {1, 1, 1, alpha});
            box(166, 571, y + 113, 1.8f, left && k == 0 ? color(0xE9C158, .55f) : color(0xFFFFFF, .22f));
            drawLevel(b, {x(519), y + 56}, p.level, 1.1f, alpha);
            // the name by the edge on the left, its agent on the right, and the title between both, on the two sides the same
            const float from = card.x < face.x ? card.x + 4 : face.x + 3, to = from + 511, row = y + 131;
            const std::string name = kit.shortened(HudArt::Bold, 18.5f, p.name, 230), agent = nameOf(p.agent);
            const float ends = from + art.measure(HudArt::Bold, 18.5f, name).x, starts = to - art.measure(HudArt::Medium, 14.5f, agent).x;
            b.label(HudArt::Bold, 18.5f, {from, row}, name, color(0xFFFFFF), Brush::Left);
            b.label(HudArt::Medium, 14.5f, {to, row}, agent, pale, Brush::Right);
            b.label(HudArt::Medium, 14.5f, {(ends + starts) / 2, row}, p.title, pale, Brush::Middle);
        }
    };
    team(mine, true, going.defends);
    team(theirs, false, !going.defends);

    b.diamond({m, 552}, 173, color(0xC9D8E2, .05f));
    b.diamond({m, 552}, 173, color(0xC9D8E2, .13f), 1.2f);
    b.diamond({m, 552}, 144, color(0xC9D8E2, .06f));
    b.diamond({m, 552}, 144, color(0xDCE6EC, .5f), 1.4f);
    b.label(HudArt::Title, 88, {m, 559}, "VS", color(0xF6F4EF), Brush::Middle);

    // it comes out of the dark
    if (age < .25f) art.rect({0, 0}, {wide, tall}, hex(0x000000, 1 - std::clamp((age - .03f) / .2f, 0.f, 1.f)));
    drawBurst(b, {m + 8, 430}, wide, age);
}

// Victory or defeat, with the numbers of the player. It is over everything until the player goes on.
void App::clientResult() {
    Client& c = *program.client;
    const Brush b{kit, kit.art, c.art};
    HudArt& art = kit.art;
    const Profile::Match r = *c.result;
    if (c.resultAt < 0) {
        c.resultAt = test.on ? time - 9 : time;
        sayClient(ClientArt::ResultOpens);
    }
    const bool wins = r.isWin(), draw = r.won == r.lost;
    const float age = float(time - c.resultAt), wide = kit.width(), screenH = kit.height(), m = kit.center();
    const auto eased = [&](float from, float lasts) {
        const float t = std::clamp((age - from) / lasts, 0.f, 1.f);
        return 1 - (1 - t) * (1 - t) * (1 - t);
    };
    const unsigned deep = wins ? 0x0B2D33 : 0x1A0F1E, body = wins ? 0x19705F : 0x571528, word = wins ? 0x55BD9C : 0xF0384F;
    b.shade({0, 0}, {wide, screenH}, hex(body), hex(deep));
    b.across({0, 0}, {wide * .4f, screenH}, hex(deep, .75f), hex(deep, 0));
    b.across({wide * .6f, 0}, {wide * .4f, screenH}, hex(deep, 0), hex(deep, .75f));
    // the large pieces of the background
    b.fill({{0, 620}, {m - 420, 0}, {m - 60, 0}, {0, 900}}, hex(0xFFFFFF, .025f));
    b.fill({{wide, screenH - 700}, {m + 260, screenH}, {m + 700, screenH}, {wide, screenH - 380}}, hex(0xFFFFFF, .025f));

    const float grown = eased(0, .5f);
    b.label(HudArt::Title, 330, {m - 27, 150 + 40 * (1 - grown)}, draw ? "DRAW" : wins ? "VICTORY" : "DEFEAT", hex(word, grown), Brush::Middle, 4);
    b.label(HudArt::Title, 66, {m - 768, 124}, std::to_string(r.won), hex(0x6FE3C6, eased(.3f, .4f)), Brush::Middle);
    b.label(HudArt::Title, 66, {m + 718, 124}, std::to_string(r.lost), hex(0xF0384F, eased(.3f, .4f)), Brush::Middle);

    const float in = eased(.15f, .45f), x = m - 27, tall = 931, size = tall * 2048 / 1860, y = 38 + 50 * (1 - in);
    // the shadow behind its feet
    b.fill({{x - 50, y + tall - 50}, {x + 60, y + tall - 50}, {x - 150, y + tall + 130}, {x - 310, y + tall + 130}}, hex(0x030C10, .32f * in));
    art.image(c.art.find("portrait:" + r.agent), {x - size / 2, y}, {size, tall}, {1, 1, 1, in});
    b.shade({0, 860}, {wide, 220}, hex(deep, 0), hex(deep, .85f));
    {
        const float comes = eased(.45f, .35f), left = x - 148, top = 554 + 26 * (1 - comes);
        const HudColor none = hex(0x0F1C26, .8f * comes), lit = hex(wins ? 0x2E9C82 : 0xE0344A, .95f * comes), white = hex(0xFFFFFF, comes), faint = hex(0xFFFFFF, .5f * comes);
        art.rect({left, top}, {297, 110}, none);
        b.shade({left, top + 110}, {297, 154}, none, lit);
        kit.border({left, top}, {297, 264}, hex(0xFFFFFF, .1f * comes));
        b.label(HudArt::Medium, 12, {x, top + 39}, upper(c.art.text("agent:" + r.agent)), faint, Brush::Middle, .9f);
        b.label(HudArt::Medium, 17, {x, top + 71}, kit.shortened(HudArt::Medium, 17, c.me.name, 260), hex(0xF2EDB0, comes), Brush::Middle, .4f);
        art.rect({x - 100, top + 104}, {200, 1.5f}, hex(0xFFFFFF, .35f * comes));
        b.label(HudArt::Medium, 12, {x, top + 127}, "SCORE", faint, Brush::Middle, .9f);
        b.label(HudArt::Medium, 19.5f, {x, top + 162}, std::to_string(r.score), white, Brush::Middle, .7f);
        b.label(HudArt::Medium, 12, {x, top + 196}, "KDA", faint, Brush::Middle, .9f);
        b.label(HudArt::Medium, 19.5f, {x, top + 228}, std::to_string(r.kills) + " / " + std::to_string(r.deaths) + " / " + std::to_string(r.assists), white, Brush::Middle, .7f);
    }
    const float last = eased(.9f, .4f);
    const bool skips = kit.zone("skip", {m - 178, 944}, {302, 70}, nullptr, HudArt::MenuHover, HudArt::MenuClick);
    art.rect({m - 178, 944}, {302, 70}, hex(0xC4CBC8, (.55f + .35f * kit.warm()) * last));
    kit.border({m - 181, 941}, {308, 76}, hex(0xFFFFFF, .35f * last));
    b.label(HudArt::Medium, 18, {m - 27, 980}, "SKIP", hex(0x1B2A30, last), Brush::Middle, 1.2f);
    const long earned = r.xp() + r.kills * 20;
    b.label(HudArt::Medium, 12, {m - 27, 1046}, "+" + std::to_string(earned) + " XP   -   " + r.mode + "   -   " + upper(mapTitle(std::wstring(r.map.begin(), r.map.end()))), hex(0xFFFFFF, .7f * last), Brush::Middle, 1);
    clientRating({m + 520, 640}, r, eased(.7f, .9f));
    if (!skips) return;
    if (!r.rows.empty()) {
        c.resultSeen = true;
        c.resultAt = -1;
        return;
    }
    c.result.reset();
    c.go(Client::Lobby, time);
}
