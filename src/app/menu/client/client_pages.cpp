// The pages behind the bar: the agents, the matches played, the store and the custom game.
#include "app/app.h"
#include <algorithm>
#include <cmath>

namespace {
    std::string upper(std::string t) {
        for (char& c : t) c = char(std::toupper(static_cast<unsigned char>(c)));
        return t;
    }

    void wall(const Brush& b, unsigned top, unsigned bottom) {
        const float wide = b.kit.width();
        b.shade({0, 0}, {wide, 1080}, hex(top), hex(bottom));
        b.across({0, 0}, {wide * .5f, 1080}, hex(0x081420, .35f), hex(0x081420, 0));
        b.across({wide * .5f, 0}, {wide * .5f, 1080}, hex(0x081420, 0), hex(0x081420, .5f));
    }
}

void App::clientAgents() {
    Client& c = *program.client;
    const Brush b{kit, kit.art, c.art};
    HudArt& art = kit.art;
    const std::vector<std::string> all = [&] {
        std::vector<std::string> r = c.art.names("agent:");
        std::sort(r.begin(), r.end(), [&](const std::string& x, const std::string& y) { return c.art.text("agent:" + x) < c.art.text("agent:" + y); });
        return r;
    }();
    if (all.empty()) return;
    if (c.agent.empty() || c.art.text("agent:" + c.agent).empty()) c.agent = agentInUse;
    const std::string who = "agent:" + c.agent, name = upper(c.art.text(who)), role = c.art.text(who + ":role");
    const float m = kit.center(), wide = kit.width(), part = std::clamp(float(time - c.screenAt) / .4f, 0.f, 1.f), in = 1 - (1 - part) * (1 - part) * (1 - part);
    wall(b, 0x2F7286, 0x16283F);

    // its name, again and again, in the writing of its country
    const HudImage* behind = c.art.find("name:" + c.agent);
    if (behind && behind->h > 0) {
        const float tall = 1950, size = tall * behind->w / behind->h;
        art.image(behind, {m - 1230 - 30 * (1 - in), -60}, {size, tall}, hex(0x9CD4E2, .2f * in));
    }
    const HudImage* body = c.art.find("portrait:" + c.agent);
    const float tall = 1470, size = body ? tall * body->w / body->h : 0;
    art.image(body, {m + 5 - size / 2 - 60 * (1 - in), -106}, {size, tall}, {1, 1, 1, in});
    b.shade({0, 700}, {wide, 380}, hex(0x14243A, 0), hex(0x14243A, .96f));

    // who it is
    const float x = m + 449;
    art.rect({x - 9, 168}, {1, 640}, hex(0xFFFFFF, .16f));
    b.label(HudArt::Medium, 14.5f, {x, 181}, upper(role), hex(0xECE8E1), Brush::Left, 4.2f);
    b.label(HudArt::Title, 104, {x, 253}, name, hex(0xEFEBAE));
    const auto& keys = settings.keys.t;
    for (int k = -1; k < 4; k++) {
        const float left = x + 94 * float(k + 1);
        ImGui::PushID(k);
        const bool chosen = kit.zone("power", {left, 348}, {92, 104}, nullptr, HudArt::MenuHover, HudArt::MenuClick);
        ImGui::PopID();
        const bool open = c.power == k;
        const float w = kit.warm();
        art.rect({left, 348}, {92, 35}, open ? hex(0xA9BCC2, .8f) : hex(0xFFFFFF, .07f + .08f * w));
        art.rect({left, 384}, {92, 68}, hex(0xFFFFFF, open ? .2f : .09f + .08f * w));
        art.rect({left, 383}, {92, 1}, hex(0xFFFFFF, .35f));
        const int key = k < 0 ? 0 : keys[size_t(ActAbilityC + k)][0];
        b.label(HudArt::Medium, 11.5f, {left + 46, 366}, k < 0 ? "INFO" : key ? upper(keyName(key)) : "-", open ? hex(0x1B2A36) : hex(0xFFFFFF, .85f), Brush::Middle, .6f);
        const HudImage* icon = c.art.find(k < 0 ? "role:" + role : "power:" + c.agent + ":" + std::to_string(k));
        kit.fit(icon, {left + 24, 396}, {44, 44}, hex(0xFFFFFF, .65f + .35f * std::max(w, float(open))));
        if (chosen) c.power = k;
    }
    float y = 484;
    const float column = std::min(415.f, wide - x - 24);
    if (c.power < 0) {
        y += kit.paragraph(HudArt::Medium, 12.2f, {x, y}, column, c.art.text(who + ":about"), hex(0xEFEBAE)) + 22;
        b.label(HudArt::Medium, 14, {x, y + 8}, upper(role), hex(0xFFFFFF), Brush::Left, .6f);
        kit.paragraph(HudArt::Regular, 11.8f, {x, y + 24}, column, c.art.text(who + ":does"), hex(0xFFFFFF, .72f));
    } else {
        const std::string power = who + ":" + std::to_string(c.power);
        b.label(HudArt::Medium, 15, {x, y + 10}, upper(c.art.text(power)), hex(0xEFEBAE), Brush::Left, .6f);
        y += 34 + kit.paragraph(HudArt::Regular, 11.8f, {x, y + 32}, column, c.art.text(power + ":about"), hex(0xFFFFFF, .85f));
        if (c.agent != "Wushu") kit.paragraph(HudArt::Regular, 10.5f, {x, y + 18}, column, "In this version only Jett can use her abilities in a match.", hex(0xFFFFFF, .5f));
    }

    // the one in the hands of the player
    const bool isMine = c.agent == agentInUse, can = std::any_of(agents.begin(), agents.end(), [&](const Agent& a) { return a.file == c.agent; });
    b.label(HudArt::Medium, 10.5f, {m - 2, 786}, isMine ? "This is your agent: the hands and the voice of every match." : can ? "Play with the hands and the voice of this agent." : "Still being read from the game.",
        hex(0xFFFFFF, .7f), Brush::Middle, .4f);
    const auto button = [&](const char* text, float left, float size2, unsigned tint, bool on) {
        ImGui::BeginDisabled(!on);
        const bool pressed = kit.zone(text, {left, 812}, {size2, 64}, nullptr, HudArt::AgentHover, HudArt::AgentChoose);
        ImGui::EndDisabled();
        const float w = on ? kit.warm() : 0;
        art.rect({left, 812}, {size2, 64}, hex(tint, on ? .82f + .18f * w : .35f));
        kit.border({left, 812}, {size2, 64}, hex(0xFFFFFF, .25f + .6f * w));
        b.label(HudArt::Medium, 16, {left + size2 / 2, 845}, text, hex(0xFFFFFF, on ? 1.f : .6f), Brush::Middle, 1);
        return pressed;
    };
    if (button(isMine ? "ACTIVE" : "ACTIVATE", m - 259, 250, 0x3E9C86, can && !isMine)) useHands(c.agent);
    if (button("VIEW COLLECTION", m + 9, 250, 0x4A5C6C, true)) {
        page = CollectionPage;
        shelf = {"", "", true, c.agent};
    }

    // all of them, in a row
    art.rect({0, 893}, {wide, 1}, hex(0xFFFFFF, .3f));
    const int n = int(all.size());
    constexpr float kTile = 112, kStep = 118;
    const int place = int(std::find(all.begin(), all.end(), c.agent) - all.begin());
    // the one that is open goes to the middle, as far as the row lets it
    const float whole = kStep * float(n), middle = std::clamp(kStep * (float(place) + .5f), std::min(wide / 2 - 30, whole / 2), std::max(whole - wide / 2 + 30, whole / 2));
    const float first = m - kit.glide("agents", middle, 10);
    for (int k = 0; k < n; k++) {
        const ImVec2 at{first + kStep * float(k), 910};
        if (at.x + kTile < 0 || at.x > wide) continue;
        const bool open = all[size_t(k)] == c.agent;
        ImGui::PushID(k);
        const bool chosen = kit.zone("agent", at, {kTile, kTile}, nullptr, HudArt::AgentHover, HudArt::AgentChoose);
        ImGui::PopID();
        const float w = kit.warm(), light = open ? 1.f : .62f + .38f * w;
        b.shade(at, {kTile, kTile}, hex(open ? 0x4E9DA0 : 0x2B5266, .9f), hex(0x16293A, .9f));
        art.image(art.find("face:" + all[size_t(k)]), at, {kTile, kTile}, {light, light, light});
        kit.border(at, {kTile, kTile}, open ? hex(0xECE8E1) : hex(0x7FB6C0, .45f + .5f * w));
        art.rect({at.x, at.y + kTile + 8}, {kTile, 4}, hex(0xFFFFFF, .16f));
        if (all[size_t(k)] == agentInUse) art.rect({at.x, at.y + kTile + 8}, {kTile, 4}, hex(0xECE8E1, .9f));
        if (open) b.fill({{at.x + kTile / 2 - 7, at.y - 10}, {at.x + kTile / 2 + 7, at.y - 10}, {at.x + kTile / 2, at.y - 3}}, hex(0xECE8E1));
        if (!chosen || open) continue;
        c.agent = all[size_t(k)];
        c.power = -1;
        c.screenAt = time;
    }
    clientBar(-1);
}

void App::clientCareer() {
    Client& c = *program.client;
    const Brush b{kit, kit.art, c.art};
    HudArt& art = kit.art;
    const float m = kit.center();
    wall(b, 0x17303F, 0x0D1722);
    clientBar(2);

    // the player
    const float left = m - 860;
    b.across({left, 110}, {1720, 170}, hex(0xFFFFFF, .1f), hex(0xFFFFFF, .03f));
    const HudImage* banner = c.art.find("card:" + c.me.card + ":W");
    b.cut(banner, {{{left, 110}, {0, 0}}, {{left + 360, 110}, {.6f, 0}}, {{left + 360, 280}, {.6f, 1}}, {{left, 280}, {0, 1}}});
    b.cut(banner, {{{left + 360, 110}, {.6f, 0}}, {{left + 600, 110}, {1, 0}, 0}, {{left + 600, 280}, {1, 1}, 0}, {{left + 360, 280}, {.6f, 1}}});
    b.label(HudArt::Title, 44, {left + 640, 168}, upper(c.me.name), hex(0xECE8E1));
    b.label(HudArt::Medium, 13, {left + 641, 222}, upper(c.me.title) + "   #" + c.me.tag, hex(0xECE8E1, .6f), Brush::Left, 1.2f);
    int wins = 0, kills = 0, falls = 0, heads = 0;
    for (const Profile::Match& q : c.me.matches) wins += q.isWin(), kills += q.kills, falls += q.deaths, heads += q.headshots;
    const int n = int(c.me.matches.size());
    char ratio[16];
    std::snprintf(ratio, sizeof ratio, "%.2f", double(kills) / std::max(falls, 1));
    const std::pair<const char*, std::string> facts[]{{"LEVEL", std::to_string(c.me.level())}, {"MATCHES", std::to_string(n)}, {"WIN %", std::to_string(n ? 100 * wins / n : 0)}, {"K/D", ratio},
        {"HEADSHOT %", std::to_string(n ? heads / n : 0)}};
    for (int k = 0; k < 5; k++) {
        const float x = left + 1130 + 125 * float(k);
        b.label(HudArt::Title, 38, {x, 180}, facts[k].second, hex(0xECE8E1), Brush::Middle);
        b.label(HudArt::Medium, 9.6f, {x, 228}, facts[k].first, hex(0xECE8E1, .55f), Brush::Middle, 1);
    }
    b.label(HudArt::Title, 27, {left, 334}, "MATCH HISTORY", hex(0xECE8E1));
    art.rect({left, 362}, {1720, 1}, hex(0xFFFFFF, .25f));
    if (c.me.matches.empty()) b.label(HudArt::Medium, 14, {m, 560}, "Your matches will be here. Press PLAY to start the first one.", hex(0xECE8E1, .6f), Brush::Middle);

    kit.beginArea("matches", {left, 380}, {1740, 650});
    constexpr float kRow = 86, kApart = 8;
    for (int k = 0; k < n; k++) {
        const Profile::Match& q = c.me.matches[size_t(k)];
        const ImVec2 at{left, kit.areaTop() + (kRow + kApart) * float(k)};
        if (!kit.shows(at.y, kRow)) continue;
        ImGui::PushID(k);
        const bool opens = kit.zone("match", at, {1720, kRow}, nullptr, HudArt::MenuHover, HudArt::MenuClick);
        ImGui::PopID();
        const float w = kit.warm();
        const bool win = q.isWin(), draw = q.won == q.lost;
        const unsigned tint = draw ? 0x8FA3AD : win ? 0x3FBF9B : 0xF0384F;
        b.across(at, {1720, kRow}, hex(tint, .34f + .16f * w), hex(0xFFFFFF, .05f + .05f * w));
        b.cut(art.find("mode:" + q.map), {{{at.x + 1180, at.y}, {0, .42f}, 0}, {{at.x + 1720, at.y}, {1, .42f}, .6f}, {{at.x + 1720, at.y + kRow}, {1, .7f}, .6f}, {{at.x + 1180, at.y + kRow}, {0, .7f}, 0}});
        art.rect(at, {5, kRow}, hex(tint));
        b.shade({at.x + 16, at.y}, {kRow, kRow}, hex(tint, .5f), hex(tint, .1f));
        art.image(art.find("face:" + q.agent), {at.x + 16, at.y}, {kRow, kRow});
        const float y = at.y + kRow / 2;
        b.label(HudArt::Title, 24, {at.x + 130, y - 12}, draw ? "DRAW" : win ? "VICTORY" : "DEFEAT", hex(tint));
        b.label(HudArt::Medium, 9.8f, {at.x + 131, y + 19}, q.mode, hex(0xECE8E1, .6f), Brush::Left, .9f);
        b.label(HudArt::Title, 33, {at.x + 440, y}, std::to_string(q.won), hex(0x6FE3C6), Brush::Right);
        b.label(HudArt::Title, 24, {at.x + 462, y}, "-", hex(0xECE8E1, .5f), Brush::Middle);
        b.label(HudArt::Title, 33, {at.x + 484, y}, std::to_string(q.lost), hex(0xF0384F));
        const std::pair<const char*, std::string> numbers[]{{"KDA", std::to_string(q.kills) + " / " + std::to_string(q.deaths) + " / 0"}, {"SCORE", std::to_string(q.score)}, {"HEADSHOT %", std::to_string(q.headshots)}};
        for (int f = 0; f < 3; f++) {
            const float x = at.x + 700 + 200 * float(f);
            b.label(HudArt::Medium, 15, {x, y - 10}, numbers[f].second, hex(0xFFFFFF), Brush::Middle, .5f);
            b.label(HudArt::Medium, 9, {x, y + 18}, numbers[f].first, hex(0xECE8E1, .5f), Brush::Middle, .9f);
        }
        b.label(HudArt::Title, 24, {at.x + 1690, y - 8}, mapTitle(std::wstring(q.map.begin(), q.map.end())), hex(0xFFFFFF), Brush::Right);
        char day[32] = "";
        const std::time_t when = std::time_t(q.when);
        if (std::tm t{}; localtime_s(&t, &when) == 0) std::strftime(day, sizeof day, "%d/%m/%Y  %H:%M", &t);
        b.label(HudArt::Medium, 9.5f, {at.x + 1690, y + 20}, day, hex(0xFFFFFF, .65f), Brush::Right);
        if (opens) c.result = q, c.resultAt = -1;
    }
    kit.endArea(float(n) * (kRow + kApart));
}

// Every skin is free here: the store only says which ones to look at today.
void App::clientStore() {
    Client& c = *program.client;
    const Brush b{kit, kit.art, c.art};
    HudArt& art = kit.art;
    const float m = kit.center(), left = m - 860;
    wall(b, 0x1B2733, 0x0C131B);
    clientBar(3);
    const std::vector<std::string> bundles = c.art.names("bundle:");
    if (bundles.empty()) return;
    const long now = long(std::time(nullptr)), day = now / 86400, stays = 86400 - now % 86400;
    const size_t today = size_t(day) % bundles.size();
    static size_t shown = 0;  // from the one of today
    const std::string& bundle = bundles[(today + shown) % bundles.size()];
    const std::string& title = c.art.text("bundle:" + bundle);

    const ImVec2 at{left, 104}, size{1720, 590};
    const bool opens = kit.zone("bundle", at, size, nullptr, HudArt::MenuHover, HudArt::MenuClick);
    art.cover(c.art.find("bundle:" + bundle), at, size, {}, 1.01f + .02f * kit.warm());
    b.across(at, {900, size.y}, hex(0x0A121A, .78f), hex(0x0A121A, 0));
    kit.cardEdge(at, size);
    b.label(HudArt::Medium, 12, {at.x + 56, at.y + 330}, "FEATURED", hex(0xECE8E1, .8f), Brush::Left, 2.4f);
    b.label(HudArt::Title, 92, {at.x + 54, at.y + 398}, upper(title), hex(0xECE8E1));
    b.label(HudArt::Medium, 13, {at.x + 56, at.y + 474}, "COLLECTION", hex(0xECE8E1, .7f), Brush::Left, 2.4f);
    art.rect({at.x + 56, at.y + 506}, {230, 48}, hex(0xFF4655, .9f + .1f * kit.warm()));
    b.label(HudArt::Medium, 13, {at.x + 171, at.y + 531}, "VIEW FOR FREE", hex(0xFFFBF5), Brush::Middle, .9f);
    const auto lookAt = [&](const std::string& weaponName, const std::string& color) {
        page = CollectionPage;
        shelf = {weaponName, color, false, ""};
        filter[0] = 0;
    };
    if (opens)
        for (const char* gun : {"Vandal", "Phantom", "Operator", "Sheriff", "Spectre", "Ghost", "Judge", "Knife"}) {
            const auto& list = skinsOf(gun);
            const auto s = std::find_if(list.begin(), list.end(), [&](const Skin& q) { return q.name.starts_with(title); });
            if (s == list.end()) continue;
            lookAt(gun, s->color);
            break;
        }
    for (const int step : {-1, 1}) {
        const ImVec2 p{step < 0 ? at.x + size.x - 130 : at.x + size.x - 70, at.y + size.y - 70};
        ImGui::PushID(step);
        if (kit.zone("turn", p, {46, 46})) shown = (shown + bundles.size() + size_t(step + int(bundles.size()))) % bundles.size();
        ImGui::PopID();
        kit.border(p, {46, 46}, hex(0xFFFFFF, .4f + .6f * kit.warm()));
        const float d = 6 * float(step);
        b.line({{p.x + 23 - d, p.y + 13}, {p.x + 23 + d, p.y + 23}, {p.x + 23 - d, p.y + 33}}, hex(0xFFFFFF), 2.6f);
    }

    // four of the day
    char clock[16];
    std::snprintf(clock, sizeof clock, "%02ld:%02ld:%02ld", stays / 3600, stays / 60 % 60, stays % 60);
    b.label(HudArt::Title, 24, {left, 736}, "OFFERS", hex(0xECE8E1));
    b.label(HudArt::Medium, 12.5f, {left + 110, 737}, clock, hex(0xEFEBAE), Brush::Left, .8f);
    art.rect({left + 210, 737}, {1510, 1}, hex(0xFFFFFF, .25f));
    std::mt19937 dice{unsigned(day)};
    static const std::array<const char*, 12> kGuns{"Vandal", "Phantom", "Operator", "Sheriff", "Ghost", "Spectre", "Classic", "Guardian", "Marshal", "Judge", "Odin", "Knife"};
    size_t gun = dice() % kGuns.size();
    for (int k = 0; k < 4; k++, gun = (gun + 1 + dice() % 3) % kGuns.size()) {
        const ImVec2 p{left + 433 * float(k), 766}, s{421, 264};
        const std::string name = kGuns[gun];
        const auto& list = skinsOf(name);
        const size_t pick = list.empty() ? 0 : dice() % list.size();
        ImGui::PushID(k);
        const bool chosen = kit.zone("offer", p, s, nullptr, HudArt::GunHover, HudArt::GunSelect);
        ImGui::PopID();
        const float w = kit.warm();
        static constexpr unsigned kTiers[]{0x5A9FE2, 0x009587, 0xD1548D, 0xF5955B};
        const unsigned tier = kTiers[(pick + gun) % 4];
        b.shade(p, s, hex(tier, .16f + .12f * w), hex(tier, .42f + .18f * w));
        kit.cardEdge(p, s);
        if (list.empty()) continue;
        const Skin& q = list[pick];
        kit.fit(pictures.of(name, q.color), {p.x + 40 - 8 * w, p.y + 40 - 5 * w}, {s.x - 80 + 16 * w, s.y - 110 + 10 * w});
        b.label(HudArt::Medium, 12.5f, {p.x + 18, p.y + s.y - 30}, kit.shortened(HudArt::Medium, 12.5f, upper(q.name.substr(0, q.name.find(" (Variant"))), 290), hex(0xFFFFFF), Brush::Left, .5f);
        b.label(HudArt::Medium, 12.5f, {p.x + s.x - 18, p.y + s.y - 30}, "FREE", hex(0x6FE3C6), Brush::Right, .8f);
        if (chosen) lookAt(name, q.color);
    }
}

// The drills, by site: the one chosen waits in the lobby. The places that are not a drill open at once.
void App::clientCustom() {
    Client& c = *program.client;
    const Brush b{kit, kit.art, c.art};
    HudArt& art = kit.art;
    art.cover(c.art.find("lobby"), {0, 0}, {kit.width(), 1080}, {1, 1, 1}, 1.1f);
    art.blur({0, 0}, {kit.width(), 1080}, 9);
    b.shade({0, 0}, {kit.width(), 1080}, hex(0x0B1622, .55f), hex(0x0B1622, .75f));
    if (kit.zone("lobby", {0, 20}, {330, 76})) c.go(Client::Lobby, time);
    const float w = kit.warm();
    b.line({{59 - 4 * w, 30}, {31 - 4 * w, 58.5f}, {59 - 4 * w, 87}}, hex(0xFFFFFF), 4.2f);
    b.diamond({50, 58.5f}, 3.5f, hex(0xFFFFFF));
    art.rect({84, 33}, {1, 52}, hex(0xFFFFFF, .35f));
    b.label(HudArt::Title, 33, {98, 58}, "CHOOSE A DRILL", hex(0xDCD9D2));
    mapsPage();
    constexpr float kLeft = 76, kWide = 372;
    const bool any = c.me.drill.empty();
    if (kit.button(any ? "RANDOM DRILL: ON" : "RANDOM DRILL", {kLeft, 624}, {kWide, 46}, any ? MenuKit::Look::Main : MenuKit::Look::Plain)) chooseDrill({});
    if (placeCard(L"Rhythm", {kLeft, 692}, {kWide, 120}, "RHYTHM", "")) go(L"Rhythm");
    if (placeCard(L"Skins", {kLeft, 832}, {kWide, 120}, "SKINS RANGE", "")) go(L"Skins");
}
