// The career of the player: what was played, the rank, the ranks there were, how each map goes and the accolades. Places are the ones of the
// game at 1920 x 1080.
#include "app/app.h"
#include "app/menu/client/client_parts.h"
#include <algorithm>
#include <cmath>
#include <map>

namespace {
    const HudColor kCream = hex(0xECE8E1), kDark = hex(0x0F1923), kGreen = hex(0x24FFC8);

    HudColor tinted(const ClientArt& art, const std::string& name, unsigned otherwise, float alpha = 1) {
        const std::string& t = art.text(name);
        return hex(t.size() >= 6 ? unsigned(std::stoul(t.substr(0, 6), nullptr, 16)) : otherwise, alpha);
    }

    // The color of each division, as the game writes its name.
    unsigned metalOf(int rank) {
        static constexpr unsigned kMetals[]{0x7D8186, 0xA5855D, 0xBBC2C2, 0xECCF56, 0x59A9B6, 0xB489C4, 0x6AE2AF, 0xBB3D65, 0xFFFFAA};
        return rank < 3 ? 0x8B8E8F : kMetals[std::min((rank - 3) / 3, 8)];
    }

    // The border of the act: how many matches won it takes to get to each level.
    constexpr int kBorders[]{0, 9, 25, 50, 75, 100};
    int borderOf(int wins) {
        int k = 0;
        while (k < 5 && wins >= kBorders[k + 1]) k++;
        return k;
    }

    // How a map goes: the grades are the ones of MapRatingDataTable, and the number comes from the last matches there.
    struct Grade { int from; char letter; int pips; };
    constexpr Grade kGrades[]{{0, 'C', 0}, {100, 'C', 1}, {130, 'C', 2}, {165, 'B', 0}, {205, 'B', 1}, {260, 'B', 2}, {315, 'A', 0}, {355, 'A', 1}, {390, 'A', 2}, {420, 'S', -1}};
    constexpr int kGradeCount = int(std::size(kGrades));
    int gradeOf(int rating) {
        int k = kGradeCount - 1;
        while (k > 0 && rating < kGrades[k].from) k--;
        return k;
    }

    int perfOf(const Profile::Match& m) {  // how well it went, as the combat score
        return m.isDeathmatch() ? int(200.f * float(m.kills) / float(std::max(m.deaths, 1))) : m.score;
    }

    struct MapSeen {
        std::vector<const Profile::Match*> matches;  // the newest first
        std::vector<int> ratings;                    // after each of them
        int rating = -1, perf = 0;
        float wins = 0, attacks = -1, defends = -1;  // parts of 1; -1: none
    };
    MapSeen seenOn(const Profile& me, const std::string& map) {
        MapSeen r;
        for (const Profile::Match& m : me.matches)
            if (m.map == map) r.matches.push_back(&m);
        if (r.matches.empty()) return r;
        float now = -1, won[2]{}, all[2]{};
        long perf = 0;
        r.ratings.resize(r.matches.size());
        for (size_t k = r.matches.size(); k-- > 0;) {
            const Profile::Match& m = *r.matches[k];
            const float rounds = float(std::max(m.won + m.lost, 1)), mine = float(perfOf(m)) * .75f + 180 * (m.isDeathmatch() ? float(m.isWin()) : float(m.won) / rounds);
            now = now < 0 ? mine : now + (mine - now) * .3f;
            r.ratings[k] = int(now);
            perf += perfOf(m);
            r.wins += float(m.isWin());
            if (!m.isDeathmatch()) won[m.defends] += float(m.won), all[m.defends] += rounds;
        }
        r.rating = int(now);
        r.perf = int(perf / long(r.matches.size()));
        r.wins /= float(r.matches.size());
        if (all[0] > 0) r.attacks = won[0] / all[0];
        if (all[1] > 0) r.defends = won[1] / all[1];
        return r;
    }

    std::string percent(float part) { return part < 0 ? "-" : std::to_string(int(std::lround(part * 100))) + "%"; }

    void drawGrade(const Brush& b, int grade, ImVec2 at, float tall, const HudColor& tint) {  // at: the left of the letter and its middle
        const float w = tall * .78f;
        if (grade < 0) {
            b.kit.fit(b.client.find("grade:?"), {at.x, at.y - tall / 2}, {w, tall}, tint.faded(.5f));
            return;
        }
        // the letters are in the middle of a square
        b.picture(std::string("grade:") + kGrades[grade].letter, {at.x - tall * .25f, at.y - tall * .57f}, {tall * 1.14f, tall * 1.14f}, tint);
        if (kGrades[grade].pips >= 0) b.picture("rating_" + std::to_string(kGrades[grade].pips), {at.x + tall * .52f, at.y - tall * .57f}, {tall * .57f, tall * 1.14f}, tint);
    }

    // The card with the letter: black, cut at its corners, with a line of its color under it.
    void drawGradeCard(const Brush& b, int grade, ImVec2 at, float size) {
        static constexpr unsigned kLines[]{0x8B8E8F, 0x5FD0FF, 0xF07BFF, 0xF0CB74};
        const int which = grade < 0 ? 0 : kGrades[grade].letter == 'C' ? 0 : kGrades[grade].letter == 'B' ? 1 : kGrades[grade].letter == 'A' ? 2 : 3;
        const auto p = [&](float x, float y) { return ImVec2{at.x + x * size, at.y + y * size}; };
        b.fill({p(0, .46f), p(.45f, 0), p(1, 0), p(1, .56f), p(.55f, 1), p(0, 1)}, hex(0x111214));
        for (int k = 1; k < 20; k++) {
            const float t = float(k) / 20;
            const HudColor line = hex(0xFFFFFF, .035f);
            b.line({p(t, t < .45f ? .46f - t * 1.02f : 0), p(t, t > .55f ? 1 - (t - .55f) * .98f : 1)}, line, 1);
            b.line({p(t < .46f ? .45f - t * .98f : 0, t), p(t > .56f ? 1 - (t - .56f) * 1.02f : 1, t)}, line, 1);
        }
        b.line({p(0, 1.005f), p(.545f, 1.005f), p(1, .565f)}, hex(kLines[which]), size * .034f);
        drawGrade(b, grade, p(.09f, .485f), size * .73f, hex(0xF2EEE6));
    }

    std::vector<ImVec2> hexagon(ImVec2 m, float half, float tall) {  // with a point up; half: of its width
        const float low = tall / 4;
        return {{m.x, m.y - tall / 2}, {m.x + half, m.y - low}, {m.x + half, m.y + low}, {m.x, m.y + tall / 2}, {m.x - half, m.y + low}, {m.x - half, m.y - low}};
    }

    // A white drawing in the light of the accolades: a color for each of the six sides of its middle.
    void drawLit(const Brush& b, const HudImage* g, ImVec2 m, float size, float alpha) {
        if (!g) return;
        static constexpr unsigned kSides[]{0xE6EEF0, 0xD9D2F2, 0xC6B4EC, 0xA99BE6, 0x9DBDF0, 0xC9C4F4};
        ImDrawList* l = b.art.list();
        l->PushTexture(ImTextureID(reinterpret_cast<intptr_t>(g->view.Get())));
        static constexpr ImVec2 kRim[]{{0, -.5f}, {.5f, -.5f}, {.5f, 0}, {.5f, .5f}, {0, .5f}, {-.5f, .5f}, {-.5f, 0}, {-.5f, -.5f}};
        static constexpr int kSideOf[]{0, 1, 2, 2, 3, 4, 5, 5};
        for (int k = 0; k < 8; k++) {
            const ImVec2 q[3]{{0, 0}, kRim[k], kRim[(k + 1) % 8]};
            const ImU32 color = hex(kSides[kSideOf[k]], alpha).packed();
            l->PrimReserve(3, 3);
            const ImDrawIdx first = ImDrawIdx(l->_VtxCurrentIdx);
            for (int n = 0; n < 3; n++) l->PrimWriteIdx(ImDrawIdx(first + n));
            for (const ImVec2& v : q) l->PrimWriteVtx(b.at({m.x + v.x * size, m.y + v.y * size}), {v.x + .5f, v.y + .5f}, color);
        }
        l->PopTexture();
    }

    struct MedalShown { const char *id, *name; Profile::Medal which; const char* how; };
    constexpr MedalShown kMedals[]{{"mvp", "MVP", Profile::MVP, "Win a match as its best player."}, {"masterful", "MASTERFUL", Profile::Masterful, "A combat score of 300 in a drill match."}, {"topfrag", "TOP FRAG", Profile::TopFrag, "Finish a deathmatch first, or a drill match with a kill for each round."}, {"aces", "ACES", Profile::Aces, "Five kills in one round, or in one life of a deathmatch."},
        {"clutches", "CLUTCHES", Profile::Clutches, "Win a drill match by one or two rounds."}, {"kills", "KILLS", Profile::KillsMedal, "20 kills in a match."}, {"damage", "DAMAGE", Profile::DamageMedal, "3,000 of damage in a match."}, {"trades", "TRADES", Profile::Trades, "Not in the modes there are now."},
        {"assists", "ASSISTS", Profile::Assists, "5 assists in a match."}, {"headshots", "HEADSHOTS", Profile::Headshots, "30% of headshots in a match."}, {"firstbloods", "FIRST BLOODS", Profile::FirstBloods, "The first kill of a deathmatch."}, {"plants", "SPIKE PLANTS", Profile::Plants, "Not in the modes there are now."}};

    void drawMedal(const Brush& b, const MedalShown& q, ImVec2 m, float half, float alpha) {
        b.fill(hexagon(m, half, half * 2.27f), hex(0x15181D, .95f * alpha));
        b.line(hexagon(m, half, half * 2.27f), hex(0x3A4048, .6f * alpha), 1, true);
        const auto p = hexagon(m, half, half * 2.27f);
        b.line({p[2], p[3], p[4]}, hex(0x9B8FE0, alpha), half * .05f);
        drawLit(b, b.client.find(std::string("medal:") + q.id), m, half * 1.36f, alpha);
    }

    void drawSeason(const Brush& b, ImVec2 at, float wide) {
        b.art.rect(at, {wide, 36}, hex(0x3A4249, .9f));
        const ActNow act = actNow();
        b.label(HudArt::Medium, 9.4f, {at.x + 23, at.y + 18.5f}, "V" + std::to_string(act.year % 100) + " // ACT " + act.act, hex(0xF2E5B8), Brush::Left, .1f);
        b.fill({{at.x + wide - 42, at.y + 12}, {at.x + wide - 29, at.y + 12}, {at.x + wide - 35.5f, at.y + 24}}, hex(0xC9CCCD));
    }
}

void App::clientCareer() {
    Client& c = *program.client;
    const Brush b{kit, kit.art, c.art};
    HudArt& art = kit.art;
    const HudImage* back = c.art.find("menu");
    if (c.tab == 0) {
        b.shade({0, 0}, {kit.width(), kit.height()}, hex(0x10131F), hex(0x181631));
        b.shade({0, kit.height() * .6f}, {kit.width(), kit.height() * .4f}, hex(0x181631, 0), hex(0x0E1420, .9f));
    } else art.cover(back, {0, 0}, {kit.width(), kit.height()}, {1.6f, 1.6f, 1.6f});
    switch (c.tab) {
    case 0: careerHistory(); break;
    case 1: careerRank(); break;
    case 2: careerLegacy(); break;
    case 3: careerMaps(); break;
    default: careerMedals();
    }
    c.tab = clientCrumbs("CAREER", {"CAREER", "RANK OVERVIEW", "RANK LEGACY", "MAP RATING", "ACCOLADES"}, c.tab);
    clientFrame(2);
}

void App::careerHistory() {
    Client& c = *program.client;
    const Brush b{kit, kit.art, c.art};
    HudArt& art = kit.art;
    const float tall = kit.height() - 1080;
    b.picture("card:" + c.me.card + ":S", {85, 127}, {47, 46});
    kit.border({83, 125}, {51, 50}, hex(0x8A7050));
    kit.border({84, 126}, {49, 48}, hex(0x8A7050, .7f));
    b.line({{82, 158}, {82, 176}, {135, 176}, {135, 158}}, hex(0xC9C6C0, .8f), 1.2f);
    const float name = b.label(HudArt::Bold, 15, {149, 142.5f}, c.me.name, kCream, Brush::Left, .2f);
    b.label(HudArt::Medium, 11.5f, {149, 172}, c.me.title, hex(0x8B8E8F), Brush::Left, .2f);
    if (kit.zone("edit me", {78, 120}, {100 + name, 62})) c.picksCard = true;
    b.picture("icon:copy", {158 + name, 132}, {21, 21}, hex(0xECE8E1, .8f + .2f * kit.warm()));

    // the agents that were played the most
    drawHeading(b, {81, 200}, 388, "AGENT MASTERY");
    kit.border({81, 231}, {388, 753}, hex(0x3A3F55, .7f));
    std::vector<std::pair<int, std::string>> played;
    for (const std::string& a : c.art.names("agent:"))
        if (const int level = c.me.mastery(a)) played.emplace_back(level, a);
    std::sort(played.rbegin(), played.rend());
    for (const char* other : {"Sprinter", "Gumshoe", "Vampire", "Wushu"})
        if (played.size() < 3 && std::none_of(played.begin(), played.end(), [&](const auto& q) { return q.second == other; })) played.emplace_back(0, other);
    for (size_t k = 0; k < 3 && k < played.size(); k++) {
        const auto& [level, who] = played[k];
        const ImVec2 at{85, 235 + 252.5f * float(k)}, size{380, 241};
        ImGui::PushID(int(k));
        const bool opens = kit.zone("mastery", at, size, nullptr, HudArt::GunHover, HudArt::GunSelect);
        ImGui::PopID();
        const float w = kit.warm();
        const std::string color = "agent:" + who + ":color:";
        const HudColor tint = tinted(c.art, color + "3", 0x3A2A70), line = tinted(c.art, color + "5", 0xA9F5A0);
        art.rect(at, size, kDark);
        b.across(at, {190, 174}, tint.faded(.12f), tint.faded(.6f));
        b.across({at.x + 190, at.y}, {190, 174}, tint.faded(.6f), tint.faded(.08f));
        ImDrawList* l = art.list();
        const HudImage* hero = c.art.find("portrait:" + who);
        const auto picture = [&](float from, float to, float alpha) {
            l->PushClipRect(b.at({at.x, at.y + from}), b.at({at.x + size.x, at.y + to}), true);
            if (hero) {
                const float width = 960 * (1 + .02f * w), height = width * hero->h / hero->w;
                art.image(hero, {at.x + 190 - width / 2, at.y + 85 - height * .21f}, {width, height}, {1, 1, 1, alpha});
            }
            l->PopClipRect();
        };
        picture(0, 173, 1);
        b.across({at.x, at.y + 176}, {size.x, 65}, tinted(c.art, color + "4", 0x2A1F55), tint.faded(.75f));
        picture(176, 241, .12f);
        art.rect({at.x, at.y + 173}, {size.x, 2}, line);
        b.fill({{at.x + 353, at.y + 170}, {at.x + 380, at.y + 170}, {at.x + 380, at.y + 175}, {at.x + 349, at.y + 175}}, line);
        kit.border(at, size, hex(0x7C8A92, .55f + .45f * w));
        clientMastery({at.x + 32, at.y + 208}, 24.5f, level, line, 11.5f);
        b.label(HudArt::Title, 24, {at.x + 65, at.y + 208.5f}, upper(c.art.text("agent:" + who)), kCream);
        if (opens) c.agent = who, c.power = -1, c.go(Client::Agents, time);
    }

    // the matches
    drawHeading(b, {501, 200}, 860, "MATCH HISTORY");
    kit.border({501, 231}, {860, 753 + tall}, hex(0x3A3F55, .7f));
    art.rect({505, 235}, {852, 42}, hex(0x1A1E28, .8f));
    std::vector<std::string> kinds{"ALL MODES"};
    std::vector<int> modes{-1};
    for (size_t k = 0; k < Client::kModes.size(); k++)
        if (!Client::kModes[k].place) kinds.push_back(Client::kModes[k].name), modes.push_back(int(k));
    c.filter = std::min(c.filter, int(kinds.size()) - 1);
    if (kit.zone("kind", {509, 240}, {296, 32})) c.filter = (c.filter + 1) % int(kinds.size());
    art.rect({509, 240}, {296, 32}, hex(0x343843, .95f));
    if (const float w = kit.warm(); w > .01f) art.rect({509, 240}, {296, 32}, hex(0xECE8E1, .1f * w));
    b.label(HudArt::Medium, 9.5f, {532, 256.5f}, kinds[size_t(c.filter)], hex(0xF2E5B8), Brush::Left, .2f);
    b.fill({{762, 251}, {776, 251}, {769, 261}}, hex(0xC9CCCD));
    static bool onlyBest = false;
    if (kit.zone("best", {1080, 240}, {255, 32})) onlyBest = !onlyBest;
    const float on = kit.glide("best", onlyBest ? 1.f : 0.f, 16);
    b.fill({{1083, 256}, {1093, 245.5f}, {1117, 245.5f}, {1127, 256}, {1117, 266.5f}, {1093, 266.5f}}, hex(0x0F2229));
    b.line({{1083, 256}, {1093, 245.5f}, {1117, 245.5f}, {1127, 256}, {1117, 266.5f}, {1093, 266.5f}}, kCream, 1.3f, true);
    b.diamond({1095 + 20 * on, 256}, 7.5f, on > .5f ? kGreen : hex(0x6B8087));
    b.label(HudArt::Medium, 9.2f, {1333, 256.5f}, "SHOW ONLY WINS", kCream, Brush::Right, .1f);

    std::vector<const Profile::Match*> shown;
    for (const Profile::Match& q : c.me.matches)
        if ((!c.filter || q.kind() == modes[size_t(c.filter)]) && (!onlyBest || q.isWin())) shown.push_back(&q);
    const float end = 983 + tall;
    if (shown.empty()) b.label(HudArt::Medium, 12, {931, 560}, "Your matches will be here.", hex(0xECE8E1, .5f), Brush::Middle);
    kit.beginArea("matches", {505, 283}, {846, end - 283});
    for (size_t k = 0; k < shown.size(); k++) {
        const Profile::Match& q = *shown[k];
        const ImVec2 at{505, kit.areaTop() + 78 * float(k)};
        constexpr float kWide = 835, kTall = 74;
        if (!kit.shows(at.y, kTall)) continue;
        ImGui::PushID(int(k));
        const bool opens = kit.zone("match", at, {kWide, kTall}, nullptr, HudArt::MenuHover, HudArt::MenuClick);
        ImGui::PopID();
        const float w = kit.warm();
        const bool win = q.isWin(), draw = q.won == q.lost;
        const unsigned tint = draw ? 0x8FA3AD : win ? 0x22C795 : 0xFF4655, ground = draw ? 0x2A3238 : win ? 0x0A2A28 : 0x38141B;
        art.rect(at, {kWide, kTall}, hex(ground, .97f));
        const HudImage* place = art.find("mode:" + q.map);
        b.cut(place, {{{at.x + 585, at.y}, {.2f, .38f}, 0}, {{at.x + 700, at.y}, {.5f, .38f}, .62f}, {{at.x + 700, at.y + kTall}, {.5f, .72f}, .62f}, {{at.x + 585, at.y + kTall}, {.2f, .72f}, 0}});
        b.cut(place, {{{at.x + 700, at.y}, {.5f, .38f}, .62f}, {{at.x + kWide, at.y}, {.85f, .38f}, .3f}, {{at.x + kWide, at.y + kTall}, {.85f, .72f}, .3f}, {{at.x + 700, at.y + kTall}, {.5f, .72f}, .62f}});
        art.rect({at.x + 585, at.y}, {kWide - 585, kTall}, hex(ground, .35f));
        if (w > .01f) art.rect(at, {kWide, kTall}, hex(0xFFFFFF, .07f * w));
        art.rect(at, {3.5f, kTall}, hex(tint));
        art.image(art.find("face:" + q.agent), {at.x + 1, at.y}, {kTall, kTall});
        b.picture(std::string("mode:") + Client::kModes[size_t(q.kind())].id, {at.x + 106, at.y + 15}, {44, 44});
        b.label(HudArt::Medium, 9.8f, {at.x + 176, at.y + 19.5f}, "KDA", hex(0xECE8E1, .45f), Brush::Left, .2f);
        b.label(HudArt::Medium, 11.3f, {at.x + 176, at.y + 37.5f}, std::to_string(q.kills) + " / " + std::to_string(q.deaths) + " / " + std::to_string(q.assists), kCream, Brush::Left, .4f);
        const std::string score = std::to_string(q.score);
        const float sw = art.measure(HudArt::Bold, 7.5f, score).x;
        art.rect({at.x + 176, at.y + 49}, {42 + sw, 15}, hex(0xFFFFFF, .07f));
        b.label(HudArt::Medium, 7.5f, {at.x + 180, at.y + 56.5f}, "SCORE", hex(0xECE8E1, .6f), Brush::Left, .1f);
        b.label(HudArt::Bold, 7.5f, {at.x + 214, at.y + 56.5f}, score, kCream);
        const float m = at.x + 419;
        b.label(HudArt::Medium, 14.5f, {m, at.y + 29}, draw ? "DRAW" : win ? "VICTORY" : "DEFEAT", hex(tint), Brush::Middle, .5f);
        const std::string won = std::to_string(q.won), lost = std::to_string(q.lost);
        const float a = art.measure(HudArt::Medium, 11.3f, won + "-").x, z = art.measure(HudArt::Medium, 11.3f, lost).x, left = m - (a + z) / 2;
        b.label(HudArt::Medium, 11.3f, {left, at.y + 49}, won + "-", win ? hex(0x5FD9BC) : kCream);
        b.label(HudArt::Medium, 11.3f, {left + a, at.y + 49}, lost, win ? kCream : hex(0xE0566A));
        float note = at.x + 794;
        if (q.isBest()) note -= b.label(HudArt::Medium, 10.7f, {note, at.y + 37.5f}, win ? "MATCH MVP" : "TEAM MVP", win ? hex(0xF0CB74) : kCream, Brush::Right, .1f) + 18;
        if (q.change) {
            // what it did to the rank
            b.label(HudArt::Medium, 10.7f, {note, at.y + 46}, (q.change >= 0 ? "+" : "") + std::to_string(q.change) + " RR", q.change >= 0 ? hex(0x5FD9BC) : hex(0xE0566A), Brush::Right, .1f);
            b.picture("rank:" + std::to_string(q.rank), {note - 31, at.y + 8}, {30, 30});
        }
        kit.border({at.x + 799, at.y + 6}, {32, 62}, hex(0xECE8E1, .5f + .5f * w));
        art.rect({at.x + 800, at.y + 7}, {30, 60}, hex(0x0F1418, .6f));
        b.line({{at.x + 811, at.y + 30}, {at.x + 819, at.y + 37.5f}, {at.x + 811, at.y + 45}}, kCream, 2);
        if (opens) c.result = q, c.resultAt = -1;
    }
    kit.endArea(float(shown.size()) * 78);

    // the rank
    const int rank = c.me.ranked.rank();
    drawHeading(b, {1393, 200}, 388, "COMPETITIVE");
    b.picture("icon:info", {1763, 202}, {18, 18}, hex(0xC9CCCD));
    const ImVec2 at{1397, 235}, size{380, 529};
    kit.border({1393, 231}, {388, 537}, hex(0x3A3F55, .7f));
    if (kit.zone("rank", at, size, nullptr, HudArt::GunHover, HudArt::GunSelect)) c.tab = 1;
    const float w = kit.warm();
    b.shade(at, {size.x, size.y * .55f}, hex(metalOf(rank), .38f), hex(metalOf(rank), .06f));
    b.shade({at.x, at.y + size.y * .55f}, {size.x, size.y * .45f}, hex(0x141B22, .9f), hex(0x101922, .97f));
    b.shade({at.x, at.y}, {size.x, size.y * .55f}, hex(0x141B22, .35f), hex(0x141B22, .9f));
    kit.border(at, size, hex(0x8B8678, .55f + .45f * w));
    for (const float s : {-1.f, 1.f})
        b.line({{1587 + s * 155, 325}, {1587 + s * 143.5f, 338}, {1587 + s * 143.5f, 636}, {1587 + s * 155, 649}}, hex(0xC9C6C0, .28f), 1.2f);
    b.picture("rank:" + std::to_string(rank), {1587 - 75.5f, 439 - 75.5f}, {151, 151});
    b.label(HudArt::Title, 31, {1587, 553}, Ranked::name(rank), kCream, Brush::Middle);
    const Ranked& r = c.me.ranked;
    const float part = r.isPlaced() ? std::min(float(r.inRank()) / 100, 1.f) : float(r.played) / Ranked::kPlacements;
    art.list()->AddRectFilled(b.at({1485, 586.5f}), b.at({1689, 593}), hex(0x1F5A4D).packed(), 3 * art.unit());
    if (part > 0) art.rect({1488, 588}, {198 * part, 3.5f}, hex(0x2BE0AC));
    b.label(HudArt::Medium, 10.7f, {1596, 605.5f}, r.isPlaced() ? std::to_string(r.inRank()) + "/100" : "PLACEMENT " + std::to_string(r.played) + "/" + std::to_string(Ranked::kPlacements), kCream, Brush::Middle, .2f);
    art.rect({1542, 705}, {96, 2.5f}, hex(0x6B6F70));
    for (const float x : {1531.f, 1643.f}) art.rect({x, 704.5f}, {6, 3}, kCream);

    drawHeading(b, {1393, 779}, 388, "PREMIER HUB");
    kit.border({1393, 810}, {388, 174}, hex(0x3A3F55, .7f));
    const ImVec2 q{1397, 814}, z{380, 166};
    const bool premier = kit.zone("premier hub", q, z, nullptr, HudArt::GunHover, HudArt::GunSelect);
    b.across(q, z, hex(0x0A0A08), hex(0x1F1C12));
    b.diamond({1702, 897}, 82, hex(0x2B281C, .9f));
    b.fill({{1702, 815}, {1777, 890}, {1777, 905}, {1702, 979}}, hex(0x35321F, .6f));
    b.line({{1642, 814}, {1561, 897}, {1642, 980}}, hex(0x4A442B, .8f), 5);
    kit.border(q, z, hex(0x8B8678, .55f + .45f * kit.warm()));
    b.label(HudArt::Medium, 15, {1417, 890}, "No team", kCream, Brush::Left, .4f);
    b.label(HudArt::Medium, 10.7f, {1417, 911}, "#" + c.me.tag, hex(0x6B7780), Brush::Left, .2f);
    b.picture("nav:premier", {1662, 857}, {80, 80}, hex(0xB9B6AE));
    if (premier) c.tell("Premier is played by teams: here you play alone.", time);
}

void App::careerRank() {
    Client& c = *program.client;
    const Brush b{kit, kit.art, c.art};
    HudArt& art = kit.art;
    const Ranked& r = c.me.ranked;
    const float m = 931;
    const ActNow act = actNow();
    // the lines at both sides
    for (const float s : {-1.f, 1.f})
        for (const float off : {0.f, 41.f, 86.f, 131.f})
            b.line({{m + s * (165 + off), 86}, {m + s * (125 + off), 180 + off * .2f}, {m + s * (125 + off), 290 - off * .1f}, {m + s * (350 + off), 720}, {m + s * (420 + off), 755}}, hex(0x6F8FA5, .1f), 1.5f);

    drawSeason(b, {81, 145}, 435);
    drawHeading(b, {81, 200}, 435, "COMPETITIVE REWARD");
    drawPanel(b, {81, 232}, {435, 753}, hex(0x1C2A33, .6f), .22f);
    const int best = r.bestRank();
    if (best < 3) b.label(HudArt::Medium, 11.5f, {299, 608}, "Data not available", hex(0xECE8E1, .45f), Brush::Middle, .3f);
    else {
        // what the best rank of the act leaves
        b.picture("legacy_back", {299 - 110, 560 - 110}, {220, 220}, hex(0xFFFFFF, .6f));
        b.picture("legacy:" + [&] { std::string d = Ranked::division(best); for (size_t k = 1; k < d.size(); k++) d[k] = char(std::tolower(d[k])); return d; }(), {299 - 75, 560 - 75}, {150, 150});
        b.label(HudArt::Title, 24, {299, 690}, Ranked::division(best) + " BUDDY", kCream, Brush::Middle);
        b.label(HudArt::Medium, 10.5f, {299, 722}, "At the end of the act", hex(0xECE8E1, .5f), Brush::Middle, .2f);
    }

    b.label(HudArt::Medium, 10.7f, {m, 156}, "V" + std::to_string(act.year % 100) + " // ACT " + act.act, hex(0x6B7780), Brush::Middle, .2f);
    b.label(HudArt::Medium, 12.8f, {m, 177}, "ENDS IN " + std::to_string(act.days) + (act.days == 1 ? " DAY" : " DAYS"), kCream, Brush::Middle);

    // the triangle: one for each match won, with the rank it was won at, the best ones first
    const int wins = int(c.me.wins.size()), border = borderOf(wins);
    const float size = 512;
    b.picture("act:" + std::to_string(border), {m - size / 2, 432.5f - size / 2}, {size, size});
    std::string sorted = c.me.wins;
    std::sort(sorted.rbegin(), sorted.rend());
    size_t n = 0;
    constexpr float kHigh = 38.6f, kHalf = 22.2f, kTop = 302;
    for (int row = 0; row < 7; row++)
        for (int k = 0; k < 2 * row + 1 && n < sorted.size(); k++, n++) {
            const int rank = std::clamp(sorted[n] - 'a', 3, 27);
            const float x = m + kHalf * float(k - row), y = kTop + kHigh * float(row);
            const bool up = k % 2 == 0;
            b.picture("win:" + std::to_string(rank) + (up ? ":up" : ":down"), {x - kHalf + 1, y + 1}, {2 * kHalf - 2, kHigh - 2});
        }

    const int top = sorted.empty() ? r.rank() : sorted[0] - 'a';
    const std::string name = Ranked::name(top);
    b.label(HudArt::Title, 44, {m, 715}, name, hex(metalOf(top)), Brush::Middle);
    const float half = art.measure(HudArt::Title, 44, name).x / 2;
    kit.zone("about the act", {m + half + 22, 698}, {28, 28}, nullptr, HudArt::Silent, HudArt::Silent);
    b.picture("icon:info", {m + half + 25, 701}, {21, 21}, hex(0xC9CCCD));
    kit.tip("One triangle for each match won this act, with the rank you had.");
    b.label(HudArt::Medium, 11.5f, {m, 758}, "BORDER LEVEL REACHED: " + std::to_string(border), kCream, Brush::Middle, .1f);
    const int from = kBorders[border], to = kBorders[std::min(border + 1, 5)];
    const float part = border == 5 ? 1.f : float(wins - from) / float(to - from);
    art.list()->AddRectFilled(b.at({m - 193, 775.5f}), b.at({m + 193, 782.5f}), hex(0x46517A).packed(), 3 * art.unit());
    if (part > 0) art.rect({m - 190, 777}, {380 * part, 4}, kCream);
    b.label(HudArt::Medium, 9.2f, {m - 205, 779}, "LVL " + std::to_string(border), hex(0x8B8E8F), Brush::Right, .1f);
    if (border < 5) {
        b.label(HudArt::Medium, 9.2f, {m + 204, 779}, "LVL " + std::to_string(border + 1), kCream, Brush::Left, .1f);
        b.label(HudArt::Medium, 9.2f, {m, 799.5f}, std::to_string(to - wins) + (to - wins == 1 ? " win" : " wins") + " to go for next border level", hex(0x1FE0B0), Brush::Middle, .2f);
    }
    if (kit.zone("shows rank", {m - 192, 935}, {385, 50})) c.me.showsRank = !c.me.showsRank, saveProfile();
    art.rect({m - 192, 935}, {385, 50}, hex(0x3A4770, .45f + .2f * kit.warm()));
    art.rect({m - 192, 935}, {50, 50}, hex(0x6B7488, .6f));
    if (c.me.showsRank) b.picture("icon:check", {m - 185, 942}, {36, 36});
    else b.diamond({m - 167, 960}, 14, hex(0xC9CCCD), 1.5f);
    b.label(HudArt::Medium, 11.5f, {m - 127, 961}, "Show my best Rank on my Player Card", kCream, Brush::Left, .2f);

    // the details
    art.rect({1346, 145}, {435, 35}, hex(0x3A4249, .9f));
    b.label(HudArt::Medium, 10.7f, {1361, 163}, "ACT RANK DETAILS", kCream, Brush::Left, .1f);
    b.picture("icon:info", {1723, 150}, {26, 26}, kCream);
    drawHeading(b, {1346, 201}, 435, "CURRENT RANK");
    b.label(HudArt::Medium, 10.7f, {1759, 211.5f}, r.isPlaced() ? std::to_string(r.inRank()) + " RR" : "PLACEMENT", hex(0x8B8E8F), Brush::Right, .1f);
    for (int k = 0; k < 3; k++) {
        static constexpr float kBars[]{5, 10, 3};
        art.rect({1766 + 4.5f * float(k), 216 - kBars[k]}, {3, kBars[k]}, hex(0x8B8E8F));
    }
    drawPanel(b, {1346, 234}, {435, 213}, hex(0x24323C, .55f), .22f);
    b.picture("overview_lines", {1346 + 30, 240}, {375, 60}, hex(0xFFFFFF, .25f));
    b.picture("rank:" + std::to_string(r.rank()), {1446, 308}, {64, 64});
    b.label(HudArt::Medium, 15.5f, {1523, 342}, Ranked::name(r.rank()), kCream, Brush::Left, .4f);
    drawHeading(b, {1346, 467}, 435, "ACCOLADES EARNED");
    drawPanel(b, {1346, 500}, {435, 216}, hex(0x24323C, .55f), .22f);
    if (kit.zone("accolades", {1346, 500}, {435, 216}, nullptr, HudArt::GunHover, HudArt::GunSelect)) c.tab = 4;
    ImDrawList* l = art.list();
    l->PushClipRect(b.at({1350, 504}), b.at({1777, 712}), true);
    for (int row = 0; row < 3; row++)
        for (int k = 0; k < 5; k++) {
            const float x = 1376 + 94 * float(k) + (row % 2 ? 0 : 47), y = 532 + 75.5f * float(row);
            if (row == 1 && k > 0 && k < 4) continue;
            b.line(hexagon({x, y}, 33, 75), hex(0x8FA3AD, .25f), 1.3f, true);
        }
    l->PopClipRect();
    std::vector<const MedalShown*> most;
    for (const MedalShown& q : kMedals)
        if (c.me.medals[q.which] > 0 && most.size() < 3) most.push_back(&q);
    for (size_t k = 0; k < most.size(); k++) drawMedal(b, *most[k], {1563.5f + 94 * (float(k) - float(most.size() - 1) / 2), 607.5f}, 34, 1);
    long all = 0;
    for (const long k : c.me.medals) all += k;
    const float number = b.label(HudArt::Bold, 11, {1765, 692}, std::to_string(all), kCream, Brush::Right);
    b.label(HudArt::Medium, 11, {1760 - number, 692}, "ACCOLADES", hex(0x8B8E8F), Brush::Right, .1f);

    drawHeading(b, {1346, 736}, 435, "BEST MAP");
    std::pair<int, std::string> bestMap{-1, ""};
    for (const Profile::Match& q : c.me.matches) bestMap = std::max(bestMap, {seenOn(c.me, q.map).rating, q.map});
    const ImVec2 at{1346, 768}, z{435, 217};
    art.cover(art.find("mode:" + bestMap.second), at, z, {.34f, .38f, .48f});
    b.picture("rating_lines", at, {435, 217}, hex(0xFFFFFF, .1f));
    drawPanel(b, at, z, hex(0x24324A, .25f), .22f);
    if (kit.zone("best map", at, z, nullptr, HudArt::GunHover, HudArt::GunSelect)) c.tab = 3;
    if (bestMap.first < 0) b.label(HudArt::Medium, 11.5f, {1563, 876}, "Data not available", hex(0xECE8E1, .45f), Brush::Middle, .3f);
    else {
        b.label(HudArt::Title, 31, {1546, 862}, mapTitle(std::wstring(bestMap.second.begin(), bestMap.second.end())), kCream, Brush::Right);
        b.label(HudArt::Medium, 15.5f, {1546, 895}, std::to_string(bestMap.first), hex(0xECE8E1, .85f), Brush::Right, .2f);
        drawGradeCard(b, gradeOf(bestMap.first), {1564, 829}, 92);
    }
}

void App::careerLegacy() {
    Client& c = *program.client;
    const Brush b{kit, kit.art, c.art};
    const Ranked& r = c.me.ranked;
    const float m = 931;
    const ActNow act = actNow();
    const HudColor line = hex(0x9FB4C4, .22f);
    for (int k = 0; k < 3; k++) {
        const float q = float(k);
        b.line({{m - 695 + 42 * q, 86}, {m - 582 + 22 * q, 203 - 25 * q + 8}, {m - 540 + 22 * q, 230 - 25 * q}, {m + 540 - 22 * q, 230 - 25 * q}, {m + 582 - 22 * q, 203 - 25 * q + 8}, {m + 695 - 42 * q, 86}}, line, 1.5f);
        b.line({{m - 760 + 30 * q, 860 + 14 * q}, {m - 582 + 22 * q, 687 + 25 * q}, {m - 540 + 22 * q, 669 + 25 * q}, {m + 540 - 22 * q, 669 + 25 * q}, {m + 582 - 22 * q, 687 + 25 * q}, {m + 760 - 30 * q, 860 + 14 * q}}, line, 1.5f);
    }
    for (const float y : {224.f, 669.f}) b.fill({{m - 103, y}, {m + 103, y}, {m + 99, y + 5}, {m - 99, y + 5}}, hex(0x3A4A56));
    b.label(HudArt::Title, 60, {676, 391}, "V" + std::to_string(act.year % 100) + " // ACT " + act.act, kCream, Brush::Right);
    static constexpr const char* kAbout[]{"The Rank Legacy counter tracks how many", "matches you've won in each rank. Every", "match you win with a rank adds one to it,", "from the first to the last."};
    for (int k = 0; k < 4; k++) b.label(HudArt::Regular, 10.7f, {676, 443 + 18 * float(k)}, kAbout[k], hex(0x8B979F), Brush::Right, .4f);
    b.picture("rank:" + std::to_string(r.rank()), {m - 150, 395 - 150}, {300, 300});
    b.label(HudArt::Medium, 11.5f, {m, 585}, "CURRENT RANK", hex(0x8B979F), Brush::Middle, .2f);
    b.label(HudArt::Title, 46, {m, 626}, Ranked::name(r.rank()), kCream, Brush::Middle);
    b.label(HudArt::Medium, 11.5f, {m, 747}, "LIFETIME RANKS EARNED", hex(0x8B979F), Brush::Middle, .2f);
    std::map<int, int> earned;  // division -> matches won in it
    for (const char w : c.me.wins) earned[(std::clamp(w - 'a', 3, 27) - 3) / 3]++;
    if (earned.empty()) b.label(HudArt::Medium, 11.5f, {m, 830}, "Win a match with a rank to start it.", hex(0xECE8E1, .45f), Brush::Middle, .2f);
    float x = m - 130 * float(int(earned.size()) - 1) / 2;
    for (const auto& [division, times] : earned) {
        std::string d = Ranked::division(3 + division * 3), file = d;
        for (size_t k = 1; k < file.size(); k++) file[k] = char(std::tolower(file[k]));
        b.picture("legacy_back", {x - 44, 824 - 44}, {88, 88}, hex(0xFFFFFF, .8f));
        b.picture("legacy:" + file, {x - 37, 824 - 37}, {74, 74});
        b.fill({{x + 30, 845}, {x + 35, 840.5f}, {x + 59, 840.5f}, {x + 59, 859.5f}, {x + 30, 859.5f}}, kCream);
        b.label(HudArt::Bold, 10, {x + 44.5f, 850.5f}, std::to_string(times), kDark, Brush::Middle);
        b.label(HudArt::Medium, 13, {x, 893}, d, kCream, Brush::Middle, .1f);
        x += 130;
    }
}

void App::careerMaps() {
    Client& c = *program.client;
    const Brush b{kit, kit.art, c.art};
    HudArt& art = kit.art;
    static constexpr const char* kMaps[]{"Infinity", "Ascent", "Duality", "Foxtrot", "Rook", "Canyon", "Triad", "Port", "Jam", "Pitt", "Bonsai", "Plummet", "Juliett"};
    constexpr int kCount = int(std::size(kMaps));
    const float more = kit.height() - 1080;
    drawSeason(b, {81, 145}, 340);
    c.place = std::clamp(c.place, 0, kCount - 1);
    const std::string map = kMaps[c.place];
    const auto titleOf = [](const std::string& q) { return mapTitle(std::wstring(q.begin(), q.end())); };

    const ImVec2 main{446, 145}, whole{1335, 424};
    b.shade({0, 86}, {kit.width(), 480}, hex(0x0F1923, 0), hex(0x0F1923, .2f));
    art.cover(art.find("mode:" + map), main, whole, {.035f, .05f, .07f});
    const HudImage* lines = c.art.find("rating_lines");
    art.list()->PushClipRect(b.at(main), b.at({main.x + 620, main.y + whole.y}), true);
    for (const float x : {0.f, 424.f}) art.image(lines, {main.x + x, main.y}, {424, 424}, hex(0xFFFFFF, x > 0 ? .05f : .12f));
    art.list()->PopClipRect();
    drawPanel(b, main, whole, hex(0x17222C, .35f), .25f);

    kit.beginArea("maps", {81, 189}, {352, 797 + more});
    for (int k = 0; k < kCount; k++) {
        const ImVec2 at{81, kit.areaTop() + 115 * float(k)}, size{340, 107};
        if (!kit.shows(at.y, size.y)) continue;
        ImGui::PushID(k);
        const bool chosen = kit.zone("map", at, size, nullptr, HudArt::GunHover, HudArt::GunSelect), is = k == c.place;
        ImGui::PopID();
        const float w = kit.warm(), light = is ? .75f : .045f + .2f * w;
        art.cover(art.find(std::string("mode:") + kMaps[k]), at, size, {light, light, light});
        b.across(at, {200, size.y}, hex(0x0F1923, .88f), hex(0x0F1923, 0));
        kit.border(at, size, hex(0x8B979F, is ? 1.f : .3f + .5f * w));
        b.label(HudArt::Medium, 11.5f, {at.x + 16, at.y + 54}, titleOf(kMaps[k]), kCream, Brush::Left, .1f);
        const int rating = seenOn(c.me, kMaps[k]).rating;
        drawGrade(b, rating < 0 ? -1 : gradeOf(rating), {at.x + 288, at.y + 54}, 35, hex(0xECE8E1, is ? 1.f : .9f));
        if (chosen) c.place = k;
    }
    kit.endArea(115 * float(kCount) - 8);

    const MapSeen seen = seenOn(c.me, map);
    const int grade = seen.rating < 0 ? -1 : gradeOf(seen.rating);
    drawGradeCard(b, grade, {676, 227}, 171);
    b.label(HudArt::Medium, 11, {989, 240.5f}, "RATING", kCream, Brush::Right, .1f);
    b.picture("icon:info", {1007, 231}, {18, 18}, hex(0xA9B0B4));
    b.across({890, 252}, {195, 1}, hex(0xECE8E1, 0), hex(0xECE8E1, .6f));
    b.across({890, 377}, {195, 1}, hex(0xECE8E1, .1f), hex(0xECE8E1, .6f));
    b.label(HudArt::Title, 94, {987, 315}, seen.rating < 0 ? "-" : std::to_string(seen.rating), hex(0xF2EEE6), Brush::Middle);

    // the ruler, from this grade to the one after the next
    if (grade >= 0) {
        const int from = kGrades[grade].from, next = grade + 1 < kGradeCount ? kGrades[grade + 1].from : from + 60, after = grade + 2 < kGradeCount ? kGrades[grade + 2].from : -1;
        const auto place = [&](float v) { return 672 + 345 * (v - float(from)) / float(next - from); };
        for (int k = 0; k <= 62; k++) {
            const float x = 672 + 7 * float(k), tall = k % 5 == 0 ? 20.f : 10.f, fade = std::clamp(std::min(float(k) / 6, float(62 - k) / 6), 0.f, 1.f);
            art.rect({x, 475 - tall}, {1.2f, tall}, hex(0xECE8E1, .5f * fade));
        }
        const float x = std::clamp(place(float(seen.rating)), 690.f, 1080.f);
        b.across({650, 485.5f}, {x - 15 - 650, 1}, hex(0xECE8E1, 0), hex(0xECE8E1, .4f));
        b.line({{x - 15, 486}, {x - 7, 479}}, hex(0xECE8E1, .4f), 1);
        b.line({{x + 7, 479}, {x + 15, 486}}, hex(0xECE8E1, .4f), 1);
        b.across({x + 15, 485.5f}, {1115 - x - 15, 1}, hex(0xECE8E1, .4f), hex(0xECE8E1, 0));
        b.shade({x - .7f, 445}, {1.4f, 36}, hex(0xECE8E1, 0), hex(0xECE8E1, .9f));
        b.fill({{x, 480}, {x + 3.5f, 484}, {x - 3.5f, 484}}, hex(0xFFFFFF));
        const auto mark = [&](int k, float at, bool beyond) {
            drawGrade(b, k, {at - 22, 430.5f}, 17, kCream);
            b.label(HudArt::Medium, 9.5f, {at + 1, 430.5f}, std::to_string(kGrades[k].from), hex(0xA9B0B4), Brush::Left, .1f);
            if (beyond) b.fill({{at + 20, 446}, {at + 25, 449}, {at + 20, 452}}, hex(0xA9B0B4));
            else b.fill({{at - 3, 447}, {at + 3, 447}, {at, 452}}, hex(0xA9B0B4));
        };
        mark(grade, 672, false);
        if (grade + 1 < kGradeCount) mark(grade + 1, 1017, false);
        if (after > 0) mark(grade + 2, 1106, true);
    }

    const auto box = [&](ImVec2 at, ImVec2 size, const char* name, const std::string& value) {
        drawPanel(b, at, size, hex(0x26333D, .5f), .2f);
        b.label(HudArt::Medium, 11, {at.x + size.x / 2, at.y + 60}, name, kCream, Brush::Middle, .1f);
        b.label(HudArt::Medium, 15.5f, {at.x + size.x / 2, at.y + 87.5f}, value, kCream, Brush::Middle, .2f);
    };
    const bool any = !seen.matches.empty();
    box({1293, 174}, {225, 148}, "OVERALL WIN RATE", any ? percent(seen.wins) : "-");
    box({1527, 174}, {225, 148}, "AVG PERF SCORE", any ? std::to_string(seen.perf) : "-");
    box({1293, 333}, {225, 148}, "ATK WIN RATE", percent(seen.attacks));
    box({1527, 333}, {225, 148}, "DEF WIN RATE", percent(seen.defends));
    drawPanel(b, {1293, 492}, {459, 47}, hex(0x26333D, .5f), .2f);
    b.label(HudArt::Medium, 11.2f, {1522, 516.5f}, !any ? "PLAY HERE TO GET A GRADE" : grade + 1 < kGradeCount ? std::to_string(kGrades[grade + 1].from - seen.rating) + " PTS TO NEXT GRADE" : "BEST GRADE",
        kCream, Brush::Middle, .1f);

    // the map seen from above
    drawPanel(b, {446, 586}, {403, 399}, hex(0x101B2B, .8f), .25f);
    for (int k = 1; k < 34; k++) {
        art.rect({449 + 12 * float(k), 589}, {1, 393}, hex(0x6F8FC0, .05f));
        if (k < 33) art.rect({449, 589 + 12 * float(k)}, {397, 1}, hex(0x6F8FC0, .05f));
    }
    kit.fit(c.art.find("minimap:" + map), {488, 626}, {320, 320}, hex(0xC9CCCD, .85f));
    if (kit.zone("walk", {781, 918}, {51, 51})) {
        if (std::any_of(mapNames.begin(), mapNames.end(), [&](const auto& q) { return textOf(q.first) == map; })) return go(std::wstring(map.begin(), map.end()));
        c.tell("This map was not read from your VALORANT yet.", time);
    }
    art.rect({781, 918}, {51, 51}, hex(0x0F1923, .9f));
    kit.border({781, 918}, {51, 51}, hex(0x6F7F87, .9f + .1f * kit.warm()));
    b.picture("icon:inspect", {793, 930}, {27, 27}, kCream);

    // with whom
    drawPanel(b, {866, 586}, {199, 399}, hex(0x101B2B, .8f), .25f);
    art.rect({869, 589}, {193, 33}, hex(0x3A4650, .8f));
    b.label(HudArt::Medium, 9.3f, {965, 605.5f}, "YOUR TOP AGENTS", kCream, Brush::Middle, .1f);
    std::map<std::string, int> with;
    for (const Profile::Match* q : seen.matches) with[q->agent]++;
    std::vector<std::pair<int, std::string>> most;
    for (const auto& [a, times] : with) most.emplace_back(times, a);
    std::sort(most.rbegin(), most.rend());
    for (size_t k = 0; k < 3; k++) {
        const ImVec2 at{869, 623 + 120 * float(k)}, size{193, 118};
        if (k >= most.size()) {
            art.rect(at, size, hex(0x17222C, .8f));
            continue;
        }
        const std::string& a = most[k].second;
        b.shade(at, size, tinted(c.art, "agent:" + a + ":color:3", 0x35404A), tinted(c.art, "agent:" + a + ":color:1", 0x26303A));
        const HudImage* face = art.find("face:" + a);
        b.cut(face, {{at, {.04f, .2f}}, {{at.x + size.x, at.y}, {.96f, .2f}}, {{at.x + size.x, at.y + size.y}, {.96f, .763f}}, {{at.x, at.y + size.y}, {.04f, .763f}}});
        b.across(at, {120, size.y}, hex(0x0F1923, .4f), hex(0x0F1923, 0));
        b.label(HudArt::Title, 32, {at.x + 12, at.y + 89}, upper(c.art.text("agent:" + a)), kCream);
    }

    // and how each match went
    drawPanel(b, {1081, 586}, {700, 399}, hex(0x101B2B, .8f), .25f);
    art.rect({1084, 589}, {694, 32}, hex(0x3A4650, .8f));
    static constexpr std::pair<const char*, float> kColumns[]{{"RATING", 1262}, {"PERF SCORE", 1409}, {"ATK WR", 1556}, {"DEF WR", 1703}};
    for (const auto& [name, x] : kColumns) b.label(HudArt::Medium, 9.3f, {x, 605.5f}, name, kCream, Brush::Middle, .1f);
    size_t bestOne = 0;
    for (size_t k = 1; k < seen.matches.size() && k < 6; k++)
        if (perfOf(*seen.matches[k]) > perfOf(*seen.matches[bestOne])) bestOne = k;
    float y = 623.5f;
    for (size_t k = 0; k < seen.matches.size() && k < 6; k++) {
        const Profile::Match& q = *seen.matches[k];
        const bool win = q.isWin(), top = k == bestOne;
        art.rect({1085, y}, {692, 48}, win ? hex(0x1C4A4B, .95f) : hex(0x3D2430, .95f));
        if (top) b.across({1085, y}, {330, 48}, hex(0xC8A95E, .75f), hex(0xC8A95E, 0));
        b.cut(art.find("face:" + q.agent), {{{1085, y}, {0, .28f}}, {{1188, y}, {1, .28f}}, {{1188, y + 48}, {1, .745f}}, {{1085, y + 48}, {0, .745f}}});
        const int change = seen.ratings[k] - (k + 1 < seen.ratings.size() ? seen.ratings[k + 1] : seen.ratings[k]);
        const std::string value = std::to_string(seen.ratings[k]), moved = "(" + std::string(change >= 0 ? "+" : "") + std::to_string(change) + ")";
        const float wide = art.measure(HudArt::Medium, 10, value + " " + moved).x, left = 1262 - wide / 2;
        b.label(HudArt::Medium, 10, {left, y + 24.5f}, value, kCream, Brush::Left);
        b.label(HudArt::Medium, 10, {left + wide, y + 24.5f}, moved, change >= 0 ? hex(0x2BE0AC) : hex(0xE0566A), Brush::Right);
        b.label(HudArt::Medium, 10, {1409, y + 24.5f}, std::to_string(perfOf(q)), kCream, Brush::Middle, .1f);
        const std::string rate = percent(float(q.won) / float(std::max(q.won + q.lost, 1)));
        b.label(HudArt::Medium, 10, {1556, y + 24.5f}, q.isDeathmatch() || q.defends ? "-" : rate, kCream, Brush::Middle, .1f);
        b.label(HudArt::Medium, 10, {1703, y + 24.5f}, q.isDeathmatch() || !q.defends ? "-" : rate, kCream, Brush::Middle, .1f);
        y += 50;
        if (!top) continue;
        b.fill({{1085, y}, {1243, y}, {1216, y + 21.5f}, {1085, y + 21.5f}}, hex(0xE8C06A));
        art.rect({1240, y}, {537, 1.5f}, hex(0xC8A95E, .8f));
        for (const float q2 : {5.5f, 12.f}) b.fill({{1101, y + q2}, {1104.5f, y + q2 + 4}, {1097.5f, y + q2 + 4}}, kDark);
        b.label(HudArt::Bold, 9.5f, {1109, y + 11}, "ACT BEST MATCH", kDark, Brush::Left);
        y += 24.5f;
    }
    if (!any) b.label(HudArt::Medium, 11.5f, {1431, 790}, "Data not available", hex(0xECE8E1, .45f), Brush::Middle, .3f);
    b.label(HudArt::Medium, 9.3f, {1431, 965.5f}, "TOTAL GAMES: " + std::to_string(seen.matches.size()) + " (+" + std::to_string(seen.matches.size()) + " THIS ACT)", kCream, Brush::Middle, .1f);
}

void App::careerMedals() {
    Client& c = *program.client;
    const Brush b{kit, kit.art, c.art};
    HudArt& art = kit.art;
    const ActNow act = actNow();
    drawSeason(b, {81, 145}, 280);
    b.label(HudArt::Medium, 10.7f, {1779, 156}, "V" + std::to_string(act.year % 100) + " // ACT " + act.act, hex(0x6B7780), Brush::Right, .2f);
    b.label(HudArt::Medium, 12.8f, {1779, 177}, "ENDS IN " + std::to_string(act.days) + (act.days == 1 ? " DAY" : " DAYS"), kCream, Brush::Right);
    for (const float s : {-1.f, 1.f}) {
        const auto x = [&](float v) { return 931 + s * v; };
        b.line({{x(600), 86}, {x(720), 155}, {x(724), 162}, {x(724), 302}, {x(720), 309}, {x(682), 333}, {x(678), 340}, {x(678), 790}, {x(682), 798}, {x(720), 822}, {x(724), 829}, {x(724), 975}, {x(600), 1050}}, hex(0x9FB4C4, .22f), 1.4f);
        b.fill({{x(714), 380}, {x(696), 374}, {x(696), 756}, {x(714), 746}}, hex(0x9FB4C4, .1f));
    }
    static constexpr struct { int from, many; float y; } kRows[]{{0, 3, 387.5f}, {3, 4, 569}, {7, 5, 750.5f}};
    for (const auto& row : kRows)
        for (int k = 0; k < row.many; k++) {
            const MedalShown& q = kMedals[row.from + k];
            const long count = c.me.medals[q.which];
            const ImVec2 m{931 + 209.7f * (float(k) - float(row.many - 1) / 2), row.y};
            const float on = count > 0 ? 1.f : .28f;
            kit.zone(q.id, {m.x - 80, m.y - 90}, {160, 180}, nullptr, count ? HudArt::MenuHover : HudArt::Silent, HudArt::Silent);
            kit.tip(q.how);
            const float w = count ? kit.warm() : 0;
            const bool first = row.from == 0;
            const auto outer = hexagon(m, 90.5f, 208);
            b.fill(outer, hex(first ? 0x3A455A : 0x474C6E, (.75f + .2f * w) * on));
            // the front, which leaves a side of the other one to be seen
            const std::vector<ImVec2> front{{m.x + 15, m.y - 95.5f}, outer[1], outer[2], outer[3], {m.x - 75, m.y + 62}, {m.x - 75, m.y - 43}};
            b.fill(front, hex(first ? 0x242C40 : 0x29304C, .95f * on));
            const HudColor edge = hex(first ? 0xC9D3E0 : 0x9A93C9, (.85f + .15f * w) * on), low = hex(first ? 0x6F7F98 : 0x6B6FA8, .8f * on);
            b.line({outer[4], outer[5], outer[0], outer[1], outer[2]}, edge, 1.3f);
            b.line({outer[2], outer[3], outer[4]}, low, 1);
            b.line({{m.x - 75, m.y + 62}, {m.x - 75, m.y - 43}, {m.x + 15, m.y - 95.5f}}, edge, 1.3f);
            if (first) {
                b.fill({{m.x - 86, m.y - 43}, {m.x - 79, m.y - 39}, {m.x - 79, m.y + 50}, {m.x - 86, m.y + 48}}, hex(0x7B90A8, .7f * on));
                for (int n = 0; n < 4; n++) b.line({{m.x + 23, m.y + 71 + 4.5f * float(n)}, {m.x + 90, m.y + 32 + 4.5f * float(n)}}, hex(0xC9D3E0, .45f * on), 1);
            }
            art.rect({m.x + 86.5f, m.y - 12}, {4, 24}, hex(0x8FA0C8, .8f * on));
            drawMedal(b, q, m, 39 + 2 * w, count > 0 ? 1.f : .3f);
            b.label(HudArt::Bold, 11.5f, {m.x + 63.5f, m.y + .5f}, std::to_string(count), hex(0xF2EEE6, count ? 1.f : .5f), Brush::Middle);
            for (const float s : {-1.f, 1.f}) b.line({{m.x + 42, m.y + 17 * s}, {m.x + 51, m.y + 12 * s}, {m.x + 76, m.y + 12 * s}, {m.x + 85, m.y + 17 * s}}, hex(0xC9D3E0, .4f * on), 1);
            b.across({m.x - 91, m.y + 62}, {91, 25}, hex(0x10141B, 0), hex(0x10141B, .8f * on));
            b.across({m.x, m.y + 62}, {91, 25}, hex(0x10141B, .8f * on), hex(0x10141B, 0));
            b.label(HudArt::Medium, 9.3f, {m.x, m.y + 75}, q.name, hex(0xECE8E1, count ? 1.f : .55f), Brush::Middle, .1f);
        }
}

void App::clientRating(ImVec2 at, const Profile::Match& q, float shown) {
    Client& c = *program.client;
    const Brush b{kit, kit.art, c.art};
    HudArt& art = kit.art;
    const Ranked& r = c.me.ranked;
    const bool last = !c.me.matches.empty() && c.me.matches[0].when == q.when;
    if (!q.rank && !(last && !r.isPlaced() && r.played)) return;
    b.picture("rank:" + std::to_string(q.rank), {at.x, at.y - 44}, {88, 88}, {1, 1, 1, shown});
    const float x = at.x + 108;
    if (!q.rank) {
        b.label(HudArt::Title, 27, {x, at.y - 20}, "UNRANKED", kCream.faded(shown));
        b.label(HudArt::Medium, 12, {x, at.y + 10}, "PLACEMENT " + std::to_string(r.played) + " / " + std::to_string(Ranked::kPlacements), hex(0x2FE0B4, shown), Brush::Left, .4f);
        for (int k = 0; k < Ranked::kPlacements; k++) art.rect({x + 44 * float(k), at.y + 28}, {40, 5}, k < r.played ? hex(0x2FE0B4, shown) : hex(0xFFFFFF, .2f * shown));
        return;
    }
    b.label(HudArt::Title, 27, {x, at.y - 20}, Ranked::name(q.rank), kCream.faded(shown));
    // the bar is of now: an old match only says what it gave
    if (last) {
        const float now = std::min(float(r.inRank()) / 100, 1.f), before = std::clamp(now - float(q.change) / 100, 0.f, 1.f), part = before + (now - before) * shown;
        art.rect({x, at.y + 28}, {216, 5}, hex(0xFFFFFF, .2f * shown));
        art.rect({x, at.y + 28}, {216 * part, 5}, hex(0x2FE0B4, shown));
        b.label(HudArt::Medium, 12, {x + 216, at.y + 10}, std::to_string(r.inRank()) + "/100", kCream.faded(shown), Brush::Right, .2f);
    }
    b.label(HudArt::Medium, 12, {x, at.y + 10}, !q.change ? std::string("YOUR RANK") : (q.change > 0 ? "+" : "") + std::to_string(q.change) + " RR", q.change >= 0 ? hex(0x2FE0B4, shown) : hex(0xFF5A68, shown), Brush::Left, .4f);
}
