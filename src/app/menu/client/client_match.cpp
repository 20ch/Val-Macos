// Around a match: it was found, who plays it, and how it ended.
#include "app/app.h"
#include <algorithm>
#include <cmath>

namespace {
    struct Shown { std::string name, agent, card, title; };

    std::string upper(std::string t) {
        for (char& c : t) c = char(std::toupper(static_cast<unsigned char>(c)));
        return t;
    }
}

// Over the lobby, until the place starts to open.
void App::clientFound() {
    Client& c = *program.client;
    const Brush b{kit, kit.art, c.art};
    HudArt& art = kit.art;
    const float age = float(time - c.found), part = std::clamp(age / .22f, 0.f, 1.f), in = 1 - (1 - part) * (1 - part) * (1 - part), m = kit.center(), wide = kit.width();
    b.glass({0, 0}, {wide, 1080}, hex(0x06121C, .72f * in));
    const float half = 150 * in;
    b.shade({0, 540 - half}, {wide, 2 * half}, hex(0x11383E, .95f), hex(0x0B2229, .95f));
    for (const float s : {-1.f, 1.f}) art.rect({0, 540 + s * half - 1}, {wide, 2}, hex(0x1FF0B4));
    if (in < .6f) return;
    // the letters open from the middle
    const float spread = 7 + 5 * std::min(age / 2.2f, 1.f);
    b.label(HudArt::Title, 96, {m, 520}, "MATCH FOUND", hex(0xF3F1EC), Brush::Middle, spread);
    const std::string what = c.going ? upper(mapTitle(c.going->map)) + (c.going->mode.empty() ? "" : "  -  " + c.going->mode) : "";
    b.label(HudArt::Medium, 15, {m, 618}, what, hex(0x1FF0B4), Brush::Middle, 3);
    art.rect({m - 300, 660}, {600, 3}, hex(0xFFFFFF, .18f));
    art.rect({m - 300 * std::min(age / 2.2f, 1.f), 660}, {600 * std::min(age / 2.2f, 1.f), 3}, hex(0x1FF0B4));
}

// Both teams, while the map opens. done: how much of it is ready.
void App::clientVersus(float done, float alpha) {
    Client& c = *program.client;
    const Brush b{kit, kit.art, c.art};
    HudArt& art = kit.art;
    const float wide = art.width(), m = wide / 2, age = float(now() - c.openedAt);
    const auto color = [&](unsigned rgb, float a = 1) { return hex(rgb, a * alpha); };
    const std::string map = textOf(level.name);
    art.rect({0, 0}, {wide, 1080}, color(0x08131E));
    const HudImage* place = art.find("loading:" + map);
    art.cover(place ? place : art.find("mode:" + map), {0, 0}, {wide, 1080}, {.07f, .17f, .23f, alpha}, 1.5f - .05f * std::min(age / 6, 1.f));
    if (alpha > .99f) art.blur({0, 0}, {wide, 1080}, 5);  // while it goes away the map is behind it
    b.shade({0, 0}, {wide, 620}, color(0x0A1828, .97f), color(0x0A1828, 0));
    b.shade({0, 760}, {wide, 320}, color(0x0A1828, .0f), color(0x0A1420, .8f));
    b.across({0, 0}, {m, 1080}, color(0x0B2433, .78f), color(0x0B2433, 0));
    b.across({m, 0}, {m, 1080}, color(0x0B2433, 0), color(0x150F1C, .8f));
    art.image(c.art.find("glow_green"), {0, 380}, {700, 700}, {1, 1, 1, .9f * alpha});
    art.image(c.art.find("glow_red"), {wide - 700, 380}, {700, 700}, {1, 1, 1, .9f * alpha});

    const Client::Going going = c.going.value_or(Client::Going{});
    b.label(HudArt::Medium, 7.6f, {m, 41}, "45\xC2\xB0 26' BF' N   12\xC2\xB0 20' Q' E", color(0xECE8E1, .45f), Brush::Middle, 1.2f);
    b.label(HudArt::Title, 89, {m, 103}, mapTitle(level.name), color(0xECE8E1), Brush::Middle);
    b.label(HudArt::Medium, 15, {m, 174}, going.mode, color(0xECE8E1, .6f), Brush::Middle, 1.9f);

    // the player with the party against the others, always the same ones for the same match
    static const std::array<const char*, 5> kOthers{"Hunter", "Vampire", "Rift", "Wraith", "Sarge"};
    static const std::array<const char*, 5> kCards{"LosMuertos", "BindSchema", "WeaponManufacturerSchemaBulwark", "Warriors", "OmenSage"};
    static const std::array<const char*, 5> kTitles{"Initiate", "Champion", "Techie", "Ballistic", "Deadeye"};
    std::vector<Shown> mine{{c.me.name, agentInUse, c.me.card, c.me.title}}, theirs;
    for (int k : c.me.party) {
        const Friend& f = Client::kFriends[size_t(k)];
        mine.push_back({f.name, f.agent, f.card, f.title});
    }
    const auto taken = [](const std::vector<Shown>& l, const std::string& a) { return std::any_of(l.begin(), l.end(), [&](const Shown& p) { return p.agent == a; }); };
    for (size_t k = 0; k < kOthers.size() && mine.size() < 5; k++)
        if (!taken(mine, kOthers[k])) mine.push_back({upper(c.art.text(std::string("agent:") + kOthers[k])) + " BOT", kOthers[k], kCards[k], kTitles[k]});
    // nobody is on both sides
    static const std::array<const char*, 5> kRivalCards{"KilljoyCard2", "Breach1", "Raze1", "Cypher2", "VandalvsPhantom"};
    static const std::array<const char*, 10> kRivals{"Killjoy", "Breach", "Clay", "Gumshoe", "Phoenix", "Stealth", "Rift", "Grenadier", "Guide", "Deadeye"};
    for (size_t k = 0; k < kRivals.size() && theirs.size() < 5; k++)
        if (!taken(mine, kRivals[k])) theirs.push_back({upper(c.art.text(std::string("agent:") + kRivals[k])) + " BOT", kRivals[k], kRivalCards[theirs.size()], kTitles[(k * 3 + 1) % 5]});

    const auto team = [&](const std::vector<Shown>& all, bool left, bool defends) {
        const HudColor side = left ? color(0x53D6B0) : color(0xF0384F);
        const auto x = [&](float v) { return left ? v : wide - v; };  // from the edge of its side
        const auto box = [&](float from, float to, float y, float tall, const HudColor& tint) { art.rect({std::min(x(from), x(to)), y}, {to - from, tall}, tint); };
        b.label(HudArt::Medium, 12.6f, {x(336), 126}, defends ? "DEFENDING" : "ATTACKING", left ? color(0x5FCBB0) : color(0xF0384F), Brush::Middle, 2.9f);
        left ? b.across({40, 147}, {320, 1.5f}, color(0xFFFFFF, .0f), color(0xFFFFFF, .35f)) : b.across({wide - 680, 147}, {320, 1.5f}, color(0xFFFFFF, 0), color(0xFFFFFF, .35f));
        left ? b.across({360, 147}, {320, 1.5f}, color(0xFFFFFF, .35f), color(0xFFFFFF, 0)) : b.across({wide - 360, 147}, {320, 1.5f}, color(0xFFFFFF, .35f), color(0xFFFFFF, 0));
        for (size_t k = 0; k < all.size() && k < 5; k++) {
            const Shown& p = all[k];
            const float part = std::clamp((age - .25f - .09f * float(k)) / .35f, 0.f, 1.f), in = 1 - (1 - part) * (1 - part) * (1 - part), y = 172 + 162.4f * float(k);
            if (in <= 0) continue;
            const int from = art.drawn();
            const float fades = alpha * in;
            box(65, 650, y, 152, hex(0x0B1723, .82f * fades));
            box(64, 69, y, 152, side.faded(in));
            const ImVec2 face{std::min(x(74), x(197)), y};
            left ? b.across(face, {123, 118}, hex(0x3C8C76, fades), hex(0x16302F, fades)) : b.across(face, {123, 118}, hex(0x3A1420, fades), hex(0xA02A3C, fades));
            art.image(art.find("face:" + p.agent), {face.x + 4, y + 1}, {117, 117}, {1, 1, 1, fades}, !left);
            const float points = std::min(17.f, 17.f * 112 / std::max(art.measure(HudArt::Title, 17, p.name).x, 1.f));
            b.label(HudArt::Title, points, {x(136), y + 135}, p.name, k == 0 && left ? hex(0xF2EDB0, fades) : hex(0xFFFFFF, fades), Brush::Middle);
            const ImVec2 card{std::min(x(212), x(649)), y};
            art.cover(c.art.find("card:" + p.card + ":W"), card, {437, 118}, {1, 1, 1, fades});
            b.label(HudArt::Medium, 11, {x(430), y + 136}, upper(p.title), hex(0xECE8E1, .5f * fades), Brush::Middle, .6f);
            const float off = (left ? -60.f : 60.f) * (1 - in), unit = art.unit();
            if (off != 0) art.take(from, [&](ImVec2 v) { return ImVec2{(v.x + off) * unit, v.y * unit}; });
        }
    };
    team(mine, true, going.defends);
    team(theirs, false, !going.defends);

    const float grows = std::clamp((age - .1f) / .4f, 0.f, 1.f), r = 127 * (1 - (1 - grows) * (1 - grows));
    b.diamond({m, 534}, r, color(0x1A3644, .35f));
    b.diamond({m, 534}, r, color(0xC9D8E2, .5f), 1.2f);
    b.label(HudArt::Title, 48, {m, 541}, "VS", color(0xECE8E1, grows), Brush::Middle);

    art.rect({m - 200, 1012}, {400, 2}, color(0xFFFFFF, .15f));
    art.rect({m - 200, 1012}, {400 * std::clamp(done, 0.f, 1.f), 2}, color(0x53D6B0));
}

// Victory or defeat, with who played. It is over everything until the player goes on.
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
    const float age = float(time - c.resultAt), wide = kit.width(), m = kit.center();
    const auto eased = [&](float from, float lasts) {
        const float t = std::clamp((age - from) / lasts, 0.f, 1.f);
        return 1 - (1 - t) * (1 - t) * (1 - t);
    };
    const unsigned deep = wins ? 0x0B2D33 : 0x1A0F1E, body = wins ? 0x19705F : 0x571528, word = wins ? 0x55BD9C : 0xF0384F;
    b.shade({0, 0}, {wide, 1080}, hex(body), hex(deep));
    b.across({0, 0}, {wide * .4f, 1080}, hex(deep, .75f), hex(deep, 0));
    b.across({wide * .6f, 0}, {wide * .4f, 1080}, hex(deep, 0), hex(deep, .75f));
    // the large pieces of the background
    b.fill({{0, 620}, {m - 420, 0}, {m - 60, 0}, {0, 900}}, hex(0xFFFFFF, .025f));
    b.fill({{wide, 380}, {m + 260, 1080}, {m + 700, 1080}, {wide, 700}}, hex(0xFFFFFF, .025f));

    const float grown = eased(0, .5f);
    b.label(HudArt::Title, 330, {m - 27, 150 + 40 * (1 - grown)}, draw ? "DRAW" : wins ? "VICTORY" : "DEFEAT", hex(word, grown), Brush::Middle, 4);
    b.label(HudArt::Title, 66, {m - 768, 124}, std::to_string(r.won), hex(0x6FE3C6, eased(.3f, .4f)), Brush::Middle);
    b.label(HudArt::Title, 66, {m + 718, 124}, std::to_string(r.lost), hex(0xF0384F, eased(.3f, .4f)), Brush::Middle);

    struct Line { std::string agent, name; int score, kills, deaths, assists; };
    std::vector<Line> team;
    const int rounds = std::max(r.won + r.lost, 1);
    std::mt19937 dice(unsigned(r.when) * 31u + unsigned(r.kills));
    const auto bot = [&](const std::string& agent, const std::string& name) {
        // the bots of the party do not play: the numbers say how the match was for somebody at their level
        const int kills = int(dice() % unsigned(rounds)) * 3 / 5, falls = rounds / 3 + int(dice() % unsigned(rounds / 2 + 1)), helps = int(dice() % unsigned(rounds / 2 + 2));
        team.push_back({agent, name, (kills * 205 + helps * 40) / rounds + 30, kills, falls, helps});
    };
    static const std::array<const char*, 5> kOthers{"Sarge", "Thorne", "Wraith", "Phoenix", "Hunter"};
    for (int k : c.me.party) bot(Client::kFriends[size_t(k)].agent, Client::kFriends[size_t(k)].name);
    for (const char* a : kOthers)
        if (team.size() < 4 && r.agent != a && std::none_of(team.begin(), team.end(), [&](const Line& l) { return l.agent == a; })) bot(a, upper(c.art.text(std::string("agent:") + a)) + " BOT");
    team.resize(std::min<size_t>(team.size(), 4));
    team.insert(team.begin() + std::min<std::ptrdiff_t>(2, std::ptrdiff_t(team.size())), Line{r.agent, c.me.name, r.score, r.kills, r.deaths, 0});
    size_t best = 0;
    for (size_t k = 0; k < team.size(); k++)
        if (team[k].score > team[best].score) best = k;

    const float from = m - 27 - 312.f * float(team.size() - 1) / 2;
    // whoever is in the middle stands in front
    std::vector<size_t> order;
    for (size_t k = 0; k < team.size(); k++) order.push_back(k);
    std::sort(order.begin(), order.end(), [](size_t a, size_t z) { return std::abs(int(a) - 2) > std::abs(int(z) - 2); });
    for (size_t k : order) {
        const float in = eased(.15f + .07f * float(std::abs(int(k) - 2)), .45f), x = from + 312 * float(k), away = float(std::abs(int(k) - 2));
        static constexpr float kTall[]{931, 800, 700}, kTop[]{38, 148, 223};
        const size_t row = std::min<size_t>(size_t(away), 2);
        const float tall = kTall[row], y = kTop[row] + 50 * (1 - in), size = tall * 2048 / 1860;
        const HudImage* body2 = c.art.find("portrait:" + team[k].agent);
        // the shadow behind its feet
        b.fill({{x - 50, y + tall - 50}, {x + 60, y + tall - 50}, {x - 150, y + tall + 130}, {x - 310, y + tall + 130}}, hex(0x030C10, .32f * in));
        art.image(body2, {x - size / 2, y}, {size, tall}, {1, 1, 1, in});
    }
    b.shade({0, 860}, {wide, 220}, hex(deep, 0), hex(deep, .85f));
    for (size_t k = 0; k < team.size(); k++) {
        const Line& l = team[k];
        const float in = eased(.45f + .06f * float(k), .35f), x = from + 312 * float(k), left = x - 148, top = 554 + 26 * (1 - in);
        const bool mvp = k == best, mine = l.name == c.me.name;
        const HudColor none = hex(0x0F1C26, .8f * in), red = hex(0xE0344A, .95f * in);
        art.rect({left, top}, {297, mvp ? 110.f : 264.f}, none);
        if (mvp) b.shade({left, top + 110}, {297, 154}, none, red);
        kit.border({left, top}, {297, 264}, hex(0xFFFFFF, .1f * in));
        b.label(HudArt::Medium, 12, {x, top + 39}, upper(c.art.text("agent:" + l.agent)), hex(0xFFFFFF, .5f * in), Brush::Middle, .9f);
        b.label(HudArt::Medium, 17, {x, top + 71}, kit.shortened(HudArt::Medium, 17, l.name, 260), mine ? hex(0xF2EDB0, in) : hex(0xFFFFFF, in), Brush::Middle, .4f);
        art.rect({x - 100, top + 104}, {200, 1.5f}, hex(0xFFFFFF, .35f * in));
        b.label(HudArt::Medium, 12, {x, top + 127}, "SCORE", hex(0xFFFFFF, .5f * in), Brush::Middle, .9f);
        b.label(HudArt::Medium, 19.5f, {x, top + 162}, std::to_string(l.score), hex(0xFFFFFF, in), Brush::Middle, .7f);
        b.label(HudArt::Medium, 12, {x, top + 196}, "KDA", hex(0xFFFFFF, .5f * in), Brush::Middle, .9f);
        b.label(HudArt::Medium, 19.5f, {x, top + 228}, std::to_string(l.kills) + " / " + std::to_string(l.deaths) + " / " + std::to_string(l.assists), hex(0xFFFFFF, in), Brush::Middle, .7f);
        if (!mvp) continue;
        art.rect({x - 90, top - 52}, {180, 66}, hex(0xECE8E1, in));
        b.label(HudArt::Title, 29, {x, top - 19}, "MVP", hex(0x17232F, in), Brush::Middle);
    }
    const float last = eased(.9f, .4f);
    const bool skips = kit.zone("skip", {m - 178, 944}, {302, 70}, nullptr, HudArt::MenuHover, HudArt::MenuClick);
    art.rect({m - 178, 944}, {302, 70}, hex(0xC4CBC8, (.55f + .35f * kit.warm()) * last));
    kit.border({m - 181, 941}, {308, 76}, hex(0xFFFFFF, .35f * last));
    b.label(HudArt::Medium, 18, {m - 27, 980}, "SKIP", hex(0x1B2A30, last), Brush::Middle, 1.2f);
    const int earned = rounds * 100 + r.kills * 20;
    b.label(HudArt::Medium, 12, {m - 27, 1046}, "+" + std::to_string(earned) + " XP   -   " + r.mode + "   -   " + upper(mapTitle(std::wstring(r.map.begin(), r.map.end()))), hex(0xFFFFFF, .7f * last), Brush::Middle, 1);
    if (!skips) return;
    c.result.reset();
    c.go(Client::Lobby, time);
}
