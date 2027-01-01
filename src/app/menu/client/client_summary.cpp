// How a deathmatch ended: the place of the player and everybody else, what it gave, and how the player did.
#include "app/app.h"
#include <algorithm>
#include <cmath>
#include <ctime>

namespace {
    std::string upper(std::string t) {
        for (char& c : t) c = char(std::toupper(static_cast<unsigned char>(c)));
        return t;
    }

    std::string dotted(long n) {
        std::string s = std::to_string(n);
        for (int k = int(s.size()) - 3; k > 0; k -= 3) s.insert(size_t(k), ",");
        return s;
    }

    std::string place(int n) {
        static constexpr const char* kEnds[] = {"TH", "ST", "ND", "RD"};
        return std::to_string(n) + kEnds[n < 4 ? n : 0] + " PLACE";
    }
}

// The bar of the newer client, with its icons, for the pages that have it.
void App::clientNav() {
    Client& c = *program.client;
    const Brush b{kit, kit.art, c.art};
    HudArt& art = kit.art;
    const float m = kit.center() - 28, right = kit.width();
    b.fill({{m - 370, 0}, {m + 430, 0}, {m + 380, 53}, {m - 318, 53}}, hex(0x04141F, .62f));
    b.fill({{m + 369, 0}, {m + 430, 0}, {m + 380, 53}, {m + 316, 53}}, hex(0x020A10, .7f));
    const auto leaves = [&](int to) {
        c.result.reset();
        page = to;
    };
    struct Icon { const char* name; float x; };
    static constexpr Icon kIcons[]{{"home", -300}, {"battlepass", -242}, {"agents", -182}, {"career", 184}, {"collection", 242}, {"store", 299}, {"premier", 372}};
    for (const Icon& i : kIcons) {
        const std::string name = i.name;
        const bool opens = name != "premier", pressed = opens && kit.zone(i.name, {m + i.x - 27, 0}, {54, 53}, nullptr, HudArt::MenuHover, HudArt::MenuClick);
        const float w = opens ? kit.warm() : 0;
        b.picture("nav:" + name, {m + i.x - 15, 12}, {30, 30}, hex(0xECE8E1, .82f + .18f * w));
        if (w > .02f) art.rect({m + i.x - 20, 50}, {40, 3}, hex(0xFF4655, w));
        if (!pressed) continue;
        leaves(name == "collection" ? CollectionPage : MatchPage);
        if (name == "collection") shelf = {};
        else c.go(name == "agents" ? Client::Agents : name == "career" ? Client::Career : name == "store" ? Client::Store : Client::Home, time);
        return;
    }
    const bool plays = kit.zone("play", {m - 140, 0}, {280, 53}, nullptr, HudArt::MenuHover, HudArt::MenuClick);
    b.fill({{m - 169, 0}, {m + 170, 0}, {m + 118, 53}, {m - 117, 53}}, hex(0xDA3A47));
    if (const float w = kit.warm(); w > .01f) b.fill({{m - 169, 0}, {m + 170, 0}, {m + 118, 53}, {m - 117, 53}}, hex(0xFFFFFF, .12f * w));
    for (const float s : {-1.f, 1.f}) b.line({{m + s * 173, 0}, {m + s * 105, 70}}, hex(0x5AA9C4, .35f), 1);
    b.label(HudArt::Title, 33, {m, 26}, "PLAY", hex(0xECE8E1), Brush::Middle, 2.8f);
    if (plays) {
        leaves(MatchPage);
        c.go(Client::Lobby, time);
        return;
    }

    // what it has, and the settings
    const std::pair<const char*, std::string> money[]{{"logo", "0"}, {"", dotted(10 * (c.me.level() - 1))}};
    for (int k = 0; k < 2; k++) {
        const float x = right - 246 + 100 * float(k);
        b.ring({x, 26}, 10.5f, hex(0xECE8E1, .85f), 1.3f);
        if (k) b.label(HudArt::Bold, 9, {x, 26}, "R", hex(0xECE8E1), Brush::Middle);
        else b.picture("logo", {x - 9.5f, 16.5f}, {19, 19}, hex(0xECE8E1, .95f));
        b.label(HudArt::Medium, 12, {x + 17, 26}, money[k].second, hex(0xECE8E1), Brush::Left, .3f);
    }
    if (kit.zone("gear", {right - 50, 2}, {48, 48})) leaves(GeneralPage);
    b.picture("icon:settings", {right - 41, 11}, {30, 30}, hex(0xECE8E1, .85f + .15f * kit.warm()));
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
    art.rect({0, 0}, {wide, 1080}, hex(0x0B1A26));
    art.cover(behind ? behind : c.art.find("lobby"), {0, 0}, {wide, 1080}, {.16f, .3f, .4f}, 1.45f);
    art.blur({0, 0}, {wide, 1080}, 3.2f);
    b.shade({0, 0}, {wide, 620}, hex(0x04405F, .74f), hex(0x0C3A52, .66f));
    b.shade({0, 620}, {wide, 460}, hex(0x0C3A52, .66f), hex(0x1C3348, .74f));
    b.across({0, 0}, {wide * .42f, 1080}, hex(0x0A121A, .93f), hex(0x0A121A, 0));
    b.across({wide * .58f, 0}, {wide * .42f, 1080}, hex(0x0A121A, 0), hex(0x0A121A, .9f));
    // the drawing behind the title
    for (const float s : {-1.f, 1.f}) {
        b.line({{m + s * 105, 70}, {m + s * 4, 170}, {m + s * 4, 232}, {m + s * 10, 246}}, hex(0x5AA9C4, .2f), 1);
        b.line({{m + s * 60, 60}, {m, 120}}, hex(0x5AA9C4, .14f), 1);
    }

    const bool back = kit.zone("back", {0, 2}, {330, 52});
    const float w = kit.warm();
    b.line({{38 - 3 * w, 11}, {21 - 3 * w, 27}, {38 - 3 * w, 43}}, hex(0xFFFFFF), 2.6f);
    b.diamond({33 - 3 * w, 27}, 2.4f, hex(0xFFFFFF));
    b.label(HudArt::Medium, 13.6f, {53, 27.5f}, "BACK", hex(0xFFFFFF, .5f + .4f * w), Brush::Left, 2.3f);
    b.label(HudArt::Medium, 13.6f, {117, 27.5f}, "//", hex(0xFFFFFF, .5f), Brush::Left, 1);
    b.label(HudArt::Bold, 13.9f, {141, 27.5f}, "MATCH SUMMARY", hex(0xFFFFFF), Brush::Left, 2.4f);

    // when and where
    char day[32] = "", clock[16];
    const std::time_t when = std::time_t(r.when);
    if (std::tm t{}; localtime_s(&t, &when) == 0) std::strftime(day, sizeof day, "%b %d, %Y", &t);
    std::snprintf(clock, sizeof clock, "%d:%02d", r.seconds / 60, r.seconds % 60);
    const std::pair<std::string, float> facts[]{{upper(day), .5f}, {r.mode, .5f}, {"MAP - " + mapTitle(std::wstring(r.map.begin(), r.map.end())), 1}, {clock, .5f}};
    for (int k = 0; k < 4; k++) b.label(HudArt::Medium, 9, {78, 102.5f + 16 * float(k)}, facts[k].first, hex(0xECE8E1, facts[k].second), Brush::Left, 2.3f);

    const int mine = int(std::find_if(r.rows.begin(), r.rows.end(), [](const Profile::Match::Row& q) { return q.me; }) - r.rows.begin());
    const float in = eased(0, .35f);
    b.label(HudArt::Title, 59, {m, 123.5f + 14 * (1 - in)}, place(mine + 1), hex(0xECE8E1, in), Brush::Middle, .2f);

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
            art.rect({x, y}, {4, tall}, q.me ? tint(0xF0D27A, 1) : tint(0xFF4655, 1));
            b.across({x + 4, y}, {392, tall}, q.me ? tint(0x7C957F, .84f) : tint(0x9A3B4B, .88f), q.me ? tint(0x7C957F, .84f) : tint(0x963A4A, .9f));
            art.rect({x + 396, y}, {197, tall}, q.me ? tint(0x5F8078, .74f) : tint(0x7A3748, .74f));
            art.rect({x + 593, y}, {196, tall}, q.me ? tint(0x5A726A, .72f) : tint(0x6E2C3C, .76f));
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
            b.picture(q.weekly ? "icon:weekly" : "icon:clock", {x, y - 10}, {20, 20}, hex(0xECE8E1));
            b.label(HudArt::Medium, 12, {x + 32, y}, upper(q.name), hex(0xECE8E1), Brush::Left, .8f);
            b.label(HudArt::Medium, 12, {x + full, y}, c.me.paid[k] ? "COMPLETE" : dotted(done) + " / " + dotted(q.goal), hex(0xECE8E1, .8f), Brush::Right, .4f);
            art.rect({x, y + 20}, {full, 4}, hex(0xFFFFFF, .15f));
            art.rect({x, y + 20}, {full * float(done) / float(q.goal), 4}, hex(0x2FE0B4));
        }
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

    // the party, and who is there
    art.rect({0, 1045}, {447, 32}, hex(0x081420, .8f));
    b.label(HudArt::Regular, 11.5f, {15, 1061}, "Party:", hex(0x8FA0C8), Brush::Left, .3f);
    b.ring({431, 1061}, 10, hex(0xECE8E1, .8f), 1.4f);
    b.disc({431, 1061}, 3, hex(0xECE8E1, .8f));
    art.rect({wide - 55, 52}, {55, 175}, hex(0x3A424C, .9f));
    art.rect({wide - 55, 52}, {55, 55}, hex(0x6A727C, .6f));
    b.picture("card:" + c.me.card + ":S", {wide - 51, 56}, {46, 46});
    b.disc({wide - 6, 91}, 5, hex(0x5FC9B1));
    for (int k = 0; k < 3; k++) b.label(HudArt::Medium, 9.5f, {wide - 28, 130 + 40 * float(k)}, "0", hex(0xFFFFFF), Brush::Middle);

    clientNav();
    if (!c.result) return;
    if (back) c.result.reset();
    if (!again) return;
    c.result.reset();
    c.me.mode = 1;
    c.go(Client::Lobby, time);
    startSearch();
}
