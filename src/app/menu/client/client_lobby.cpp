// Before a match: the card of the player, the drill and the wait for a match.
#include "app/app.h"
#include <algorithm>
#include <cmath>

namespace {
    struct Seat {
        std::string card, name, title;
        int level = 1;
        bool ready = true;
    };

    std::string three(int n) {
        char b[16];
        std::snprintf(b, sizeof b, "%03d", n);
        return b;
    }

    // The card of the player. x: its middle; top: of the white line over it; k: 1 is the size of the lobby
    void drawSeat(const Brush& b, const Seat& s, float x, float top, float k, float seen) {
        HudArt& art = b.art;
        const auto p = [&](float a, float c) { return ImVec2{x + a * k, top + c * k}; };
        const auto color = [&](unsigned rgb, float a = 1) { return hex(rgb, a * seen); };

        // the picture, which goes on under the name and fades towards the point
        const HudImage* tall = b.client.find("card:" + s.card + ":L");
        const auto at = [&](float a, float c, float alpha) { return Brush::Corner{p(a, c), {(a + 134) / 268, std::clamp((c - 11) / 640, 0.f, 1.f)}, alpha * seen}; };
        b.fill({p(-134, 11), p(134, 11), p(134, 534), p(0, 668), p(-134, 534)}, color(0x10243A, .55f));
        b.cut(tall, {at(-134, 11, 1), at(134, 11, 1), at(134, 451, 1), at(-134, 451, 1)});
        constexpr float deep = .35f;  // it leaves its place to the bars
        b.cut(tall, {at(-134, 489, deep), at(134, 489, deep), at(134, 536, deep * .2f), at(0, 660, 0), at(-134, 536, deep * .2f)}, .75f);
        b.shade(p(-134, 370), {268 * k, 81 * k}, color(0x0B1420, 0), color(0x0B1420, .38f));

        // the frame: a line close to the card and a fainter one around it
        const HudColor strong = color(0xE9F4FA, .9f), thin = color(0xBFD8E6, .34f);
        for (const float m : {-1.f, 1.f}) {
            b.line({p(140 * m, 489), p(140 * m, 533), p(122 * m, 552)}, strong, 1.6f);
            b.line({p(141 * m, 8), p(141 * m, 60), p(147 * m, 68), p(147 * m, 520), p(140 * m, 540), p(70 * m, 612)}, thin, 1);
            b.line({p(56 * m, 616), p(56 * m, 644), p(5 * m, 694), p(5 * m, 704)}, color(0xDCEAF2, .5f), 1.2f);
            b.line({p(39 * m, 634), p(39 * m, 655)}, color(0xDCEAF2, .6f), 1.6f);
            b.line({p(56 * m, 612), p(39 * m, 634)}, color(0xDCEAF2, .35f), 1);
        }
        // the point, for the rank
        const ImVec2 tip = p(0, 629);
        b.fill({{tip.x, tip.y - 71 * k}, {tip.x + 54 * k, tip.y - 12 * k}, {tip.x + 54 * k, tip.y + 14 * k}, {tip.x, tip.y + 66 * k}, {tip.x - 54 * k, tip.y + 14 * k}, {tip.x - 54 * k, tip.y - 12 * k}},
            color(0x333A68, .55f));
        b.shade({tip.x - 54 * k, tip.y - 12 * k}, {108 * k, 26 * k}, color(0x1C2744, 0), color(0x1C2744, .25f));
        b.diamond(tip, 13 * k, color(0xAFC0DC, .6f), 1);
        b.diamond(tip, 7 * k, color(0xAFC0DC, .18f));
        b.line({{tip.x, tip.y - 66 * k}, {tip.x, tip.y - 13 * k}}, color(0xAFC0DC, .16f), 1);
        b.fill({p(-3, 674), p(3, 674), p(0, 678)}, color(0xDCEAF2, .8f));

        // the two bars of who is playing here
        const HudImage* bar = b.client.find("frame_accent");
        for (const float m : {-1.f, 1.f}) {
            // in the picture its light goes around it: it is placed by the bar itself
            const ImVec2 middle = p(95.5f * m, 580.5f), size{88 * k, 112 * k};
            art.image(bar, {middle.x - size.x / 2, middle.y - size.y / 2}, size, {1, 1, .93f, seen}, m > 0);
        }

        // the name
        art.rect(p(-140.5f, 451), {281 * k, 38 * k}, color(0xFEFEE0));
        b.shade(p(-134, 489), {268 * k, 14 * k}, color(0x04080E, .7f), color(0x04080E, 0));
        const float lifted = 470;
        const ImVec2 v = p(-85, lifted);
        b.fill({{v.x - 8 * k, v.y - 7 * k}, {v.x - 8 * k, v.y + 2 * k}, {v.x, v.y + 11 * k}, {v.x + 8 * k, v.y + 2 * k}, {v.x + 8 * k, v.y - 7 * k}, {v.x, v.y + 1 * k}}, color(0x1B2430));
        b.diamond({v.x, v.y - 7 * k}, 4 * k, color(0x1B2430));
        b.label(HudArt::Medium, 12.6f * k, p(0, lifted), b.kit.shortened(HudArt::Medium, 12.6f * k, s.name, 190 * k), color(0x2A2E36), Brush::Middle, .5f);
        std::string title = s.title;
        for (char& l : title) l = char(std::toupper(static_cast<unsigned char>(l)));
        b.label(HudArt::Medium, 9.8f * k, p(0, 504), title, color(0xE8EEF2), Brush::Middle, 2.9f * k);
        if (s.ready) b.label(HudArt::Medium, 12.6f * k, p(0, 433.5f), "READY", color(0xFFFFFF), Brush::Middle, .3f);

        // the line over it, open for the level
        for (const float m : {-1.f, 1.f}) art.rect({std::min(p(45 * m, 0).x, p(141 * m, 0).x), top}, {96 * k, 5.5f * k}, color(0xFFFFFF));
        b.fill({p(-43, 8), p(-31, -8), p(31, -8), p(43, 8), p(31, 24), p(-31, 24)}, color(0x10202F));
        for (const float m : {-1.f, 1.f}) b.line({p(32 * m, -6), p(43 * m, 8), p(32 * m, 22)}, color(0xFFFFFF), 2);
        b.line({p(-31, -8), p(31, -8)}, color(0xBFD8E6, .5f), 1);
        b.line({p(-31, 24), p(31, 24)}, color(0xBFD8E6, .5f), 1);
        b.label(HudArt::Medium, 11.5f * k, p(0, 8), three(s.level), color(0xFFFFFF), Brush::Middle, .5f);
        for (int q = 0; q < 4; q++) art.rect(p(119 + 6 * float(q), -6 - 5 - 4 * float(q)), {4 * k, (5 + 4 * float(q)) * k}, color(0x2BA69A, .75f));
    }
}

void App::clientLobby() {
    Client& c = *program.client;
    const Brush b{kit, kit.art, c.art};
    HudArt& art = kit.art;
    const float m = kit.center() - 1, age = float(time - c.screenAt);
    art.cover(c.art.find("lobby"), {0, 0}, {kit.width(), 1080}, {1, 1, 1}, 1.25f);
    art.blur({0, 0}, {kit.width(), 1080}, 9);
    b.shade({0, 0}, {kit.width(), 1080}, hex(0x0C1A2A, .45f), hex(0x0B2A40, .25f));
    // a light from above, with the lines of the game coming down from it
    b.across({m - 620, 0}, {620, 1080}, hex(0x1D6E96, 0), hex(0x1D6E96, .2f));
    b.across({m, 0}, {620, 1080}, hex(0x1D6E96, .2f), hex(0x1D6E96, 0));
    b.line({{m - 170, 190}, {m, 100}, {m + 170, 190}}, hex(0x5AA9C4, .22f), 1);
    b.line({{m, 92}, {m, 170}}, hex(0x5AA9C4, .3f), 1);

    // the corner: back, and what is going to be played
    if (kit.zone("home", {0, 20}, {290, 76})) c.go(Client::Home, time);
    const float w = kit.warm();
    b.line({{59 - 4 * w, 30}, {31 - 4 * w, 58.5f}, {59 - 4 * w, 87}}, hex(0xFFFFFF), 4.2f);
    b.diamond({50, 58.5f}, 3.5f, hex(0xFFFFFF));
    art.rect({84, 33}, {1, 52}, hex(0xFFFFFF, .35f));
    b.label(HudArt::Title, 33, {98, 58}, c.mode().name, hex(0xDCD9D2));

    if (c.searches()) {
        const long gone = long(time - c.since);
        char clock[16];
        std::snprintf(clock, sizeof clock, "%02ld:%02ld", gone / 60, gone % 60);
        if (kit.zone("cancel", {m - 110, 34}, {50, 50}) && c.found < 0) c.since = -1, sayClient(ClientArt::Cancelled);
        const ImVec2 x{m - 85, 58.5f};
        b.diamond(x, 20, hex(0x0E1722, .85f));
        b.diamond(x, 20, hex(0xB2505C, .6f + .4f * kit.warm()), 1.2f);
        for (const float s : {-1.f, 1.f}) b.line({{x.x - 6.5f, x.y - 6.5f * s}, {x.x + 6.5f, x.y + 6.5f * s}}, hex(0xFFFFFF), 2);
        b.label(HudArt::Title, 42, {m - 2, 47}, clock, hex(0xF3F1EC), Brush::Middle);
        b.label(HudArt::Medium, 11.8f, {m - 1, 86}, std::string("SEARCHING") + std::string("...", size_t(time * 2) % 3 + 1), hex(0xE8EEF2), Brush::Middle, .7f);
    }

    // who is here, in the other corner
    const float right = kit.width();
    b.picture("logo_large", {right - 74, 36}, {52, 52}, hex(0xFF4655));
    art.rect({right - 259, 29}, {160, 65}, hex(0x3B4A5C, .75f));
    if (kit.zone("myself", {right - 323, 29}, {224, 65})) c.picksCard = true;
    art.rect({right - 259, 29}, {160, 65}, hex(0xFFFFFF, .1f * kit.warm()));
    b.picture("card:" + c.me.card + ":S", {right - 323, 29}, {64, 65});
    b.label(HudArt::Medium, 15.5f, {right - 247, 51}, kit.shortened(HudArt::Medium, 15.5f, c.me.name, 140), hex(0xFFFFFF), Brush::Left, .7f);
    b.label(HudArt::Medium, 11, {right - 247, 77}, "#" + c.me.tag, hex(0xFFFFFF), Brush::Left, .5f);
    const auto here = [&](float x) { b.disc({x, 85}, 7.5f, hex(0x17232F)), b.disc({x, 85}, 6, hex(0x86E01E)); };
    here(right - 270);

    // the player in the middle, and the places nobody is in: every drill is played alone
    static constexpr struct { float x, top; } kEmpty[]{{-293.5f, 224}, {292, 224}, {-583, 233}, {573, 231}};
    const auto arrives = [&](int k) {
        const float part = std::clamp((age - .05f * float(k)) / .3f, 0.f, 1.f);
        return 1 - (1 - part) * (1 - part) * (1 - part);
    };
    for (int k = 3; k >= 0; k--) {
        const auto& q = kEmpty[k];
        const float in = arrives(k + 1), px = m + q.x, top = q.top + 30 * (1 - in);
        constexpr float wide = 241, tall = 503;
        b.shade({px - wide / 2, top}, {wide, tall}, hex(0x2A3E52, .42f * in), hex(0x2A3E52, 0));
        art.image(c.art.find("frame_pattern"), {px - wide / 2, top}, {wide, tall * .88f}, hex(0x9FB6C8, .3f * in));
        art.rect({px - wide / 2, top}, {wide, 1.2f}, hex(0xC9D8E2, .5f * in));
        for (const float s : {0.f, wide - 1}) b.shade({px - wide / 2 + s, top}, {1.2f, tall}, hex(0xC9D8E2, .4f * in), hex(0xC9D8E2, 0));
        b.diamond({px, 517}, 32, hex(0xFFFFFF, .22f * in), 1);
        art.rect({px - 11, 515.3f}, {22, 3.4f}, hex(0xFFFFFF, .5f * in));
        art.rect({px - 1.7f, 506}, {3.4f, 22}, hex(0xFFFFFF, .5f * in));
    }
    {
        const float in = arrives(0), top = 192 + 30 * (1 - in);
        drawSeat(b, {c.me.card, c.me.name, c.me.title, c.me.level()}, m, top, 1, in);
        if (kit.zone("seat", {m - 140, top}, {280, 540})) c.picksCard = true;
    }

    // who can come in
    const float tx = m + 483;
    b.label(HudArt::Medium, 12.2f, {tx, 202}, c.me.closedParty ? "CLOSED PARTY" : "OPEN PARTY", hex(0xE8EEF2), Brush::Left, 1.4f);
    if (kit.zone("closed", {tx, 186}, {216, 32})) c.me.closedParty = !c.me.closedParty, saveProfile();
    const float on = kit.glide("closed party", c.me.closedParty ? 1.f : 0.f, 16), kx = tx + 166 + 33 * on;
    const HudColor edge = hex(0xFFFFFF, .95f), lit = hex(0x45E8B4, on);
    for (float glow = 5; glow > 0 && on > .05f; glow--) b.disc({kx, 201.5f}, 12 + 2 * glow, hex(0x45E8B4, .06f * on));
    b.fill({{tx + 148, 201.5f}, {tx + 157, 192.5f}, {tx + 205, 192.5f}, {tx + 205, 210.5f}, {tx + 157, 210.5f}}, hex(0x2F8F74, .35f + .55f * on));
    b.line({{tx + 148, 201.5f}, {tx + 157, 192.5f}, {tx + 205, 192.5f}, {tx + 205, 210.5f}, {tx + 157, 210.5f}}, edge, 1.4f, true);
    art.rect({tx + 156, 198.5f}, {std::max(kx - tx - 166, 0.f), 6}, lit);
    b.disc({kx, 201.5f}, 12, hex(0xFFFFFF));
    b.picture("icon:lock", {kx - 10.5f, 191.5f}, {18, 18}, hex(0x2A2E36));

    // the button
    const bool busy = c.searches();
    b.label(HudArt::Medium, 10.6f, {m, 957}, busy ? "CURRENTLY IN QUEUE" : c.isDeathmatch() ? c.mode().details : chosenDrill(), hex(0xE8EEF2, .9f), Brush::Middle, .6f);
    const bool starts = kit.zone("start", {m - 135, 969}, {270, 69}, nullptr, HudArt::Silent, HudArt::Silent);
    const float over = busy ? 0 : kit.warm(), held = kit.held();
    kit.border({m - 135, 969}, {270, 69}, hex(0xFFFFFF, busy ? .28f : .55f + .4f * over));
    // the frame is open in the middle of its sides
    for (const float side : {m - 136, m + 133}) art.rect({side, 993}, {4, 21}, hex(0x0D2335));
    const HudColor body = busy ? hex(0x6E8494, .32f) : hex(0xFF4655, .95f);
    art.rect({m - 129 + 2 * over, 976 + over}, {258 - 4 * over, 58 - 2 * over}, body);
    if (!busy) art.rect({m - 129 + 2 * over, 976 + over}, {258 - 4 * over, 58 - 2 * over}, hex(0xFFFFFF, .14f * over + .12f * held));
    b.label(HudArt::Title, 39, {m, 1005}, "START", busy ? hex(0xB9C7D2, .42f) : hex(0xFFFBF5), Brush::Middle, 2.2f);
    if (starts && !busy) startSearch();
    if (!busy) {
        const auto button = [&](const char* name, const std::string& icon, float x) {
            const bool pressed = kit.zone(name, {x, 976}, {190, 56}, nullptr, HudArt::MenuHover, HudArt::MenuClick);
            kit.border({x, 976}, {190, 56}, hex(0xFFFFFF, .25f + .5f * kit.warm()));
            art.rect({x, 976}, {190, 56}, hex(0xFFFFFF, .05f + .08f * kit.warm()));
            b.picture(icon, {x + 14, 991}, {26, 26});
            b.label(HudArt::Medium, 11, {x + 52, 1004}, name, hex(0xFFFFFF), Brush::Left, .9f);
            return pressed;
        };
        if (button("CHANGE MODE", std::string("mode:") + c.mode().id, m + 158)) c.choosing = true, c.openedAt = time;
        if (!c.isDeathmatch() && button("CHANGE DRILL", "icon:search", m + 358)) c.go(Client::Custom, time);
    }

    // the chat of the party
    art.rect({10, 1018}, {427, 42}, hex(0x0A1522, .72f));
    b.line({{31, 1030}, {58, 1030}, {58, 1046}, {39, 1046}, {35, 1050}, {35, 1046}, {31, 1046}}, hex(0xE8EEF2), 1.8f, true);
    for (const float y : {1035.f, 1040.f}) art.rect({36, y}, {17, 1.6f}, hex(0xE8EEF2));
    art.rect({75, 1030}, {1, 17}, hex(0xFFFFFF, .4f));
    ImGui::SetCursorScreenPos(b.at({92, 1029}));
    ImGui::PushFont(art.font(HudArt::Regular), art.letterHeight(HudArt::Regular, 11) * art.unit() / ImGui::GetStyle().FontScaleDpi);
    ImGui::PushStyleColor(ImGuiCol_FrameBg, 0);
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2{0, 0});
    ImGui::SetNextItemWidth(330 * art.unit());
    if (ImGui::InputTextWithHint("##party chat", "type here...", c.chat, sizeof c.chat, ImGuiInputTextFlags_EnterReturnsTrue) && c.chat[0]) {
        chat.say(ChatLog::Channel::Match, c.me.name + ": " + c.chat, time);
        c.chat[0] = 0;
    }
    ImGui::PopStyleVar();
    ImGui::PopStyleColor();
    ImGui::PopFont();

    b.picture("icon:mail", {right - 149, 1014}, {36, 36}, hex(0xE8EEF2));
    b.label(HudArt::Bold, 9.5f, {right - 115, 1053}, std::to_string(c.me.matches.size()), hex(0x45E8B4), Brush::Middle);
    b.diamond({right - 114, 1021}, 4, hex(0x45E8B4));
    b.disc({right - 87, 1032}, 1.6f, hex(0xFFFFFF, .5f));
    if (kit.zone("career", {right - 155, 1010}, {56, 52})) c.go(Client::Career, time);
    if (kit.zone("settings", {right - 70, 1010}, {50, 50})) page = GeneralPage;
    b.picture("icon:settings", {right - 64, 1016}, {33, 33}, hex(0xFFFFFF, .9f + .1f * kit.warm()));
}

// Every mode, over the lobby.
void App::clientModes() {
    Client& c = *program.client;
    const Brush b{kit, kit.art, c.art};
    HudArt& art = kit.art;
    const float wide = kit.width(), m = kit.center(), part = std::clamp(float(time - c.openedAt) / .18f, 0.f, 1.f), in = 1 - (1 - part) * (1 - part);
    b.glass({0, 0}, {wide, 1080}, hex(0x05080C, .82f * in));
    art.rect({0, 540 - 444 * in}, {wide, 888 * in}, hex(0x0F1B26, .985f));
    if (in < .9f) return;
    b.label(HudArt::Title, 34, {m + 3, 145}, "CHOOSE A MODE", hex(0xECE8E1), Brush::Middle);
    for (const float s : {-1.f, 1.f}) {
        const ImVec2 inner{m + 3 + s * 128, 143}, outer{m + 3 + s * 318, 143};
        s < 0 ? b.across({outer.x, 142.5f}, {190, 1.4f}, hex(0xECE8E1, .2f), hex(0xECE8E1, .5f)) : b.across({inner.x, 142.5f}, {190, 1.4f}, hex(0xECE8E1, .5f), hex(0xECE8E1, .2f));
        b.diamond(outer, 3, hex(0xECE8E1, .5f));
    }
    const ImVec2 cross{m + 820, 143};
    const bool closes = kit.zone("close", {cross.x - 26, cross.y - 26}, {52, 52});
    for (const float s : {-1.f, 1.f})
        for (const float t : {-1.f, 1.f}) b.line({{cross.x + 3 * t, cross.y + 3 * t * s}, {cross.x + (15 + 2 * kit.warm()) * t, cross.y + (15 + 2 * kit.warm()) * t * s}}, hex(0xECE8E1), 3);
    if (closes) c.choosing = false;

    constexpr ImVec2 kSize{816, 520};
    for (int k = 0; k < int(Client::kModes.size()); k++) {
        const Client::Mode& q = Client::kModes[size_t(k)];
        const ImVec2 at{m - 828 + (kSize.x + 24) * float(k), 300};
        ImGui::PushID(k);
        const bool chosen = kit.zone("mode", at, kSize, nullptr, HudArt::MenuHover, HudArt::MenuClick);
        ImGui::PopID();
        const float w = kit.warm();
        art.cover(c.art.find(std::string("tile:") + q.id), at, kSize, {1, 1, 1}, 1 + .04f * w);
        b.shade({at.x, at.y + kSize.y * .5f}, {kSize.x, kSize.y * .5f}, hex(0x0B141D, 0), hex(0x0B141D, .92f));
        if (k == c.me.mode) {
            art.image(c.art.find("tile_selected"), at, kSize, hex(0x1FF0B4, .78f));
            b.fill({at, {at.x + 56, at.y}, {at.x, at.y + 56}}, hex(0x1FF0B4));
            b.fill({{at.x + kSize.x, at.y + kSize.y}, {at.x + kSize.x - 92, at.y + kSize.y}, {at.x + kSize.x, at.y + kSize.y - 92}}, hex(0x1FF0B4));
        }
        kit.border(at, kSize, hex(0x8FA3AD, .55f + .45f * w));
        art.rect({at.x + kSize.x * .28f, at.y + kSize.y - 2.5f}, {kSize.x * .44f, 3}, hex(0xC9D3D8, .75f + .25f * w));
        const float ty = at.y + kSize.y - 76, name = b.label(HudArt::Title, 36, {at.x + 30, ty}, q.name, hex(0xECE8E1));
        b.picture(std::string("mode:") + q.id, {at.x + 52 + name, ty - 20}, {40, 40}, hex(0xECE8E1));
        b.label(HudArt::Regular, 12, {at.x + 31, ty + 38}, kit.shortened(HudArt::Regular, 12, q.about, kSize.x - 150), hex(0xECE8E1, .8f));
        if (!chosen) continue;
        c.me.mode = k;
        c.choosing = false;
        saveProfile();
    }
}

// What START plays: the drill chosen, or that it is any of them.
std::string App::chosenDrill() {
    const std::string& file = program.client->me.drill;
    if (!file.empty())
        for (const auto& [map, title] : mapNames)
            for (const SavedDrill& d : drillsOf(textOf(map)))
                if (d.file.filename().string() == file) {
                    std::string name = d.title;
                    for (char& l : name) l = char(std::toupper(static_cast<unsigned char>(l)));
                    return name;
                }
    return "RANDOM DRILL";
}

// Who the player is for the others: the card, the name and the title.
void App::clientCards() {
    Client& c = *program.client;
    const Brush b{kit, kit.art, c.art};
    HudArt& art = kit.art;
    const float wide = kit.width(), m = kit.center();
    b.glass({0, 0}, {wide, 1080}, hex(0x05080C, .8f));
    art.rect({0, 96}, {wide, 888}, hex(0x0F1B26, .985f));
    b.label(HudArt::Title, 34, {m, 145}, "PLAYER CARDS", hex(0xECE8E1), Brush::Middle);
    const bool closes = kit.zone("close", {m + 794, 117}, {52, 52});
    for (const float s : {-1.f, 1.f})
        for (const float t : {-1.f, 1.f}) b.line({{m + 820 + 3 * t, 143 + 3 * t * s}, {m + 820 + 15 * t, 143 + 15 * t * s}}, hex(0xECE8E1), 3);

    // as the others will see it
    drawSeat(b, {c.me.card, c.me.name, c.me.title, c.me.level(), false}, m - 660, 215, .9f, 1);
    if (!std::exchange(c.renames, true)) std::snprintf(c.typed, sizeof c.typed, "%s", c.me.name.c_str());
    b.label(HudArt::Medium, 10, {m - 800, 884}, "NAME", hex(0xECE8E1, .6f), Brush::Left, 1);
    if (kit.typing(c.typed, sizeof c.typed, "Your name", {m - 800, 896}, {280, 44}, 12) && c.typed[0]) c.me.name = c.typed;

    static constexpr float kCardWide = 134, kCardTall = 320, kApart = 14;
    const std::vector<std::string> names = c.art.names("card:");
    const float left = m - 440;
    kit.beginArea("cards", {left, 203}, {1270, 737});
    const int columns = 8;
    for (int k = 0; k < int(names.size()); k++) {
        const ImVec2 at{left + (kCardWide + kApart) * float(k % columns), kit.areaTop() + (kCardTall + kApart + 18) * float(k / columns)};
        if (!kit.shows(at.y, kCardTall)) continue;
        ImGui::PushID(k);
        const bool chosen = kit.zone("card", at, {kCardWide, kCardTall}, nullptr, HudArt::GunHover, HudArt::SkinEquip);
        const float w = kit.warm();
        const bool is = names[size_t(k)] == c.me.card;
        art.cover(c.art.find("card:" + names[size_t(k)] + ":L"), at, {kCardWide, kCardTall}, {1, 1, 1}, 1 + .04f * w);
        kit.border(at, {kCardWide, kCardTall}, is ? hex(0x1FF0B4) : hex(0xFFFFFF, .2f + .7f * w));
        if (is) art.rect({at.x, at.y + kCardTall - 5}, {kCardWide, 5}, hex(0x1FF0B4));
        std::string title = c.art.text("card:" + names[size_t(k)]);
        if (title.ends_with(" Card")) title.resize(title.size() - 5);
        b.label(HudArt::Regular, 8.5f, {at.x + kCardWide / 2, at.y + kCardTall + 11}, kit.shortened(HudArt::Regular, 8.5f, title, kCardWide), hex(0xECE8E1, .6f + .4f * w), Brush::Middle);
        ImGui::PopID();
        if (!chosen) continue;
        c.me.card = names[size_t(k)];
        saveProfile();
    }
    kit.endArea(float((int(names.size()) + columns - 1) / columns) * (kCardTall + kApart + 18));
    if (closes) closePicker();
}
