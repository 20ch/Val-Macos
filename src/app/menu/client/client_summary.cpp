// How a deathmatch ended: the place of the player and everybody else, what it gave, and how the player did.
#include "app/app.h"
#include "app/menu/client/client_parts.h"
#include <algorithm>
#include <cmath>
#include <ctime>

namespace {
    std::string place(int n) {
        static constexpr const char* kEnds[] = {"TH", "ST", "ND", "RD"};
        return std::to_string(n) + kEnds[n < 4 ? n : 0] + " PLACE";
    }
}

void App::clientSummary() {
    Client& c = *program.client;
    const Profile::Match r = *c.result;
    const Brush b{kit, kit.art, c.art};
    HudArt& art = kit.art;
    if (c.resultAt < 0) {
        c.resultAt = test.on ? time - 9 : time;
        sayClient(ClientArt::ResultOpens);
    }
    const float wide = kit.width(), m = kit.center() - 28, age = float(time - c.resultAt);
    const auto eased = [&](float from, float lasts) {
        const float t = std::clamp((age - from) / lasts, 0.f, 1.f);
        return 1 - (1 - t) * (1 - t) * (1 - t);
    };
    // the place, far behind a blue night
    const HudImage* behind = art.find("loading:" + r.map);
    const float tall = kit.height();
    art.rect({0, 0}, {wide, tall}, hex(0x0B1A26));
    art.cover(behind ? behind : c.art.find("menu"), {0, 0}, {wide, tall}, {.16f, .3f, .4f}, 1.45f);
    art.blur({0, 0}, {wide, tall}, 3.2f);
    b.shade({0, 0}, {wide, 620}, hex(0x04405F, .74f), hex(0x0C3A52, .66f));
    b.shade({0, 620}, {wide, tall - 620}, hex(0x0C3A52, .66f), hex(0x1C3348, .74f));
    b.across({0, 0}, {wide * .42f, tall}, hex(0x0A121A, .93f), hex(0x0A121A, 0));
    b.across({wide * .58f, 0}, {wide * .42f, tall}, hex(0x0A121A, 0), hex(0x0A121A, .9f));
    // the drawing behind the title
    for (const float s : {-1.f, 1.f}) {
        b.line({{m + s * 105, 70}, {m + s * 4, 170}, {m + s * 4, 232}, {m + s * 10, 246}}, hex(0x5AA9C4, .2f), 1);
        b.line({{m + s * 60, 60}, {m, 120}}, hex(0x5AA9C4, .14f), 1);
    }

    // when and where
    char day[32] = "", clock[16];
    const std::time_t when = std::time_t(r.when);
    if (std::tm t{}; localtime_s(&t, &when) == 0) std::strftime(day, sizeof day, "%b %d, %Y", &t);
    std::snprintf(clock, sizeof clock, "%d:%02d", r.seconds / 60, r.seconds % 60);
    const std::pair<std::string, float> facts[]{{upper(day), .5f}, {r.mode, .5f}, {"MAP - " + mapTitle(std::wstring(r.map.begin(), r.map.end())), 1}, {clock, .5f}};
    for (int k = 0; k < 4; k++) b.label(HudArt::Medium, 9, {78, 102.5f + 16 * float(k)}, facts[k].first, hex(0xECE8E1, facts[k].second), Brush::Left, 2.3f);

    const int mine = int(std::find_if(r.rows.begin(), r.rows.end(), [](const Profile::Match::Row& q) { return q.me; }) - r.rows.begin());
    const float in = eased(0, .35f);
    b.label(HudArt::Title, 59, {m, 123.5f + 14 * (1 - in)}, r.isDeathmatch() ? place(mine + 1) : std::string(r.isWin() ? "VICTORY  " : "DEFEAT  ") + std::to_string(r.won) + " - " + std::to_string(r.lost),
        r.isDeathmatch() ? hex(0xECE8E1, in) : hex(r.isWin() ? 0x6FE3C6 : 0xF0384F, in), Brush::Middle, .2f);

    static constexpr struct { const char* name; float x; } kTabs[]{{"PROGRESSION", -170}, {"SCOREBOARD", 0}, {"PERFORMANCE", 171}};
    art.rect({m - 244, 205.5f}, {490, 1}, hex(0xECE8E1, .45f));
    const float line = kit.glide("summary tab", kTabs[c.summaryTab].x, 14);
    art.rect({m + line - 74, 205}, {150, 3}, hex(0x2FE0B4));
    for (int k = 0; k < 3; k++) {
        if (kit.zone(kTabs[k].name, {m + kTabs[k].x - 80, 172}, {160, 38}, nullptr, HudArt::SubtabHover, HudArt::MenuClick)) c.summaryTab = k;
        b.label(HudArt::Medium, 11.7f, {m + kTabs[k].x, 190}, kTabs[k].name, k == c.summaryTab ? hex(0x2FE0B4) : hex(0xECE8E1, .72f + .28f * kit.warm()), Brush::Middle, 2.3f);
    }
    b.line({{m - 4, 222}, {m, 218}, {m + 4, 222}}, hex(0xECE8E1, .5f), 1.2f);

    const auto& me = r.rows[size_t(std::min(mine, int(r.rows.size()) - 1))];
    if (c.summaryTab == 1) {
        static constexpr struct { const char* name; float x, wide; unsigned tint; float alpha; } kHead[]{{"PLAYER", -392, 392, 0x41596C, .62f}, {"AVG COMBAT SCORE", 1, 196, 0x3A5468, .62f}, {"KDA", 197, 196, 0x6C8594, .62f}};
        for (const auto& h : kHead) {
            art.rect({m + h.x, 248}, {h.wide, 34}, hex(h.tint, h.alpha));
            b.label(HudArt::Regular, 9.9f, {m + h.x + h.wide / 2 + (h.x < 0 ? 9 : 0), 266}, h.name, hex(0xECE8E1), Brush::Middle, .2f);
        }
        // as far apart as in the game, while everybody fits over the button
        const float n = float(r.rows.size()), each = std::min(51.f, 660 / std::max(n, 1.f)), tall = each - 2;
        for (size_t k = 0; k < r.rows.size(); k++) {
            const auto& q = r.rows[k];
            const float comes = eased(.12f + .03f * float(k), .3f), y = 287 + each * float(k), x = m - 400 - 30 * (1 - comes), middle = y + tall / 2;
            const auto tint = [&](unsigned rgb, float a) { return hex(rgb, a * comes); };
            if (q.ally) {
                art.rect({x, y}, {4, tall}, tint(0x3FD6B4, 1));
                art.rect({x + 4, y}, {392, tall}, tint(0x2F7F72, .84f));
                art.rect({x + 396, y}, {197, tall}, tint(0x2A6A62, .74f));
                art.rect({x + 593, y}, {196, tall}, tint(0x265C57, .74f));
            } else {
                art.rect({x, y}, {4, tall}, q.me ? tint(0xF0D27A, 1) : tint(0xFF4655, 1));
                b.across({x + 4, y}, {392, tall}, q.me ? tint(0x7C957F, .84f) : tint(0x9A3B4B, .88f), q.me ? tint(0x7C957F, .84f) : tint(0x963A4A, .9f));
                art.rect({x + 396, y}, {197, tall}, q.me ? tint(0x5F8078, .74f) : tint(0x7A3748, .74f));
                art.rect({x + 593, y}, {196, tall}, q.me ? tint(0x5A726A, .72f) : tint(0x6E2C3C, .76f));
            }
            art.image(art.find("face:" + q.agent), {x + 4, y}, {tall, tall}, {1, 1, 1, comes});
            b.label(HudArt::Medium, 13.4f, {x + 61, middle + 1}, kit.shortened(HudArt::Medium, 13.4f, q.name, 320), tint(0xFFFFFF, 1), Brush::Left, .3f);
            b.label(HudArt::Medium, 11.6f, {x + 494, middle}, dotted(q.score), tint(0xFFFFFF, 1), Brush::Middle, .5f);
            const int values[]{q.kills, q.deaths, q.assists};
            for (int v = 0; v < 3; v++) {
                b.label(HudArt::Medium, 11.6f, {x + 646 + 49 * float(v), middle}, std::to_string(values[v]), tint(0xFFFFFF, 1), Brush::Middle, .5f);
                if (v) b.label(HudArt::Regular, 10, {x + 622 + 49 * float(v), middle}, "/", tint(0xFFFFFF, .4f), Brush::Middle);
            }
        }
    } else if (c.summaryTab == 0) {
        // what it gave
        const float x = m - 392, full = 785;
        const long ofKills = r.kills * 20;
        const std::pair<std::string, long> lines[]{{"MATCH COMPLETED", r.xp()}, {std::to_string(r.kills) + " KILLS", ofKills}, {"TOTAL", r.xp() + ofKills}};
        for (int k = 0; k < 3; k++) {
            const float y = 287 + 51 * float(k);
            art.rect({x, y}, {full, 49}, k == 2 ? hex(0x6C8594, .6f) : hex(0x41596C, .5f));
            b.label(HudArt::Medium, 13, {x + 24, y + 25}, lines[k].first, hex(0xECE8E1), Brush::Left, 1);
            b.label(HudArt::Medium, 13, {x + full - 24, y + 25}, "+" + dotted(lines[k].second) + " XP", hex(0x2FE0B4), Brush::Right, .6f);
        }
        b.label(HudArt::Title, 40, {x, 500}, "LEVEL " + std::to_string(c.me.level()), hex(0xECE8E1));
        b.label(HudArt::Medium, 12, {x + full, 506}, dotted(c.me.toGo()) + " XP TO GO", hex(0xECE8E1, .7f), Brush::Right, 1);
        art.rect({x, 532}, {full, 8}, hex(0xFFFFFF, .18f));
        art.rect({x, 532}, {full * float(c.me.xp % Profile::kLevel) / float(Profile::kLevel) * eased(.2f, .8f), 8}, hex(0x2FE0B4));
        for (size_t k = 0; k < Profile::kCounts; k++) {
            const Profile::Mission& q = Profile::kMissions[k];
            const float y = 585 + 62 * float(k);
            const long done = std::min(c.me.counts[k], q.goal);
            b.diamond({x + 10, y}, 9, hex(0xECE8E1), 1.8f);
            if (c.me.paid[k]) b.diamond({x + 10, y}, 5, hex(0x24FFC8));
            b.label(HudArt::Medium, 12, {x + 32, y}, upper(q.name), hex(0xECE8E1), Brush::Left, .8f);
            b.label(HudArt::Medium, 12, {x + full, y}, c.me.paid[k] ? "COMPLETE" : dotted(done) + " / " + dotted(q.goal), hex(0xECE8E1, .8f), Brush::Right, .4f);
            art.rect({x, y + 20}, {full, 4}, hex(0xFFFFFF, .15f));
            art.rect({x, y + 20}, {full * float(done) / float(q.goal), 4}, hex(0x2FE0B4));
        }
        clientRating({x, 838}, r, eased(.3f, .9f));
    } else {
        // how the player did, and against the others
        char ratio[16], pace[16];
        std::snprintf(ratio, sizeof ratio, "%.2f", double(r.kills) / std::max(r.deaths, 1));
        std::snprintf(pace, sizeof pace, "%.1f", r.seconds ? r.kills * 60. / r.seconds : 0.);
        long all = 0;
        for (const auto& q : r.rows) all += q.score;
        const std::pair<const char*, std::string> cells[]{{"KILLS", std::to_string(r.kills)}, {"DEATHS", std::to_string(r.deaths)}, {"ASSISTS", std::to_string(me.assists)},
            {"K/D", ratio}, {"HEADSHOT %", std::to_string(r.headshots) + "%"}, {"KILLS PER MINUTE", pace},
            {"COMBAT SCORE", dotted(me.score)}, {"AVERAGE OF EVERYBODY", dotted(all / long(std::max<size_t>(r.rows.size(), 1)))}, {"PLACE", std::to_string(mine + 1) + " OF " + std::to_string(r.rows.size())}};
        for (int k = 0; k < 9; k++) {
            const float cell = 257, x = m - 392 + (cell + 7) * float(k % 3), y = 260 + 212 * float(k / 3);
            b.shade({x, y}, {cell, 205}, hex(0x41596C, .4f), hex(0x41596C, .68f));
            kit.cardEdge({x, y}, {cell, 205});
            b.label(HudArt::Title, 54, {x + cell / 2, y + 88}, cells[k].second, hex(0xECE8E1), Brush::Middle);
            b.label(HudArt::Medium, 11, {x + cell / 2, y + 156}, cells[k].first, hex(0xECE8E1, .7f), Brush::Middle, 1.6f);
        }
    }

    const bool again = kit.zone("again", {m - 119, 962}, {240, 69}, nullptr, HudArt::Silent, HudArt::Silent);
    const float over = kit.warm();
    kit.border({m - 119, 962}, {240, 69}, hex(0x8FB0C0, .35f + .5f * over));
    for (const float s : {m - 120, m + 119}) art.rect({s, 992}, {3, 9}, hex(0x1B3A50));
    b.shade({m - 115, 966}, {232, 62}, hex(0xDC3A47), hex(0xFF4655));
    if (over > .01f) art.rect({m - 115, 966}, {232, 62}, hex(0xFFFFFF, .12f * over + .1f * kit.held()));
    b.label(HudArt::Title, 32.5f, {m, 997.5f}, "PLAY AGAIN", hex(0xECE8E1), Brush::Middle, .3f);

    clientCrumbs("MATCH SUMMARY", {}, 0);
    clientFrame(2);
    if (!c.result) return;
    if (!again) return;
    c.me.mode = c.result->kind();
    c.result.reset();
    c.go(Client::Lobby, time);
    startSearch();
}
