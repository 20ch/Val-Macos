// Between the lobby and the match: the picture of the map that was found, and then the choice of the agent, who arrives in front of the camera.
#include "app/app.h"
#include "app/menu/client/client_parts.h"
#include <algorithm>
#include <cmath>
#include <imgui_internal.h>

namespace {
    constexpr double kChooses = 78;  // seconds to choose, as the game gives them
    const HudColor kCream = hex(0xECE8E1), kGreen = hex(0x1FF0B4);

    HudColor tone(const ClientArt& art, const std::string& name, unsigned otherwise, float alpha = 1) {
        const std::string& t = art.text(name);
        return hex(t.empty() ? otherwise : unsigned(std::strtoul(t.c_str(), nullptr, 16)), alpha);
    }

    float eased(float t) {
        t = std::clamp(t, 0.f, 1.f);
        return 1 - (1 - t) * (1 - t) * (1 - t);
    }
}

bool App::choosesAgent() const { return hasClient() && isCurrent(dataFolder / L"Select.map", kMapVersion) && isReadSelect(); }

bool App::isReadSelect() const {
    std::error_code e;
    return std::filesystem::exists(dataFolder / L"select" / (agentInUse + ".select"), e);
}

// The map that was found, full screen, while the place of the agents opens. done: how much of it is ready.
void App::clientPlace(float done, float alpha) {
    Client& c = *program.client;
    const Brush b{kit, kit.art, c.art};
    HudArt& art = kit.art;
    const Client::Going going = c.going.value_or(Client::Going{});
    const std::string map = textOf(going.map);
    const float wide = art.width(), tall = art.height(), m = wide / 2, age = float(now() - c.openedAt), in = eased(age / .45f);
    const auto color = [&](unsigned rgb, float a = 1) { return hex(rgb, a * alpha); };
    art.rect({0, 0}, {wide, tall}, color(0x05090D));
    const HudImage* picture = art.find("loading:" + map);
    constexpr float lit = .62f;
    art.cover(picture ? picture : art.find("mode:" + map), {0, 0}, {wide, tall}, {.78f * lit, .95f * lit, 1.04f * lit, alpha}, 1.02f + .05f * std::min(age / 8, 1.f) + .05f * (1 - in));
    b.across({0, 0}, {wide * .3f, tall}, color(0x061420, .55f), color(0x061420, 0));
    b.across({wide * .7f, 0}, {wide * .3f, tall}, color(0x061420, 0), color(0x061420, .45f));
    // the large diamonds, which open from the middle
    for (const float r : {392.f, 424.f, 470.f}) {
        const float now_ = r * (1.5f - .5f * in);
        b.diamond({m, 540}, now_, color(0x9FC2D6, .30f * in), 1.5f);
    }
    b.fill({{m, 540 - 424 * in}, {m + 424 * in, 540}, {m, 540 + 424 * in}, {m - 424 * in, 540}}, color(0x10405A, .16f));
    for (const float s : {-1.f, 1.f}) b.diamond({m, 540 + s * 372 * in}, 8, color(0xE8F4FA, in));
    // the band of the numbers and the mode
    const float band = eased((age - .35f) / .35f);
    if (band > 0) {
        art.rect({m - m * band, 474}, {2 * m * band, 130}, color(0x33505F, .42f));
        b.label(HudArt::Medium, 12.5f, {100, 540}, c.art.text("coordinates:" + map), color(0xECE8E1, .75f * band), Brush::Left, 5.2f);
        const float right = wide - 384;
        b.picture(std::string("mode:") + c.mode().id, {right, 518}, {44, 44}, color(0xFFFFFF, .85f * band));
        b.label(HudArt::Medium, 13, {right + 66, 540}, going.mode, color(0xECE8E1, .8f * band), Brush::Left, 5);
    }
    b.label(HudArt::Title, 128 * (1.14f - .14f * in), {m, 536}, mapTitle(going.map), color(0xFFFFFF, std::min(1.f, age / .12f)), Brush::Middle, .5f);
    b.picture("logo", {wide - 84, 60}, {40, 40}, color(0xFFFFFF, .8f));
    b.label(HudArt::Medium, 16, {96, 984}, "LOADING", color(0xFFFFFF, .9f), Brush::Left, 4.4f);
    // a light that runs along a line under the word
    const float run = std::fmod(age * .9f, 1.f);
    art.rect({96, 1008}, {148, 2}, color(0xFFFFFF, .18f));
    b.across({96 + 148 * std::max(0.f, run - .3f), 1007}, {148 * (run - std::max(0.f, run - .3f)), 4}, color(0x35E8C6, 0), color(0x35E8C6, .95f));
    (void)done;
    if (age < .25f) art.rect({0, 0}, {wide, tall}, hex(0x000000, 1 - std::clamp((age - .03f) / .2f, 0.f, 1.f)));
    drawBurst(b, {m + 8, 500}, wide, age);
    // it goes to black before the agents come
    if (c.leavesPlace > 0) art.rect({0, 0}, {wide, tall}, hex(0x000000, eased(float(now() - c.leavesPlace) / .3f)));
}

// Once, when the place is open.
void App::openSelect() {
    stage = std::make_unique<AgentStage>();
    stage->init(renderer, dataFolder / L"select");
    chosen = {};
    chosen.since = time;
    // VAL_CLIENT: the agent a test looks at, and + when it is already locked
    if (std::string who = test.client; test.on && hasClient()) {
        Client& c = *program.client;
        if (!c.going) c.going = Client::Going{L"Infinity", "", "DEATHMATCH", "", false, 0};
        c.me.name = "Player", c.me.steps = 10, c.me.mode = 1;
        const bool locks = who.ends_with('+');
        if (locks) who.pop_back();
        if (stage->has(who)) chosen.agent = who, chosen.at = time, stage->show(who, time);
        if (locks) chosen.lockedAt = time;
    }
}

void App::stepSelect() {
    if (!stage) return;
    stage->update(time, program.menuSound);
    // VAL_CLIENT=cycle: another agent each second and a half, as who cannot make up their mind
    if (test.on && test.client == "cycle")
        if (const size_t k = size_t((time - chosen.since) / 1.5); !agents.empty() && chosen.agent != agents[k % agents.size()].file)
            chosen.agent = agents[k % agents.size()].file, chosen.at = time, stage->show(chosen.agent, time);
    if (program.next || !hasClient()) return;
    const Client& c = *program.client;
    const double age = time - chosen.since, left = kChooses - age;
    // the last seconds are heard
    if (chosen.lockedAt < 0 && left <= 10 && left > 0 && int(left) != chosen.ticked) {
        chosen.ticked = int(left);
        sayClient(ClientArt::StartPressed);
    }
    if (chosen.lockedAt < 0 && left <= 0) {
        if (chosen.agent.empty()) chosen.agent = agentInUse, stage->show(chosen.agent, time);
        lockAgent();
    }
    // its arrival is seen for a while, and the others are ready meanwhile
    constexpr double kSeen = 7;
    if (chosen.lockedAt >= 0 && !handsLoad.valid() && time - chosen.lockedAt > kSeen && c.going) {
        program.client->intro = !c.isMatch() || c.isSpikeMatch();
        go(c.going->map, c.going->drill);
    }
}

void App::lockAgent() {
    if (chosen.lockedAt >= 0 || chosen.agent.empty()) return;
    chosen.lockedAt = time;
    say(HudArt::AgentChoose);
    if (chosen.agent != agentInUse) useHands(chosen.agent);
}

Camera App::selectCamera() const {
    if (const auto seen = stage ? stage->camera(time) : std::nullopt) return *seen;
    Camera c;
    c.eye = level.start.pos;
    c.yaw = level.startYaw;
    c.fovH = 54;
    return c;
}

void App::clientSelect() {
    Client& c = *program.client;
    const Brush b{kit, kit.art, c.art};
    HudArt& art = kit.art;
    const float wide = kit.width(), m = kit.center(), age = float(time - chosen.since), in = eased((age - .1f) / .5f);
    const bool locked = chosen.lockedAt >= 0;
    const Client::Going going = c.going.value_or(Client::Going{});
    const int left = std::max(0, int(std::ceil(kChooses - age)));
    const auto isRead = [&](const std::string& a) { return std::any_of(agents.begin(), agents.end(), [&](const Agent& q) { return q.file == a; }); };
    if (locked) {
        // a wave of light when it is locked
        const float since = float(time - chosen.lockedAt);
        if (since < .5f) art.rect({0, 0}, {wide, kit.height()}, hex(0xFFFFFF, .35f * (1 - since / .5f)));
    }

    // what is left to do today, as in the lobby
    b.diamond({101, 70}, 18, hex(0x0B1219, .95f * in));
    b.diamond({101, 70}, 20, hex(0xFFFFFF, .35f * in), 2);
    for (int k = 0; k < Profile::kCheckpoints; k++)
        if (k < c.me.steps / Profile::kSteps) {
            const float a = 1.5707963f * float(k) - 1.5707963f, e = a + 1.5707963f;
            b.line({{101 + 20 * std::cos(a), 70 + 20 * std::sin(a)}, {101 + 20 * std::cos(e), 70 + 20 * std::sin(e)}}, kGreen.faded(in), 2.5f);
        }
    b.label(HudArt::Title, 15, {101, 70}, std::to_string(std::min(c.me.steps / Profile::kSteps + 1, Profile::kCheckpoints)), kCream.faded(in), Brush::Middle);
    for (int k = 0; k < Profile::kCounts; k++) art.rect({149, 59 + 10 * float(k)}, {65, 3}, (c.me.paid[size_t(k)] ? kGreen : kCream).faded(in));

    // where it is
    const float slide = -30 * (1 - in);
    {
        const ImVec2 at{39 + slide, 120}, size{388, 80};
        const std::string map = textOf(going.map);
        const HudImage* place = art.find("mode:" + map);
        art.cover(place ? place : art.find("loading:" + map), at, size, {.62f, .68f, .72f, in});
        b.across(at, {size.x * .72f, size.y}, hex(0x10181F, .92f * in), hex(0x10181F, 0));
        kit.border(at, size, hex(0xECE8E1, .35f * in));
        b.picture(std::string("mode:") + c.mode().id, {at.x + 18, at.y + 16}, {48, 48}, hex(0xFFFFFF, in));
        b.label(HudArt::Title, 29, {at.x + 80, at.y + 32}, mapTitle(going.map), kCream.faded(in), Brush::Left);
        b.label(HudArt::Medium, 10, {at.x + 80, at.y + 61}, upper(going.mode), hex(0xECE8E1, .85f * in), Brush::Left, .4f);
    }

    // who can be chosen
    static constexpr const char* kRoles[]{"", "Initiator", "Duelist", "Sentinel", "Controller"};
    for (int k = 0; k < 5; k++) {
        const ImVec2 at{40 + slide + 79.5f * float(k), 220};
        ImGui::PushID(k);
        if (kit.zone("role", at, {68, 68}, nullptr, HudArt::AgentHover, HudArt::MenuClick)) c.role = kRoles[k];
        ImGui::PopID();
        const bool is = c.role == kRoles[k];
        const float w = kit.warm();
        b.glass(at, {68, 68}, hex(0x2C5C74, (.55f + .2f * w) * in));
        kit.border(at, {68, 68}, hex(0xECE8E1, (is ? 1.f : .28f + .4f * w) * in));
        if (is) kit.border({at.x + 1, at.y + 1}, {66, 66}, kCream.faded(in));
        b.picture(k ? std::string("role:") + kRoles[k] : "role:all", {at.x + 17, at.y + 17}, {34, 34}, hex(0xFFFFFF, in));
    }
    std::vector<std::string> all = c.art.names("agent:");
    std::sort(all.begin(), all.end(), [&](const std::string& x, const std::string& y) { return c.art.text("agent:" + x) < c.art.text("agent:" + y); });
    constexpr float kPitch = 99.4f, kSide = 90;
    kit.beginArea("choices", {39, 308}, {410, 596});
    int n = 0;
    for (const std::string& a : all) {
        if (!c.role.empty() && c.art.text("agent:" + a + ":role") != c.role) continue;
        const ImVec2 at{39 + slide + kPitch * float(n % 4), kit.areaTop() + kPitch * float(n / 4)};
        n++;
        if (!kit.shows(at.y, kSide)) continue;
        const bool can = isRead(a) && stage && stage->has(a), is = a == chosen.agent;
        ImGui::PushID(a.c_str());
        const bool pressed = kit.zone("choice", at, {kSide, kSide}, nullptr, HudArt::AgentHover, HudArt::MenuClick) && can && !locked;
        const bool twice = can && !locked && is && ImGui::IsItemHovered() && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left);
        ImGui::PopID();
        const float w = locked ? 0 : kit.warm();
        const int level = c.me.mastery(a);
        const float dim = locked && !is ? .45f : can ? 1.f : .4f;
        const HudColor top = level >= 5 ? tone(c.art, "agent:" + a + ":color:3", 0x35404A) : hex(0x2A2F35), low = level >= 5 ? tone(c.art, "agent:" + a + ":color:5", 0x4A545C) : hex(0x6D767C);
        b.shade(at, {kSide, kSide}, top.faded(.95f * in), low.faded(.95f * in));
        art.image(art.find("face:" + a), {at.x + 2, at.y + 2}, {kSide - 4, kSide - 4}, {dim, dim, dim, in});
        if (locked && !is) art.rect(at, {kSide, kSide}, hex(0x11222C, .5f * in));
        if (!can) b.picture("icon:lock", {at.x + 10, at.y + 60}, {20, 20}, hex(0xECE8E1, .8f * in));
        else if (level > 0) {
            const HudColor tint = level >= 5 ? tone(c.art, "agent:" + a + ":color:text", 0x8FD3E8) : hex(0x6C7073);
            b.fill({{at.x + 54, at.y + 88}, {at.x + 66, at.y + 72}, {at.x + 88, at.y + 72}, {at.x + 88, at.y + 88}}, tint.faded(in * dim));
            char number[8];
            std::snprintf(number, sizeof number, "%02d", std::min(level, 99));
            b.label(HudArt::Medium, 10, {at.x + 76, at.y + 80}, number, (level >= 5 ? hex(0x0F1923) : kCream).faded(in * dim), Brush::Middle, .4f);
        }
        const HudColor edge = locked && is ? hex(0xF0CB74) : is ? kGreen : hex(0x0E161C);
        for (const float e : {0.f, 1.f}) kit.border({at.x + e, at.y + e}, {kSide - 2 * e, kSide - 2 * e}, edge.faded((is ? 1.f : .8f) * in));
        if (w > .01f && !is) kit.border(at, {kSide, kSide}, hex(0xECE8E1, w * in));
        if (is) b.fill({{at.x, at.y}, {at.x + 20, at.y}, {at.x, at.y + 20}}, edge.faded(in));
        if (pressed && !is) {
            chosen.agent = a;
            chosen.at = time;
            c.power = -1;
            stage->show(a, time);
        } else if (twice) lockAgent();
    }
    kit.endArea(kPitch * float((n + 3) / 4) - (kPitch - kSide));
    art.rect({39 + slide, 906}, {388, 1.5f}, hex(0xFFFFFF, .3f * in));

    // who it is
    if (!chosen.agent.empty()) {
        const std::string who = "agent:" + chosen.agent, role = c.art.text(who + ":role");
        const float comes = eased(float(time - chosen.at) / .35f), x = wide - 440 + 24 * (1 - comes);
        const HudColor words = hex(0xF2E3A2, comes);
        const int level = c.me.mastery(chosen.agent);
        clientMastery({x - 50, 164}, 32, level, words, 13);
        b.label(HudArt::Medium, 11, {x, 130}, upper(role), hex(0xFFFFFF, comes), Brush::Left, .3f);
        b.label(HudArt::Title, 44, {x, 169}, upper(c.art.text(who)), words, Brush::Left);
        const auto& keys = settings.keys.t;
        for (int k = -1; k < 4; k++) {
            const float at = x + 81.5f * float(k + 1);
            ImGui::PushID(k);
            const bool opens = kit.zone("power", {at, 234}, {75, 102}, nullptr, HudArt::MenuHover, HudArt::MenuClick);
            ImGui::PopID();
            const bool open = c.power == k;
            const float w = kit.warm();
            if (open) {
                b.shade({at, 234}, {75, 70}, hex(0xFFFFFF, .5f * comes), hex(0xFFFFFF, .2f * comes));
                art.rect({at, 234}, {75, 2.5f}, kCream.faded(comes));
            }
            art.rect({at, 304}, {75, 32}, hex(0xFFFFFF, (open ? .3f : .14f + .1f * w) * comes));
            const int key = k < 0 ? 0 : keys[size_t(ActAbilityC + k)][0];
            b.label(HudArt::Bold, 11.5f, {at + 37.5f, 320}, k < 0 ? "INFO" : key ? upper(keyName(key)) : "-", hex(0xFFFFFF, comes), Brush::Middle, .2f);
            kit.fit(c.art.find(k < 0 ? "role:" + role : "power:" + chosen.agent + ":" + std::to_string(k)), {at + 14.5f, 245}, {46, 46}, hex(0xFFFFFF, (open ? 1.f : .7f + .3f * w) * comes));
            if (opens) c.power = k;
        }
        // the words, on glass; how tall it is comes from the frame before
        static float tall = 210;
        b.glass({x, 351}, {400, tall}, hex(0x1F4F66, .62f * comes));
        art.rect({x, 351}, {400, 1.5f}, hex(0xFFFFFF, .5f * comes));
        float y = 371;
        const auto section = [&](const std::string& title, const std::string& text) {
            b.label(HudArt::Bold, 11.5f, {x + 10, y}, title, hex(0xFFFFFF, comes), Brush::Left, .1f);
            y += 44 + drawWords(b, {x + 10, y + 16}, 380, text, 10.8f, 18.2f, hex(0xFFFFFF, .92f * comes));
        };
        if (c.power < 0) {
            section("AGENT BIO", c.art.text(who + ":about"));
            section(upper(role), c.art.text(who + ":does"));
        } else {
            const std::string power = who + ":" + std::to_string(c.power);
            section(upper(c.art.text(power)), c.art.text(power + ":about"));
            if (chosen.agent != "Wushu") section("IN THIS VERSION", "Only Jett can use her abilities in a match. With the others you have their hands, their voice and their steps.");
        }
        tall = y - 351 - 12;
    }

    // the time, and the button
    const bool hurries = !locked && left <= 10;
    const float base = locked ? 790.f : 722.f, apex = base - 107;
    b.fill({{m - 5, apex}, {m + 87, base}, {m - 97, base}}, hex(hurries ? 0xF0384F : 0x6F8893, .62f * in));
    b.shade({m - 97, base - 50}, {1, 1}, hex(0xFFFFFF, 0), hex(0xFFFFFF, 0));
    b.line({{m - 105, base - 36}, {m - 62, base - 36}, {m - 5, apex - 14}, {m + 52, base - 36}, {m + 95, base - 36}}, hex(0xFFFFFF, .35f * in), 1.2f);
    b.label(HudArt::Bold, 34, {m - 5, base - 32}, std::to_string(left), hex(0xFFFFFF, in), Brush::Middle, .5f);
    if (!locked) {
        const ImVec2 at{m - 155, 727}, size{300, 73};
        const bool can = !chosen.agent.empty() && stage && stage->shown() == chosen.agent;
        const bool press = kit.zone("lock", at, size, nullptr, HudArt::MenuHover, HudArt::Silent) && can;
        const float w = kit.warm();
        if (can) {
            art.rect({at.x - 4, at.y - 4}, {size.x + 8, size.y + 8}, hex(0xFFFFFF, .25f * in));
            b.shade(at, size, hex(0xF6F3EC, in), hex(0xDAD6CE, in));
            if (w > .01f) art.rect(at, size, kGreen.faded(.45f * w * in));
        } else {
            art.rect(at, size, hex(0x23282C, .55f * in));
            kit.border(at, size, hex(0xFFFFFF, .22f * in));
        }
        b.label(HudArt::Title, 31, {m - 5, 765}, can || chosen.agent.empty() ? "LOCK IN" : "LOADING", can ? hex(0x1B242B, in) : hex(0xFFFFFF, .35f * in), Brush::Middle);
        if (press) lockAgent();
    } else {
        // the line of the time that is left, which closes from both sides
        const float part = std::clamp(float(time - chosen.lockedAt) / 7.f, 0.f, 1.f);
        for (const float s : {-1.f, 1.f}) {
            art.rect({s < 0 ? m - 380 : m + 130, 780}, {250, 1.5f}, hex(0xFFFFFF, .3f));
            art.rect({s < 0 ? m - 130 - 60 - 190 * part : m + 130, 778}, {60 + 190 * part, 4}, hex(0xFFFFFF, .95f));
        }
    }

    // the team: the player, and the places nobody took
    for (int k = 0; k < 5; k++) {
        const bool me = k == 2;
        const float x = m - 341 + 136.3f * float(k), y = 821 + 30 * (1 - in);
        const HudColor body = hex(0x14181C, .72f * in);
        b.shade({x, y}, {128, 128}, hex(0x1B2024, .55f * in), body);
        art.rect({x, y + 128}, {128, 75}, body);
        art.rect({x, y}, {128, 1}, hex(0xFFFFFF, .3f * in));
        art.rect({x, y + 128}, {128, 1}, hex(0xFFFFFF, .35f * in));
        if (me && !chosen.agent.empty()) {
            const int level = c.me.mastery(chosen.agent);
            b.shade({x, y}, {128, 128}, tone(c.art, "agent:" + chosen.agent + ":color:3", 0x35404A), tone(c.art, "agent:" + chosen.agent + ":color:5", 0x6A747C));
            art.image(art.find("face:" + chosen.agent), {x, y}, {128, 128}, locked ? HudColor{1, 1, 1, in} : HudColor{.55f, .85f, 1.05f, in});
            if (!locked)  // not sure yet: as through an old screen
                for (int l = 0; l < 32; l++) art.rect({x, y + 4 * float(l) + std::fmod(float(time) * 10, 4.f)}, {128, 1.2f}, hex(0x0B3550, .4f));
            if (level > 0) {
                char number[8];
                std::snprintf(number, sizeof number, "%02d", std::min(level, 99));
                b.label(HudArt::Medium, 14, {x + 113, y + 115}, number, hex(0xFFFFFF, in), Brush::Middle);
            }
            // the sign of its role, over the line
            const HudColor edge = locked ? hex(0xF0CB74) : kCream;
            b.fill({{x + 39, y + 127}, {x + 51, y + 115}, {x + 76, y + 115}, {x + 88, y + 127}, {x + 76, y + 139}, {x + 51, y + 139}}, hex(0x0D1216, in));
            b.line({{x + 39, y + 127}, {x + 51, y + 115}, {x + 76, y + 115}, {x + 88, y + 127}, {x + 76, y + 139}, {x + 51, y + 139}}, edge.faded(in), 1.6f, true);
            b.picture("role:" + c.art.text("agent:" + chosen.agent + ":role"), {x + 55.5f, y + 119}, {16, 16}, hex(0xFFFFFF, in));
        } else {
            for (int d = 0; d < 3; d++) {
                const float lit = me ? .35f + .6f * std::max(0.f, std::sin(float(time) * 4 - float(d) * .9f)) : .16f;
                b.diamond({x + 45 + 19 * float(d), y + 70}, 6, hex(0xFFFFFF, lit * in));
            }
        }
        if (!me) continue;
        b.label(HudArt::Medium, 11.5f, {x + 64, y + 153}, kit.shortened(HudArt::Medium, 11.5f, c.me.name, 120), hex(0xF0CB74, in), Brush::Middle, .2f);
        b.label(HudArt::Medium, 10.5f, {x + 64, y + 172}, chosen.agent.empty() || !locked ? "Picking..." : c.art.text("agent:" + chosen.agent), hex(0xFFFFFF, (locked ? .95f : .5f) * in), Brush::Middle, .2f);
    }
    // the others take their time too
    b.label(HudArt::Medium, 13, {wide - 39, 1001}, "ENEMY TEAM LOCKED IN", hex(0xFFFFFF, .5f * in), Brush::Right, .3f);
    for (int k = 0; k < 5; k++) b.diamond({wide - 58 - 37.5f * float(k), 1033}, 9, hex(0xFFFFFF, (age > 2.5f + 1.7f * float(k) || locked ? 1.f : .35f) * in));
    clientChat();
    // the scene comes out of black
    if (age < .6f) art.rect({0, 0}, {wide, kit.height()}, hex(0x000000, 1 - eased(age / .6f)));
}
