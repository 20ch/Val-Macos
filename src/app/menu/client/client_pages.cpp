// The pages behind the bar: the progression, the agents, the store and the custom game. Places are the ones of the game at 1920 x 1080.
#include "app/app.h"
#include "app/menu/client/client_parts.h"
#include <algorithm>
#include <cmath>
#include <random>
#include <sstream>

namespace {
    const HudColor kCream = hex(0xECE8E1), kDark = hex(0x0F1923), kGreen = hex(0x24FFC8), kGold = hex(0xF0CB74);

    void veil(const Brush& b) { b.shade({0, 0}, {b.kit.width(), b.kit.height()}, hex(0x151B27, .2f), hex(0x1B3A58, .2f)); }

    void framed(const Brush& b, ImVec2 at, ImVec2 size, float w = 0) {
        b.kit.border(at, size, hex(0x7C8A92, .75f + .25f * w));
        b.kit.border({at.x + 1, at.y + 1}, {size.x - 2, size.y - 2}, hex(0x7C8A92, .55f + .45f * w));
    }

    // To the page of the game: 4 numbers behind a picture, as the game mixes them from corner to corner.
    HudColor colorOf(const ClientArt& art, const std::string& name, unsigned otherwise, float alpha = 1) {
        const std::string& t = art.text(name);
        return hex(t.size() >= 6 ? unsigned(std::stoul(t.substr(0, 6), nullptr, 16)) : otherwise, alpha);
    }

    // Skins are as rare as their folder says.
    int tierOf(const ClientArt& art, const std::string& color) {
        const size_t cut = color.find("/Chromas/");
        const std::string& t = art.text("tier:" + color.substr(0, cut));
        return t.empty() ? 1 : std::clamp(t[0] - '0', 0, 4);
    }
    constexpr unsigned kTiers[]{0x5A9FE2, 0x009587, 0xD1548D, 0xF5955B, 0xFAD663};
}

void App::clientProgression() {
    Client& c = *program.client;
    const Brush b{kit, kit.art, c.art};
    HudArt& art = kit.art;
    veil(b);
    const long now = long(std::time(nullptr)), day = 86400 - now % 86400, week = 7 * 86400 - (now + 3 * 86400) % (7 * 86400);

    b.label(HudArt::Title, 24, {94, 158}, "MISSIONS", kCream);
    const ImVec2 at{94, 178}, size{460, 717};
    b.shade(at, size, hex(0x0F1923, .55f), hex(0x0F1923, .3f));
    b.shade(at, {size.x, 41}, hex(0x3A4449, .9f), hex(0x30393F, .75f));
    framed(b, at, size);
    b.label(HudArt::Bold, 11.5f, {126, 201}, "DAILY MISSIONS", kCream, Brush::Left, .2f);
    b.label(HudArt::Regular, 11.5f, {521, 201}, "Refills in " + clockOf(day), hex(0xECE8E1, .55f), Brush::Right, .4f);
    b.label(HudArt::Regular, 11.5f, {126, 245}, "+1,000 XP | +150 KC per Checkpoint", hex(0xECE8E1, .45f), Brush::Left, .4f);
    const int done = c.me.steps / Profile::kSteps;
    for (int k = 0; k < Profile::kCheckpoints; k++)
        clientCheckpoint({166 + 105.3f * float(k), 354.5f}, 43, k + 1, k == done ? c.me.steps % Profile::kSteps : 0, k < done, k == done, 34);
    for (const float x : {126.f, 262.f, 399.f}) art.rect({x, 489}, {124, 2}, hex(0xECE8E1, x == 262 ? .35f : .2f));
    b.label(HudArt::Bold, 11.5f, {126, 596}, "WEEKLY MISSIONS", kCream, Brush::Left, .2f);
    b.label(HudArt::Regular, 11.5f, {521, 596}, "Refills in " + clockOf(week), hex(0xECE8E1, .55f), Brush::Right, .4f);
    for (size_t k = 0; k < Profile::kCounts; k++) {
        const Profile::Mission& q = Profile::kMissions[k];
        const float y = 677.5f + 60 * float(k);
        const bool whole = c.me.paid[k];
        const long count = std::min(c.me.counts[k], q.goal);
        if (!whole) b.diamond({142, y}, 9, hex(0x2C363D));
        b.diamond({142, y}, 13.5f, whole ? kCream : hex(0x5B676E), 2);
        if (whole) b.line({{136, y}, {141, y + 5}, {155, y - 8}}, kGreen, 4.5f);
        b.label(HudArt::Medium, 11.5f, {166, y - 14}, q.name, kCream, Brush::Left, .4f);
        art.rect({166, y - 1}, {356, 4}, hex(0x6F7B80, .8f));
        art.rect({166, y - 1}, {356 * float(count) / float(q.goal), 4}, kCream);
        b.label(HudArt::Regular, 11.5f, {166, y + 17}, dotted(count) + "/" + dotted(q.goal), kCream, Brush::Left, .6f);
        b.label(HudArt::Regular, 11.5f, {521, y + 17}, "+" + dotted(q.xp) + " XP", kGreen, Brush::Right, .4f);
    }

    // what the next level brings: a card, which can be worn from now on
    const ActNow act = actNow();
    const std::vector<std::string> cards = c.art.names("card:");
    b.label(HudArt::Title, 24, {586, 158}, "BATTLEPASS", kCream);
    const ImVec2 p{586, 178}, s{1182, 480};
    art.cover(c.art.find("pass"), p, s, {1.1f, 1.1f, 1.1f});
    framed(b, p, s);
    b.label(HudArt::Medium, 14.5f, {607, 208}, "SEASON " + std::to_string(act.year) + " // ACT " + act.act, kCream, Brush::Left, .7f);
    const float ends = b.label(HudArt::Medium, 13, {607, 232}, "ENDS IN", kCream, Brush::Left, .2f);
    b.label(HudArt::Medium, 13, {612 + ends, 232}, std::to_string(act.days) + (act.days == 1 ? " DAY" : " DAYS"), kGold, Brush::Left, .2f);
    const int level = c.me.level();
    const std::string next = test.on ? "Get_Comfy_Gold" : cards.empty() ? "" : cards[size_t(level * 31) % cards.size()];
    const CardSeen seen{next, c.me.name, c.me.title, level, true, 0};
    drawCard(b, seen, {1177, 225}, .651f, 1);
    std::istringstream words(upper(c.art.text("card:" + next)));
    std::string line, word;
    float y = 530;
    std::vector<std::string> lines;
    while (words >> word) {
        if (!line.empty() && art.measure(HudArt::Medium, 20, line + " " + word, .8f).x > 420) lines.push_back(std::exchange(line, ""));
        line += (line.empty() ? "" : " ") + word;
    }
    lines.push_back(line);
    for (size_t k = lines.size(); k-- > 0; y -= 34) b.label(HudArt::Medium, 20, {606, y}, lines[k], kCream, Brush::Left, .8f);
    const float part = float(c.me.xp % Profile::kLevel) / float(Profile::kLevel);
    b.picture("nav:battlepass", {607, 571}, {26, 26}, kCream);
    b.label(HudArt::Medium, 11.5f, {640, 579}, "TIER " + std::to_string(level), kCream, Brush::Left, .2f);
    const bool has = c.me.card == next;
    b.label(HudArt::Medium, 11.5f, {1040, 579}, has ? "COMPLETED" : dotted(c.me.toGo()) + " XP TO GO", kGreen, Brush::Right, .1f);
    art.rect({640, 593}, {400, 5}, hex(0x6F7B80, .7f));
    art.rect({640, 593}, {400 * (has ? 1.f : part), 5}, kCream);
    if (heroButton(b, "wear", {1456, 528}, {290, 70}, kCream, !next.empty())) {
        c.me.card = next;
        saveProfile();
        c.tell("Everything is free here: you wear this card now.", time);
    }
    drawPoints(b, {1572, 554}, 10, kDark);
    b.label(HudArt::Bold, 13, {1588, 554}, "0", kDark, Brush::Left, .3f);
    b.label(HudArt::Medium, 11.5f, {1601, 576.5f}, has ? "YOU WEAR IT" : "UNLOCK THIS CARD", kDark, Brush::Middle, .1f);

    b.label(HudArt::Title, 24, {586, 703}, "OBJECTIVES", kCream);
    static constexpr struct { const char* agent; long cost; const char* shows; } kGoals[]{{"Smonk", 2500, "title"}, {"Iris", 5000, "voice"}, {"Sprinter", 4000, "spray"}};
    for (int k = 0; k < 3; k++) {
        const ImVec2 q{586 + 400 * float(k), 725}, z{382, 168};
        ImGui::PushID(k);
        const bool opens = kit.zone("objective", q, z, nullptr, HudArt::GunHover, HudArt::GunSelect);
        ImGui::PopID();
        const float w = kit.warm();
        art.cover(c.art.find("objective"), q, z, {1, 1, 1}, 1.02f + .03f * w);
        framed(b, q, z, w);
        const bool open = c.me.credits >= kGoals[k].cost;
        b.label(HudArt::Medium, 13.5f, {q.x + 20, q.y + 71.5f}, upper(c.art.text(std::string("agent:") + kGoals[k].agent)) + " REWARDS", kCream, Brush::Left, .3f);
        const float u = b.label(HudArt::Medium, 9.7f, {q.x + 20, q.y + 100}, open ? "UNLOCKED WITH" : "UNLOCK WITH", kGold, Brush::Left, .1f);
        drawCredits(b, {q.x + 30 + u, q.y + 100}, 7, kGold);
        b.label(HudArt::Medium, 9.7f, {q.x + 40 + u, q.y + 100}, dotted(kGoals[k].cost), kGold, Brush::Left, .2f);
        const ImVec2 r{q.x + 262, q.y + 34};
        art.rect(r, {100, 100}, hex(0x0F1923, .97f));
        const HudColor grey = hex(0xA9ACAD);
        if (k == 0) {
            b.fill({{r.x + 15, r.y + 27}, {r.x + 84, r.y + 27}, {r.x + 76, r.y + 42}, {r.x + 84, r.y + 57}, {r.x + 15, r.y + 57}, {r.x + 23, r.y + 42}}, hex(0x7A7F81));
            art.rect({r.x + 31, r.y + 31}, {37, 34}, grey);
            b.picture("logo", {r.x + 33, r.y + 31}, {33, 33}, kDark);
        } else if (k == 1) {
            art.list()->AddRectFilled(b.at({r.x + 19, r.y + 27}), b.at({r.x + 82, r.y + 62}), grey.packed(), 5 * art.unit());
            b.fill({{r.x + 33, r.y + 60}, {r.x + 52, r.y + 60}, {r.x + 33, r.y + 73}}, grey);
            static constexpr float kBars[]{14, 20, 9, 24, 18, 14};
            for (int n = 0; n < 6; n++) art.rect({r.x + 32 + 7 * float(n), r.y + 44.5f - kBars[n] / 2}, {3, kBars[n]}, kDark);
        } else b.cut(c.art.find("face2:Sprinter") ? c.art.find("face2:Sprinter") : art.find("face:Sprinter"), {{{r.x + 2, r.y + 2}, {0, 0}}, {{r.x + 98, r.y + 2}, {1, 0}}, {{r.x + 98, r.y + 98}, {1, 1}}, {{r.x + 2, r.y + 98}, {0, 1}}}, .85f);
        framed(b, r, {100, 100}, w);
        if (!open) b.picture("icon:lock", {r.x + 65, r.y + 65}, {25, 25}, hex(0xB9BCBD));
        if (opens) c.agent = kGoals[k].agent, c.power = -1, c.go(Client::Agents, time);
    }
    clientCrumbs("PROGRESSION", {}, 0);
    clientFrame(0);
}

// Around the number of how much one played an agent.
void App::clientMastery(ImVec2 m, float r, int level, const HudColor& color, float points) {
    const Brush b{kit, kit.art, program.client->art};
    b.diamond(m, r * .84f, hex(0x0F1923, .45f));
    for (const ImVec2 d : {ImVec2{0, -1}, ImVec2{1, 0}, ImVec2{0, 1}, ImVec2{-1, 0}})
        for (const float k : {1.f, .86f}) {
            const ImVec2 tip{m.x + d.x * r * k, m.y + d.y * r * k};
            const float l = r * .3f;
            const auto end = [&](float s) { return ImVec2{tip.x - d.x * l + (d.x == 0 ? s * l : 0), tip.y - d.y * l + (d.y == 0 ? s * l : 0)}; };
            b.line({end(-1), tip, end(1)}, color.faded(k < 1 ? 1 : .45f), r * (k < 1 ? .12f : .05f));
        }
    b.label(HudArt::Medium, points, m, std::to_string(level), kCream, Brush::Middle, .2f);
}

void App::clientAgents() {
    Client& c = *program.client;
    const Brush b{kit, kit.art, c.art};
    HudArt& art = kit.art;
    std::vector<std::string> all = c.art.names("agent:");
    std::sort(all.begin(), all.end(), [&](const std::string& x, const std::string& y) { return c.art.text("agent:" + x) < c.art.text("agent:" + y); });
    if (all.empty()) return clientFrame(1);
    if (c.agent.empty() || c.art.text("agent:" + c.agent).empty()) c.agent = agentInUse;
    const std::string who = "agent:" + c.agent, name = upper(c.art.text(who)), role = c.art.text(who + ":role");
    const float wide = kit.width(), tall = kit.height(), right = wide - 1920, mid = (wide - 60) / 2, part = std::clamp(float(time - c.screenAt) / .4f, 0.f, 1.f), in = 1 - (1 - part) * (1 - part) * (1 - part);

    // its colors, from the left to the corner under the words
    const HudColor first = colorOf(c.art, who + ":color:2", 0x0F1923), last = colorOf(c.art, who + ":color:1", 0x26146C), letters = colorOf(c.art, who + ":color:name", 0x341E88), words = colorOf(c.art, who + ":color:text", 0xF487AF);
    art.rect({0, 0}, {wide, tall}, first);
    const HudColor none = last.faded(0);
    kit.skewed(wide * .18f, wide, 0, tall, 0, {none, last.faded(.85f), last, none});
    for (const float r : {420.f, 760.f, 1010.f}) b.ring({mid, 540}, r, hex(0xFFFFFF, .025f), 1.5f);
    // its name, again and again
    if (const HudImage* scroll = c.art.find("scroll:" + c.agent); scroll && scroll->h > 0) {
        const float w = 760, h = w * 1.16f, down = std::fmod(float(time) * 9, h);
        ImDrawList* l = art.list();
        l->PushClipRect({0, 50 * art.unit()}, {wide * art.unit(), tall * art.unit()}, true);
        for (float y = -h + down; y < tall; y += h) art.image(scroll, {mid - w / 2 - 2, y}, {w, h}, letters.faded(.55f * in));
        l->PopClipRect();
    }
    const HudImage* body = c.art.find("portrait:" + c.agent);
    float px = 0, py = 0, grows = 1.48f;
    std::istringstream(c.art.text(who + ":place")) >> px >> py >> grows;
    if (body && body->h > 0) {
        const float h = 992 * grows, w = h * body->w / body->h;
        art.image(body, {mid + 69 + px - w / 2 - 40 * (1 - in), 691 + py - h / 2}, {w, h}, {1, 1, 1, in});
    }

    // the list, with only those of a role when one is chosen
    b.across({0, 50}, {520, tall - 50}, hex(0x0F1923, .85f), hex(0x0F1923, 0));
    art.rect({49, 169}, {372, 52}, hex(0x1B252C, .95f));
    b.label(HudArt::Medium, 9.4f, {64, 195}, "SHOW UNOWNED", kCream, Brush::Left, .2f);
    static bool everybody = true;
    if (kit.zone("unowned", {340, 180}, {80, 30})) everybody = !everybody;
    const float on = kit.glide("unowned", everybody ? 1.f : 0.f, 16), kx = 367 + 22 * on;
    b.line({{358, 195}, {364.5f, 187.5f}, {391, 187.5f}, {397.5f, 195}, {391, 202.5f}, {364.5f, 202.5f}}, kCream, 1.5f, true);
    b.diamond({kx, 195}, 5.5f, HudColor{std::lerp(hex(0x6B7780).r, kGreen.r, on), std::lerp(hex(0x6B7780).g, kGreen.g, on), std::lerp(hex(0x6B7780).b, kGreen.b, on), 1});
    static constexpr const char* kRoles[]{"", "Initiator", "Sentinel", "Duelist", "Controller"};
    for (int k = 0; k < 5; k++) {
        const ImVec2 at{50 + 77.6f * float(k), 233};
        ImGui::PushID(k);
        if (kit.zone("role", at, {60, 60}, nullptr, HudArt::AgentHover, HudArt::MenuClick)) c.role = kRoles[k];
        ImGui::PopID();
        const bool is = c.role == kRoles[k];
        art.rect(at, {60, 60}, is ? hex(0x0A0F14, .9f) : hex(0x252B31, .95f));
        framed(b, at, {60, 60}, is ? 1.f : 0);
        if (is) for (const float e : {0.f, 1.f}) kit.border({at.x + e, at.y + e}, {60 - 2 * e, 60 - 2 * e}, kCream);
        b.picture(k ? std::string("role:") + kRoles[k] : "role:all", {at.x + 14, at.y + 14}, {32, 32}, hex(0xFFFFFF, .9f + .1f * kit.warm()));
    }
    const auto isRead = [&](const std::string& a) { return std::any_of(agents.begin(), agents.end(), [&](const Agent& q) { return q.file == a; }); };
    kit.beginArea("agents", {49, 309}, {392, tall - 453});
    int n = 0;
    for (const std::string& a : all) {
        if (!c.role.empty() && c.art.text("agent:" + a + ":role") != c.role) continue;
        const bool owned = isRead(a);
        if (!everybody && !owned) continue;
        const ImVec2 at{49 + 95 * float(n % 4), kit.areaTop() + 95 * float(n / 4)};
        n++;
        if (!kit.shows(at.y, 87)) continue;
        ImGui::PushID(a.c_str());
        const bool chosen = kit.zone("agent", at, {87, 87}, nullptr, HudArt::AgentHover, HudArt::AgentChoose);
        ImGui::PopID();
        const float w = kit.warm();
        const bool is = a == c.agent;
        const int level = c.me.mastery(a);
        art.rect(at, {87, 87}, hex(0x1D262D));
        const HudColor top = level >= 5 ? colorOf(c.art, "agent:" + a + ":color:3", 0x35404A) : hex(0x23292F), low = level >= 5 ? colorOf(c.art, "agent:" + a + ":color:5", 0x4A545C) : hex(0x3D444A);
        b.shade({at.x + 4, at.y + 4}, {79, 79}, top, low);
        art.image(art.find("face:" + a), {at.x + 4, at.y + 4}, {79, 79}, owned ? HudColor{} : hex(0x8D8D8D));
        if (!owned) b.picture("icon:lock", {at.x + 12, at.y + 53}, {23, 23}, hex(0xC9C6C0));
        else if (level > 0) {
            const HudColor tint = level >= 5 ? colorOf(c.art, "agent:" + a + ":color:text", 0x8FD3E8) : hex(0x6C7073);
            b.fill({{at.x + 49, at.y + 81}, {at.x + 63, at.y + 69}, {at.x + 83, at.y + 69}, {at.x + 83, at.y + 83}, {at.x + 4, at.y + 83}, {at.x + 4, at.y + 81}}, tint);
            char number[8];
            std::snprintf(number, sizeof number, "%02d", std::min(level, 99));
            b.label(HudArt::Medium, 9.8f, {at.x + 72.5f, at.y + 76}, number, level >= 5 ? kDark : kCream, Brush::Middle, .5f);
        }
        kit.border(at, {87, 87}, is ? kCream : hex(0x5B676E, .7f + .3f * w));
        if (is || w > .3f) kit.border({at.x + 1, at.y + 1}, {85, 85}, hex(0xECE8E1, is ? 1.f : w));
        if (a == agentInUse) b.diamond({at.x + 78, at.y + 10}, 4, kGreen);
        if (!chosen || is) continue;
        c.agent = a;
        c.power = -1;
        c.screenAt = time;
    }
    kit.endArea(95 * float((n + 3) / 4));

    // who it is
    const float x = right + 1397;
    const int level = c.me.mastery(c.agent);
    clientMastery({x + 35, 212}, 35, level, words, 13.5f);
    b.label(HudArt::Title, 45, {x + 85, 212}, name, words);
    b.shade({x - 24, 140}, {1, 124}, hex(0xFFFFFF, 0), hex(0xFFFFFF, .2f));
    b.shade({x - 24, 264}, {1, 560}, hex(0xFFFFFF, .25f), hex(0xFFFFFF, 0));
    b.line({{x - 23, 208}, {x - 23, 254}, {x - 13, 264}, {x - 23, 274}, {x - 23, 320}}, hex(0xFFFFFF), 2.5f);
    b.diamond({x - 32, 264}, 6.5f, hex(0xFFFFFF));
    art.rect({x - 12, 263.5f}, {436, 1.2f}, hex(0xFFFFFF, .3f));
    art.rect({x + 412, 263}, {12, 2}, hex(0xFFFFFF, .5f));
    const auto& keys = settings.keys.t;
    for (int k = -1; k < 4; k++) {
        const float left = x + 86.3f * float(k + 1);
        ImGui::PushID(k);
        const bool chosen = kit.zone("power", {left, 285}, {79, 101}, nullptr, HudArt::MenuHover, HudArt::MenuClick);
        ImGui::PopID();
        const bool open = c.power == k;
        const float w = kit.warm();
        if (open) {
            b.shade({left, 285}, {79, 69}, hex(0xFFFFFF, .42f), hex(0xFFFFFF, .16f));
            art.rect({left, 285}, {79, 2.5f}, kCream);
        }
        art.rect({left, 354}, {79, 32}, hex(0xFFFFFF, open ? .24f : .13f + .1f * w));
        const int key = k < 0 ? 0 : keys[size_t(ActAbilityC + k)][0];
        b.label(HudArt::Bold, 11.5f, {left + 39.5f, 370}, k < 0 ? "INFO" : key ? upper(keyName(key)) : "-", hex(0xFFFFFF), Brush::Middle, .2f);
        kit.fit(c.art.find(k < 0 ? "role:" + role : "power:" + c.agent + ":" + std::to_string(k)), {left + 16.5f, 297}, {46, 46}, hex(0xFFFFFF, open ? 1.f : .6f + .4f * w));
        if (chosen) c.power = k;
    }
    b.across({x, 401}, {212, 1}, hex(0xFFFFFF, 0), hex(0xFFFFFF, .6f));
    b.across({x + 212, 401}, {212, 1}, hex(0xFFFFFF, .6f), hex(0xFFFFFF, 0));
    float y = 435;
    constexpr float kColumn = 426;
    const auto section = [&](const std::string& title, const std::string& text, const HudColor& color, const char* icon = nullptr) {
        const float w = b.label(HudArt::Bold, 11.5f, {x, y}, title, hex(0xFFFFFF), Brush::Left, .1f);
        if (icon) b.picture(icon, {x + 6 + w, y - 12}, {24, 24});
        y += 49 + drawWords(b, {x, y + 19}, kColumn, text, 11.2f, 18.2f, color);
    };
    if (c.power < 0) {
        if (const std::string& passive = c.art.text(who + ":passive"); !passive.empty())
            section("PASSIVE: " + upper(passive), c.art.text(who + ":passive:about"), hex(0xFFFFFF, .92f), ("power:" + c.agent + ":passive").c_str());
        section("AGENT BIO", c.art.text(who + ":about"), words.faded(.88f));
        section(upper(role), c.art.text(who + ":does"), hex(0xFFFFFF, .88f));
    } else {
        const std::string power = who + ":" + std::to_string(c.power);
        section(upper(c.art.text(power)), c.art.text(power + ":about"), hex(0xFFFFFF, .92f));
        if (c.agent != "Wushu") kit.paragraph(HudArt::Regular, 9.8f, {x, y}, kColumn, "In this version only Jett can use her abilities in a match.", hex(0xFFFFFF, .5f));
    }

    const bool isMine = c.agent == agentInUse, can = isRead(c.agent);
    if (heroButton(b, "activate", {right + 1499, 824}, {220, 52}, isMine || !can ? hex(0x5B676E) : kCream, can && !isMine)) useHands(c.agent);
    b.label(HudArt::Medium, 14, {right + 1609, 850.5f}, isMine ? "ACTIVE" : can ? "ACTIVATE" : "STILL READING", isMine || !can ? hex(0xECE8E1, .7f) : kDark, Brush::Middle);
    const bool gear = kit.zone("gear", {right + 1499, 886}, {220, 51}, nullptr, HudArt::MenuHover, HudArt::MenuClick);
    art.rect({right + 1499, 886}, {220, 51}, hex(0x0F2A33, .85f));
    if (const float w = kit.warm(); w > .01f) art.rect({right + 1499, 886}, {220, 51}, hex(0xFFFFFF, .12f * w));
    framed(b, {right + 1499, 886}, {220, 51}, kit.warm());
    b.label(HudArt::Medium, 14, {right + 1609, 912}, "VIEW GEAR", kCream, Brush::Middle);
    if (gear) {
        page = CollectionPage;
        shelf = {"", "", true, false, c.agent};
    }
    clientCrumbs("AGENTS", {}, 0);
    clientFrame(1);
}

// Every skin is free here: the store only says which ones to look at today, with what they cost in the game.
void App::clientStore() {
    Client& c = *program.client;
    const Brush b{kit, kit.art, c.art};
    HudArt& art = kit.art;
    veil(b);
    const float dx = (kit.width() - 1920) / 2;
    const std::vector<std::string> bundles = c.art.names("bundle:");
    const long now = long(std::time(nullptr)), day = now / 86400, stays = 86400 - now % 86400;
    static constexpr long kPrices[]{875, 1275, 1775, 2175, 2475};
    const auto lookAt = [&](const std::string& weaponName, const std::string& color) {
        page = CollectionPage;
        shelf = {weaponName, color, false, false, ""};
        filter[0] = 0;
    };
    if (!bundles.empty()) {
        static size_t shown = 0;  // from the one of today
        const std::string bundle = test.on ? "Hypebeast3" : bundles[(size_t(day) + shown) % bundles.size()];
        const std::string& title = c.art.text("bundle:" + bundle);
        // the first weapon of the collection says how rare it is
        std::string gun, color;
        for (const char* g : {"Vandal", "Phantom", "Operator", "Sheriff", "Spectre", "Ghost", "Judge", "Knife"}) {
            const auto& list = skinsOf(g);
            const auto s = std::find_if(list.begin(), list.end(), [&](const Skin& q) { return q.name.starts_with(title); });
            if (s == list.end()) continue;
            gun = g;
            color = s->color;
            break;
        }
        const long price = 4 * kPrices[gun.empty() ? 2 : tierOf(c.art, color)];
        const ImVec2 at{dx + 78, 130}, size{1703, 534};
        const bool buys = heroButton(b, "bundle price", {at.x + 1278, at.y + 348}, {289, 70}, kCream), other = heroButton(b, "bundle next", {at.x + 1583, at.y + 348}, {70, 70}, kCream);
        const bool opens = kit.zone("bundle", at, size, nullptr, HudArt::GunHover, HudArt::GunSelect);
        const float w = kit.warm();
        art.cover(c.art.find("bundle:" + bundle), at, size, {}, 1.005f + .015f * w);
        b.across(at, {520, size.y}, hex(0x0B0F14, .62f), hex(0x0B0F14, 0));
        b.shade({at.x, at.y + 334}, {size.x, 200}, hex(0x0B0F14, 0), hex(0x0B0F14, .6f));
        kit.border(at, size, hex(0xB9C0C4, .8f));
        kit.border({at.x + 1, at.y + 1}, {size.x - 2, size.y - 2}, hex(0xB9C0C4, .6f));
        float q = b.label(HudArt::Medium, 10.7f, {at.x + 31, at.y + 37.5f}, "FEATURED", kCream, Brush::Left, .1f);
        art.rect({at.x + 39 + q, at.y + 31}, {1, 13}, hex(0xECE8E1, .6f));
        b.label(HudArt::Medium, 10.7f, {at.x + 48 + q, at.y + 37.5f}, clockOf(stays), kGold, Brush::Left, .1f);
        b.label(HudArt::Title, 57, {at.x + 31, at.y + 95}, upper(title), kCream);
        q = b.label(HudArt::Bold, 10.8f, {at.x + 31, at.y + 156}, "COLLECTION", kCream);
        drawPoints(b, {at.x + 58 + q, at.y + 156}, 10.5f, kCream);
        b.label(HudArt::Medium, 11.5f, {at.x + 75 + q, at.y + 156}, dotted(price), kCream, Brush::Left, .2f);
        // over the picture: they were asked first
        const auto key = [&](ImVec2 p, ImVec2 z) {
            kit.border(p, z, hex(0xECE8E1, .9f));
            art.rect({p.x + 6, p.y + 6}, {z.x - 12, z.y - 12}, kCream);
        };
        key({at.x + 1278, at.y + 348}, {289, 70});
        drawPoints(b, {at.x + 1390, at.y + 383}, 10, kDark);
        b.label(HudArt::Bold, 13.5f, {at.x + 1407, at.y + 383}, dotted(price), kDark, Brush::Left, .2f);
        key({at.x + 1583, at.y + 348}, {70, 70});
        const ImVec2 m{at.x + 1618, at.y + 383};
        b.line({{m.x - 6, m.y - 11}, {m.x + 6, m.y}, {m.x - 6, m.y + 11}}, kDark, 4);
        if (other) shown++;
        else if ((buys || opens) && !gun.empty()) lookAt(gun, color);
    }

    // four of the day
    const float m = dx + 930;
    const float names = b.label(HudArt::Bold, 11.5f, {m - 7, 702}, "DAILY OFFERS", kCream, Brush::Right);
    art.rect({m + 6, 692}, {1, 20}, hex(0xECE8E1, .4f));
    const float clock = b.label(HudArt::Bold, 14.5f, {m + 19, 702}, clockOf(stays), kGold, Brush::Left, 1.6f);
    art.rect({dx + 188, 701.5f}, {m - 7 - names - 16 - dx - 188, 1}, hex(0xECE8E1, .4f));
    art.rect({m + 35 + clock, 701.5f}, {dx + 1675 - m - 35 - clock, 1}, hex(0xECE8E1, .4f));
    for (const float x : {160.f, 1691.f}) art.rect({dx + x, 700}, {12, 4}, hex(0xECE8E1, .5f));
    std::mt19937 dice{unsigned(day)};
    static constexpr std::array<const char*, 12> kGuns{"Vandal", "Phantom", "Operator", "Sheriff", "Ghost", "Spectre", "Classic", "Guardian", "Marshal", "Judge", "Odin", "Knife"};
    size_t gun = dice() % kGuns.size();
    for (int k = 0; k < 4; k++, gun = (gun + 1 + dice() % 3) % kGuns.size()) {
        const ImVec2 p{dx + 160 + 390 * float(k), 730}, s{373, 197};
        const std::string name = kGuns[gun];
        const auto& list = skinsOf(name);
        const size_t pick = list.empty() ? 0 : dice() % list.size();
        ImGui::PushID(k);
        const bool chosen = kit.zone("offer", p, s, nullptr, HudArt::GunHover, HudArt::GunSelect);
        ImGui::PopID();
        const float w = kit.warm();
        const int tier = list.empty() ? 0 : tierOf(c.art, list[pick].color);
        const bool worn = !list.empty() && skinInUse[name] == list[pick].color;
        art.rect(p, s, hex(0x0D1216));
        b.shade(p, {s.x, 150}, hex(kTiers[tier], .02f + .05f * w), hex(kTiers[tier], (worn ? .14f : .32f) + .14f * w));
        // the sign of how rare it is, huge
        const HudColor sign = hex(0x000000, .2f);
        b.fill({{p.x + 75, p.y + 9}, {p.x + 100, p.y + 9}, {p.x + 115, p.y + 22}, {p.x + 152, p.y + 150}, {p.x + 117, p.y + 150}}, sign);
        b.fill({{p.x + 124, p.y + 9}, {p.x + 150, p.y + 9}, {p.x + 166, p.y + 22}, {p.x + 204, p.y + 150}, {p.x + 168, p.y + 150}}, sign);
        b.fill({{p.x + 2, p.y + 45}, {p.x + 76, p.y + 45}, {p.x + 88, p.y + 95}, {p.x + 2, p.y + 95}}, sign);
        if (!list.empty()) {
            const Skin& q = list[pick];
            const float light = worn ? .45f : 1;
            kit.fit(pictures.of(name, q.color), {p.x + 40 - 8 * w, p.y + 22 - 3 * w}, {s.x - 80 + 16 * w, 106 + 6 * w}, {light, light, light});
            art.rect({p.x, p.y + 150}, {s.x, 47}, hex(0x080808, .95f));
            std::string price = dotted(name == kKnife ? 2 * kPrices[tier] : kPrices[tier]);
            if (worn) b.label(HudArt::Bold, 12, {p.x + s.x - 9, p.y + 173.5f}, "Owned", hex(0x8B8E8F), Brush::Right);
            else {
                const float u = b.label(HudArt::Medium, 11.5f, {p.x + s.x - 18, p.y + 173.5f}, price, kCream, Brush::Right, .2f);
                drawPoints(b, {p.x + s.x - 35 - u, p.y + 174}, 9.5f, kCream);
            }
            b.label(HudArt::Medium, 11.3f, {p.x + 22, p.y + 174.5f}, kit.shortened(HudArt::Medium, 11.3f, upper(q.name.substr(0, q.name.find(" (Variant"))), 235), worn ? hex(0x7A7D7E) : kCream, Brush::Left, .1f);
            if (chosen) lookAt(name, q.color);
        }
        framed(b, p, s, w);
    }

    static constexpr const char* kMore[]{"BATTLEPASS", "AGENTS", "ACCESSORIES"};
    for (int k = 0; k < 3; k++) {
        const ImVec2 p{dx + 472 + 312 * float(k), 943}, s{295, 47};
        const bool pressed = kit.zone(kMore[k], p, s, nullptr, HudArt::GunHover, HudArt::GunSelect);
        const float w = kit.warm();
        art.rect(p, s, hex(0x0F2C41, .95f));
        ImDrawList* l = art.list();
        l->PushClipRect(b.at({p.x + 2, p.y + 2}), b.at({p.x + s.x - 2, p.y + s.y - 2}), true);
        const HudColor dim = hex(0x6FA8C9, .3f);
        if (k == 0) {
            art.tilted(art.find("gun:Knife"), {p.x + 42, p.y + 24}, {90, 45}, -.6f, dim);
            b.picture("nav:battlepass", {p.x + 246, p.y + 2}, {42, 42}, dim);
        } else if (k == 1) {
            static constexpr const char* kWho[]{"Sarge", "Rift", "Wraith", "Vampire"};
            for (int n = 0; n < 4; n++) art.image(art.find(std::string("face:") + kWho[n]), {p.x + (n < 2 ? 2 + 58 * float(n) : 172 + 58 * float(n - 2)), p.y - 6}, {62, 62}, hex(0x7FB4D1, .42f));
        } else {
            b.picture("spray:" + c.me.sprays[0], {p.x + 6, p.y}, {50, 50}, hex(0x7FB4D1, .42f));
            b.picture("card:" + c.me.card + ":W", {p.x + 224, p.y + 2}, {110, 43}, hex(0x7FB4D1, .42f));
        }
        l->PopClipRect();
        if (w > .01f) art.rect(p, s, hex(0xECE8E1, .12f * w));
        framed(b, p, s, w);
        b.label(HudArt::Medium, 11.8f, {p.x + s.x / 2, p.y + 24}, kMore[k], kCream, Brush::Middle, .1f);
        if (!pressed) continue;
        if (k == 2) page = CollectionPage, shelf = {};
        else c.go(k ? Client::Agents : Client::Progression, time);
    }
    clientCrumbs("STORE", {}, 0);
    clientFrame(5);
}

// The drills, by site: the one chosen waits in the lobby. The places that are not a drill open at once.
void App::clientCustom() {
    Client& c = *program.client;
    const Brush b{kit, kit.art, c.art};
    HudArt& art = kit.art;
    veil(b);
    art.rect({0, 0}, {kit.width(), kit.height()}, hex(0x0B1622, .5f));
    mapsPage();
    constexpr float kLeft = 76, kWide = 372;
    const bool any = c.me.drill.empty();
    if (kit.button(any ? "RANDOM DRILL: ON" : "RANDOM DRILL", {kLeft, 624}, {kWide, 46}, any ? MenuKit::Look::Main : MenuKit::Look::Plain)) chooseDrill({});
    if (placeCard(L"Rhythm", {kLeft, 692}, {kWide, 120}, "RHYTHM", "")) go(L"Rhythm");
    if (placeCard(L"Skins", {kLeft, 832}, {kWide, 120}, "SKINS RANGE", "")) go(L"Skins");
    clientCrumbs("CUSTOM GAME", {}, 0);
    clientBar(-1);
}
