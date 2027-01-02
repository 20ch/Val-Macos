// The top of the screen (GameInfoHUD) and the scoreboard (scoreboardContent) of the game.
#include "app/game_hud/game_hud.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <utility>

namespace {
    constexpr HudColor kWhite, kAllyBar{.1333f, .5412f, .3961f, .375f}, kEnemyBar{.8745f, .1059f, .0941f, .375f}, kLow{.8745f, .1059f, .0941f};
    constexpr HudColor kBoard{.013f, .0168f, .0212f, .6f}, kRow{.013f, .0168f, .0212f, .4f}, kAllyRow{.0931f, .7305f, .552f, .702f};
    constexpr HudColor kText{.8469f, .8469f, .8469f}, kMe{.8148f, .8469f, .305f}, kNone{0, 0, 0, 0};
    constexpr float kClockSpacing = -2, kTitleSpacing = 1;
    constexpr size_t kSeats = 5;  // of each team
}

// PlayerParticipantWidget: what is behind the portrait of who has the ultimate ready, or is using it.
void GameHud::drawUltimate(const Top& top, float x) {
    if (std::exchange(ultimate_, top.ultimate) != top.ultimate) ultimateSince_ = top.now;
    if (top.ultimate == Ultimate::None) return;
    const float since = float(top.now - ultimateSince_), time = float(std::fmod(top.now, 600));
    if (top.ultimate == Ultimate::Ready) {
        // the panel of the game has one more layer, of UI_Onfire, that never shows in a match
        constexpr ImVec2 kSize{44, 51.45f};
        const ImVec2 at{x, 18.16f};
        art.image("ultimate", at, kSize, {1, 1, .265f, .5f});
        art.sparks(at, kSize, {.695f, .731f, .263f, .35f}, time);
    } else {
        constexpr ImVec2 kSize{44, 52.5f};
        const ImVec2 at{x, 15.8f};
        art.image("ultimate", at, kSize, {0, .8f, .289f, .25f - .05f * std::min(1.f, since / .25f)});
        art.sparks(at, kSize, {.133f, .54f, .396f, .35f}, time);
    }
    art.rect({x, 16.7f}, {44, 1}, kWhite);
}

void GameHud::drawTop(const Top& top) {
    const float center = art.width() / 2;
    for (const bool enemy : {false, true}) {
        // the right side is the left one in a mirror
        const auto at = [&](float x, float w) { return enemy ? center + x : center - x - w; };
        const Side& team = enemy ? top.theirs : top.mine;
        const HudColor bar = enemy ? kEnemyBar : kAllyBar;
        art.image("top_line", {at(0, 128), 15}, {128, 128}, kWhite, enemy);
        art.rect({at(126, 441), 17.2f}, {441, 1.1f}, kWhite.faded(.5f));
        art.rect({at(123, 6), 17.2f}, {6, 1.1f}, kWhite);
        art.rect({at(561, 6), 17.2f}, {6, 1.1f}, kWhite);
        art.piece("top_end", {at(165, 32), 30}, {32, 40}, bar, !enemy);
        art.rect({at(197, 336), 30}, {336, 40}, bar);
        art.piece("top_end", {at(533, 32), 30}, {32, 40}, bar, enemy);
        art.image("top_score", {at(99, 88), 30}, {88, 40}, kWhite.faded(.25f), enemy);
        art.centered(HudArt::Regular, 22, {center + (enemy ? 138.3f : -137), 50}, std::to_string(team.score), kWhite);
        // the ones alive, from the middle of the screen outwards
        for (size_t k = 0; k < std::min(team.alive.size(), kSeats); k++) {
            const float x = 207 + 67.2f * float(k);
            if (!enemy && k == 0 && top.me) drawUltimate(top, at(x + .6f, 44));
            art.image(art.find("face:" + team.alive[k]), {at(x + 2.6f, 40), 29.7f}, {40, 40});
            art.image("top_life", {at(x + .6f, 44), 74}, {44, 10}, kWhite.faded(.25f));
            if (enemy || k >= team.life.size()) continue;  // their life is not known
            art.image("top_life", {at(x + .6f, 44), 74}, {44, 10}, kWhite.faded(.5f));
            art.part("top_life", {at(x + 2.6f, 40), 76}, {40, 6}, team.life[k], team.life[k] < .5f ? kLow : kWhite.faded(.9f));
        }
        if (top.role != Role::None && team.alive.size() <= kSeats)
            art.image((top.role == Role::Attacker) != enemy ? "attackers" : "defenders", {at(533, 20), 40}, {20, 20}, bar.faded(2));
        // the drills have bigger teams than the game: how many more
        if (team.alive.size() > kSeats)
            art.centered(HudArt::Medium, 13, {at(547, 0), 50}, "+" + std::to_string(team.alive.size() - kSeats), kWhite.faded(.9f));
    }
    if (top.spike) {
        constexpr float kSpike = 65;
        art.image("spike_planted", {center - kSpike / 2, 49 - kSpike / 2}, {kSpike, kSpike});
        return;
    }
    drawClock(top.clock);
}

void GameHud::drawClock(double left) {
    const float center = art.width() / 2;
    const HudColor glass = kWhite.faded(.35f);
    art.piece("top_clock", {center - 62, 17}, {32, 64}, glass, false);
    art.rect({center - 30, 26.75f}, {60, 44.5f}, glass);
    art.piece("top_clock", {center + 30, 17}, {32, 64}, glass, true);
    char clock[16];
    const int seconds = int(std::max(left, 0.));
    std::snprintf(clock, sizeof clock, "%d:%02d", seconds / 60, seconds % 60);
    art.centered(HudArt::Regular, 28, {center + 2, 51}, clock, HudColor{0, 0, 0, .2f}, kNone, kClockSpacing);
    art.centered(HudArt::Regular, 28, {center, 49}, clock, kWhite, kNone, kClockSpacing);
}

// FFA_DM with its FFA_PlayerCard: everybody, the best ones first, half at each side of the clock
void GameHud::drawEverybody(const std::vector<Seat>& all, int most, double left) {
    constexpr float kScale = .424f, kCard = 148 * kScale, kStep = 168 * kScale, kGap = 219.8f * kScale, kFace = 97 * kScale, kTall = 32, kBar = 10 * kScale, kTop = 49 - kTall / 2;
    const HudColor mine{.133333f, .541176f, .396078f, 1}, theirs{.87451f, .105882f, .094117f, 1}, edge{.8235f, .8549f, .4431f, 1}, dark{0, 0, 0, 1};
    const size_t half = (all.size() + 1) / 2;
    for (size_t k = 0; k < all.size(); k++) {
        const Seat& s = all[k];
        const float x = art.width() / 2 + (k < half ? -kGap - kStep * float(half - k) + (kStep - kCard) : kGap + kStep * float(k - half));
        const HudColor color = s.me ? mine : theirs;
        art.blur({x, kTop}, {kCard, kTall}, 10);
        art.rect({x, kTop}, {kCard, kTall}, dark.faded(.3f));
        art.gradient({x, kTop}, {kCard - 25 * kScale, kTall - kBar}, color, true);
        ImDrawList* l = art.list();
        const float u = art.unit();
        l->PushClipRect({x * u, kTop * u}, {(x + kCard) * u, (kTop + kTall - kBar) * u}, true);
        art.image(art.find("face:" + s.face), {x + (kFace - 32) / 2, kTop - 1}, {32, 32});
        l->PopClipRect();
        art.centered(HudArt::Medium, 30 * kScale, {x + kFace + 24 * kScale, kTop + (kTall - kBar) / 2 + 1}, std::to_string(s.kills), kWhite);
        art.rect({x, kTop + kTall - kBar}, {kCard, kBar}, dark.faded(.55f));
        art.rect({x, kTop + kTall - kBar}, {kCard * std::min(1.f, float(s.kills) / float(std::max(1, most))), kBar}, color);
        if (!s.me) continue;
        art.rect({x - 1, kTop + kTall}, {kCard + 2, 1.5f}, edge);
        art.gradient({x + kCard, kTop}, {1.2f, kTall}, edge, false);
    }
    drawClock(left);
}

// scoreboardHeader, scoreboardPlayerCardAllyExtended3 and the line that closes the panel, with the player alone in it
void GameHud::drawBoard(const Board& board) {
    constexpr float kWidth = 776, kHead = 30, kCard = 34, kFoot = 20, kPortrait = 71, kColumns = 242;
    const float left = art.width() / 2 - kWidth / 2, top = 534 - (kHead + kCard + kFoot) / 2, row = top + kHead, foot = row + kCard;
    const auto line = [&](float y) {
        art.rect({left, y}, {kWidth, 1}, kWhite.faded(.5f));
        art.rect({left, y}, {4, 1}, kWhite);
        art.rect({left + kWidth - 4, y}, {4, 1}, kWhite);
    };
    art.rect({left, top}, {kWidth, kHead}, kBoard);
    art.rect({left, row}, {kWidth, kCard}, kRow);
    const auto band = [&](float x, float width, float alpha) {
        art.rect({x, row}, {width, kCard}, kAllyRow.faded(board.alive ? alpha : alpha * .35f));
    };
    band(left, kPortrait, .69f);
    band(left + kPortrait, kColumns - kPortrait, .557f);
    art.rect({left, foot}, {kWidth, kFoot}, kBoard);
    line(row - 1);
    line(foot);

    const float shown = board.alive ? 1 : .5f, middle = row + kCard / 2;
    const HudColor mine = kMe.faded(shown), text = kText.faded(shown);
    art.image(art.find("face:" + board.face), {left + 1, row}, {kCard, kCard - 1}, kWhite.faded(shown));
    const ImVec2 title = art.measure(HudArt::Medium, 9, "NAME", kTitleSpacing), name = art.measure(HudArt::Medium, 12, board.name);
    art.centered(HudArt::Medium, 9, {left + 77 + title.x / 2, top + kHead / 2}, "NAME", kWhite, kNone, kTitleSpacing);
    art.centered(HudArt::Medium, 12, {left + 75 + name.x / 2, middle}, board.name, mine);
    float x = left + kColumns;
    bool dark = false;
    for (const Column& c : board.columns) {
        band(x, c.width, std::exchange(dark, !dark) ? .3f : .5f);
        art.centered(HudArt::Medium, 9, {x + c.width / 2, top + kHead / 2}, c.title, kWhite, kNone, kTitleSpacing);
        const float each = c.width / float(std::max<size_t>(c.values.size(), 1));
        for (size_t k = 0; k < c.values.size(); k++)
            art.centered(HudArt::Medium, 11, {x + each * (float(k) + .5f), middle}, c.values[k], mine);
        if (const HudImage* gun = art.find("gun:" + c.weapon)) {
            // the weapon and, next to it, the shield
            const float s = std::min({1.f, 108.8f / gun->w, 28 / gun->h});
            const ImVec2 size{gun->w * s, gun->h * s};
            art.image(gun, {x + (c.width - 30 - size.x) / 2, middle - size.y / 2}, size, text);
            art.image("armor", {x + c.width - 25, middle - 10}, {20, 20}, text);
        }
        x += c.width;
    }
    for (const float y : {row, foot - 1}) art.rect({left, y}, {kWidth, 1}, kMe);
    for (const float side : {left, left + kWidth - 1}) art.rect({side, row}, {1, kCard}, kMe);
    art.centered(HudArt::Regular, 9, {left + kWidth / 2, foot + kFoot / 2}, board.place, kWhite, kNone, kTitleSpacing);
}

// The same panel, with everybody in it.
void GameHud::drawStandings(const std::vector<Standing>& rows, const std::string& place) {
    constexpr float kWidth = 776, kHead = 30, kCard = 34, kGap = 2, kFoot = 22;
    const float tall = kHead + (kCard + kGap) * float(rows.size()) + kFoot, left = art.width() / 2 - kWidth / 2, top = 560 - tall / 2;
    static constexpr std::pair<const char*, float> kColumns[]{{"KILLS", 470}, {"DEATHS", 570}, {"BEST STREAK", 690}};
    art.blur({left, top}, {kWidth, tall}, 5);
    art.rect({left, top}, {kWidth, kHead}, kBoard);
    art.centered(HudArt::Medium, 9, {left + 92 + art.measure(HudArt::Medium, 9, "NAME", kTitleSpacing).x / 2, top + kHead / 2}, "NAME", kWhite, kNone, kTitleSpacing);
    for (const auto& [name, x] : kColumns) art.centered(HudArt::Medium, 9, {left + x, top + kHead / 2}, name, kWhite, kNone, kTitleSpacing);
    for (size_t k = 0; k < rows.size(); k++) {
        const Standing& r = rows[k];
        const float y = top + kHead + (kCard + kGap) * float(k), middle = y + kCard / 2, shown = r.alive ? 1 : .5f;
        const HudColor text = (r.me ? kMe : kText).faded(shown);
        art.rect({left, y}, {kWidth, kCard}, r.me ? kAllyRow.faded(.55f) : kRow);
        if (k == 0) art.rect({left, y}, {3, kCard}, kMe);
        art.centered(HudArt::Medium, 12, {left + 22, middle}, std::to_string(k + 1), text);
        art.image(art.find("face:" + r.face), {left + 44, y}, {kCard, kCard}, kWhite.faded(shown));
        art.centered(HudArt::Medium, 12, {left + 92 + art.measure(HudArt::Medium, 12, r.name).x / 2, middle}, r.name, text);
        const int values[]{r.kills, r.deaths, r.best};
        for (size_t c = 0; c < 3; c++) art.centered(HudArt::Medium, 12, {left + kColumns[c].second, middle}, std::to_string(values[c]), text);
        if (!r.me) continue;
        for (const float edge : {y, y + kCard - 1}) art.rect({left, edge}, {kWidth, 1}, kMe);
    }
    art.rect({left, top + tall - kFoot}, {kWidth, kFoot}, kBoard);
    art.centered(HudArt::Regular, 9, {left + kWidth / 2, top + tall - kFoot / 2}, place, kWhite, kNone, kTitleSpacing);
}

void GameHud::drawTeams(const std::vector<TeamRow>& mine, const std::vector<TeamRow>& theirs, int won, int lost, bool attacks, const std::string& place) {
    constexpr float kWidth = 900, kHead = 26, kCard = 36, kGap = 2, kApart = 16, kFoot = 22, kScore = 74;
    constexpr HudColor kOurs{.0931f, .7305f, .552f}, kOthers{.8745f, .1259f, .1141f};
    const float tall = (kHead + kApart) * 2 + (kCard + kGap) * float(mine.size() + theirs.size()) + kFoot, left = art.width() / 2 - kWidth / 2;
    float y = 560 - tall / 2;
    static constexpr std::pair<const char*, float> kColumns[]{{"AVG COMBAT SCORE", 520}, {"K", 618}, {"D", 666}, {"A", 714}, {"LOADOUT", 820}};
    art.blur({left, y}, {kWidth, tall}, 6);
    for (const bool enemy : {false, true}) {
        const auto& rows = enemy ? theirs : mine;
        const HudColor team = enemy ? kOthers : kOurs;
        art.rect({left, y}, {kWidth, kHead}, kBoard);
        art.rect({left, y + kHead - 2}, {kWidth, 2}, team);
        art.centered(HudArt::Title, 17, {left + kScore / 2, y + kHead / 2}, std::to_string(enemy ? lost : won), team);
        const char* side = attacks != enemy ? "ATTACKERS" : "DEFENDERS";
        art.centered(HudArt::Medium, 9, {left + kScore + 20 + art.measure(HudArt::Medium, 9, side, kTitleSpacing).x / 2, y + kHead / 2}, side, kWhite, kNone, kTitleSpacing);
        for (const auto& [name, x] : kColumns) art.centered(HudArt::Medium, 9, {left + x, y + kHead / 2}, name, kWhite, kNone, kTitleSpacing);
        y += kHead;
        for (const TeamRow& r : rows) {
            const float middle = y + kCard / 2, shown = r.alive ? 1 : .45f;
            const HudColor text = (r.me ? kMe : kText).faded(shown);
            art.rect({left, y}, {kWidth, kCard}, team.faded(r.me ? .5f : .26f * (.5f + .5f * shown)));
            art.rect({left, y}, {3, kCard}, r.me ? kMe : team);
            art.image(art.find("face:" + r.face), {left + 20, y}, {kCard, kCard}, kWhite.faded(shown));
            art.centered(HudArt::Medium, 12, {left + kScore + 20 + art.measure(HudArt::Medium, 12, r.name).x / 2, middle}, r.name, text);
            if (r.spike) art.image("spike_planted", {left + 400, middle - 14}, {28, 28});
            const int values[]{r.score, r.kills, r.deaths, r.assists};
            for (size_t c = 0; c < 4; c++) art.centered(HudArt::Medium, 12, {left + kColumns[c].second, middle}, std::to_string(values[c]), text);
            if (const HudImage* gun = r.weapon.empty() ? nullptr : art.find("gun:" + r.weapon)) {
                const float s = std::min(120 / gun->w, 24 / gun->h);
                art.image(gun, {left + 820 - gun->w * s / 2, middle - gun->h * s / 2}, {gun->w * s, gun->h * s}, kWhite.faded(.85f * shown));
            }
            y += kCard + kGap;
        }
        y += kApart;
    }
    art.rect({left, y}, {kWidth, kFoot}, kBoard);
    art.centered(HudArt::Regular, 9, {left + kWidth / 2, y + kFoot / 2}, place, kWhite, kNone, kTitleSpacing);
}

// The version of the client, in the corner of the screen
void GameHud::drawVersion(const std::string& version) {
    constexpr HudColor kVersion{.156f, .156f, .156f};
    if (version.empty()) return;
    const std::string text = "Client Version: " + version;
    const ImVec2 size = art.measure(HudArt::Regular, 10, text);
    art.text(HudArt::Regular, 10, {art.width() - 51 - size.x, 1066 - size.y / 2}, text, kVersion);
}

// PlayerFacingPerf: the line of numbers over everything else
void GameHud::drawStats(const std::vector<std::pair<std::string, std::string>>& stats) {
    constexpr HudColor kBack{.7917f, .7917f, .7917f, .2f}, kName{.8125f, .8125f, .8125f}, kValue{.2396f, .8567f, 1};
    float x = 16;
    for (const auto& [name, value] : stats) {
        const std::string label = name + ": ";
        const ImVec2 a = art.measure(HudArt::Regular, 10, label), b = art.measure(HudArt::Bold, 10, value);
        const float width = a.x + b.x + 6;
        art.rect({x, 0}, {width, 17}, kBack);
        art.text(HudArt::Regular, 10, {x + 2, 8.5f - a.y / 2}, label, kName);
        art.text(HudArt::Bold, 10, {x + 2 + a.x, 8.5f - b.y / 2}, value, kValue);
        x += width + 10.5f;
    }
}

// CombatReport: who killed the player, and what went from one to the other in the round
void GameHud::drawReport(const Report& report, float seen) {
    constexpr float kWide = 375, kFace = 81, kBlock = 128, kHead = 39, kStep = 60;
    const HudColor white{1, 1, 1, seen}, pale{1, 1, 1, .45f * seen}, back{.07f, .068f, .07f, .72f * seen}, red{.47f, .055f, .075f, .6f * seen}, none{0, 0, 0, 0};
    const bool killer = !report.rows.empty() && report.rows[0].killedMe;
    const float top = killer ? kBlock : 0, tall = top + kHead + kStep * float(report.rows.size());
    const ImVec2 at{art.width() - 20 - kWide, std::min(540 - tall / 2, 650 - tall)};  // over the weapons
    const float u = art.unit();
    const auto opening = [&](float y) {
        art.rect({at.x, y}, {kWide, 1}, white);
        const ImVec2 p[4]{{(at.x + 78) * u, y * u}, {(at.x + 299) * u, y * u}, {(at.x + 295) * u, (y + 4) * u}, {(at.x + 82) * u, (y + 4) * u}};
        art.list()->AddConvexPolyFilled(p, 4, white.packed());
    };
    const auto middle = [&](HudArt::Face face, float points, float x, float y, const std::string& text, const HudColor& color) {
        const ImVec2 size = art.measure(face, points, text);
        art.text(face, points, {at.x + x - size.x / 2, at.y + y - size.y / 2}, text, color, none);
    };
    art.rect(at, {kWide, tall}, back);
    if (killer) {
        const Report::Row& r = report.rows[0];
        opening(at.y);
        middle(HudArt::Medium, 9, kWide / 2, 16.5f, "KILLED BY", white);
        art.rect({at.x, at.y + 25}, {kFace, kFace}, red);
        art.image(art.find("face:" + r.face), {at.x, at.y + 25}, {kFace, kFace}, white);
        constexpr float kCard = kWide - kFace - 6;
        art.rect({at.x + kFace + 6, at.y + 25}, {kCard, kFace}, {.01f, .014f, .025f, .9f * seen});
        if (report.card) art.cover(report.card, {at.x + kFace + 6, at.y + 25}, {kCard, kFace}, white);
        art.rect({at.x, at.y + 109}, {kWide, 15}, red);
        const ImVec2 name = art.measure(HudArt::Medium, 9, r.name);
        art.text(HudArt::Medium, 9, {at.x + 4, at.y + 116.5f - name.y / 2}, r.name, white, none);
    }
    opening(at.y + top);
    middle(HudArt::Medium, 9, 37, top + 20.5f, "OUTGOING", white.faded(.8f));
    middle(HudArt::Bold, 13, kWide / 2, top + 22, "COMBAT REPORT", white);
    middle(HudArt::Medium, 9, kWide - 37, top + 20.5f, "INCOMING", white.faded(.8f));
    const HudImage* doll = art.find("shop_doll");
    for (size_t k = 0; k < report.rows.size(); k++) {
        const Report::Row& r = report.rows[k];
        const float y = top + kHead + kStep * float(k);
        art.rect({at.x, at.y + y}, {kWide, 1}, white.faded(.75f));
        const auto side = [&](const Report::Side& s, float number, float counts, float body, const char* says, const HudColor& tint) {
            middle(HudArt::Regular, 18, number, y + (says ? 24 : 28), std::to_string(int(std::lround(s.damage))), white);
            if (says) middle(HudArt::Medium, 8.5f, number, y + 46, says, tint);
            constexpr float kTall = 43, kParts[4]{0, .15f, .5f, 1};  // where the head and the body end
            for (size_t part = 0; part < 3; part++) {
                const bool hit = s.hits[part] > 0;
                middle(HudArt::Medium, 9, counts, y + 15 + 15 * float(part), std::to_string(s.hits[part]), hit ? white : pale);
                if (!doll) continue;
                const float wide = kTall * doll->w / std::max(1.f, doll->h), from = at.y + y + 9;
                art.list()->PushClipRect({(at.x + body - wide) * u, (from + kTall * kParts[part]) * u}, {(at.x + body + wide) * u, (from + kTall * kParts[part + 1]) * u}, true);
                art.image(doll, {at.x + body - wide / 2, from}, {wide, kTall}, hit ? white : pale);
                art.list()->PopClipRect();
            }
        };
        side(r.out, 34.5f, 73.5f, 93, r.killed ? "KILLED" : !r.alive && r.out.damage > 0 ? "ASSIST" : nullptr, white);
        side(r.in, 342, 302, 281, r.killedMe ? "KILLED YOU" : nullptr, HudColor{.55f, .07f, .09f, seen});
        constexpr float kBox = 113, kBoxWide = 150, kBoxTall = 50;
        const float by = at.y + y + 5.5f;
        art.rect({at.x + kBox, by}, {kBoxWide, kBoxTall}, {.16f, .16f, .16f, .35f * seen});
        art.image(art.find("face:" + r.face), {at.x + kBox, by}, {kBoxTall, kBoxTall}, r.alive ? white : HudColor{.9f, .28f, .25f, .8f * seen});
        if (!r.alive) {
            const HudColor cross{.85f, .06f, .06f, .85f * seen};
            const float x = at.x + kBox + 8, e = kBoxTall - 16;
            art.list()->AddLine({x * u, (by + 8) * u}, {(x + e) * u, (by + 8 + e) * u}, cross.packed(), 2.5f * u);
            art.list()->AddLine({(x + e) * u, (by + 8) * u}, {x * u, (by + 8 + e) * u}, cross.packed(), 2.5f * u);
        }
        if (const HudImage* gun = art.find("kill:" + r.gun); gun && !r.gun.empty()) {
            const float s = std::min(80 / gun->w, 24 / gun->h);
            art.image(gun, {at.x + 212.5f - gun->w * s / 2, at.y + y + 21 - gun->h * s / 2}, {gun->w * s, gun->h * s}, white);
        }
        art.rect({at.x + kBox + kBoxTall, by + 36}, {kBoxWide - kBoxTall - 1, 13}, {0, 0, 0, .3f * seen});
        middle(HudArt::Medium, 9, 212.5f, y + 48, r.name, white.faded(.6f));
        for (const float line : {by, by + kBoxTall - 1}) art.rect({at.x + kBox, line}, {kBoxWide, 1}, white.faded(.75f));
        for (const float line : {at.x + kBox, at.x + kBox + kBoxWide - 1}) art.rect({line, by + 1}, {1, kBoxTall - 2}, white.faded(.75f));
    }
    art.rect({at.x, at.y + tall}, {kWide, 1}, white.faded(.75f));
}

// PlayerFacingPerfGraph: the name over a box with nothing behind, the most and the least inside, and what it is now at its right
ImVec2 GameHud::graphBox(float y, const char* name, const std::string& most, const std::string& least) {
    constexpr HudColor kWhite{1, 1, 1, 1}, kShade{0, 0, 0, .45f};
    const ImVec2 at{art.width() - 158, y + 17};
    const ImVec2 size = art.measure(HudArt::Bold, 10, name);
    art.text(HudArt::Bold, 10, {at.x + (kGraph.x - size.x) / 2, y}, name, kWhite, kShade);
    for (const float line : {at.y, at.y + kGraph.y - 1}) art.rect({at.x, line}, {kGraph.x, 1}, kWhite);
    for (const float line : {at.x, at.x + kGraph.x - 1}) art.rect({line, at.y + 1}, {1, kGraph.y - 2}, kWhite);
    art.text(HudArt::Regular, 9, {at.x + 3, at.y + 2}, most, kWhite, kShade);
    art.text(HudArt::Regular, 9, {at.x + 3, at.y + kGraph.y - 2 - art.letterHeight(HudArt::Regular, 9)}, least, kWhite, kShade);
    return at;
}

// Each shot is a bar that goes away to the left: what moving gave it, and over that what firing gave it
void GameHud::drawErrors(float y, double now, const std::vector<ShotError>& shots) {
    constexpr HudColor kMoves{.2396f, .8567f, 1}, kFires{.79f, .55f, .015f};
    constexpr float kSecond = 29, kBar = 3, kLeast = .5f;  // degrees: a still shot stays small
    float high = kLeast;
    for (const ShotError& s : shots) high = std::max(high, s.moves + s.fires);
    const auto degrees = [](float v) {
        char b[16];
        std::snprintf(b, sizeof b, "%.2f\xc2\xb0", v);
        return std::string(b);
    };
    const ImVec2 at = graphBox(y, "Shooting Error", degrees(high), degrees(0));
    const float floor = at.y + kGraph.y - 1, tall = kGraph.y - 2;
    for (const ShotError& s : shots) {
        const float x = at.x + kGraph.x - 1 - kBar - float(now - s.at) * kSecond;
        if (x < at.x + 1) continue;
        const float moves = s.moves / high * tall, fires = s.fires / high * tall;
        art.rect({x, floor - moves}, {kBar, moves}, kMoves);
        art.rect({x, floor - moves - fires}, {kBar, fires}, kFires);
    }
    const ShotError last = !shots.empty() && now - shots.back().at < .2 ? shots.back() : ShotError{};
    const float beside = at.x + kGraph.x + 4, middle = at.y + kGraph.y / 2, line = art.letterHeight(HudArt::Bold, 9);
    art.text(HudArt::Bold, 9, {beside, middle - line}, degrees(last.fires), kFires, {0, 0, 0, .45f});
    art.text(HudArt::Bold, 9, {beside, middle}, degrees(last.moves), kMoves, {0, 0, 0, .45f});
}

void GameHud::drawGraph(float y, const char* name, const std::string& now, const std::vector<float>& past, size_t most) {
    constexpr HudColor kLine{.2396f, .8567f, 1};
    const float high = past.empty() ? 0 : *std::max_element(past.begin(), past.end());
    char top[16];
    std::snprintf(top, sizeof top, high < 20 ? "%.1f" : "%.0f", high);
    const ImVec2 at = graphBox(y, name, top, "0");
    art.text(HudArt::Bold, 9, {at.x + kGraph.x + 4, at.y + (kGraph.y - art.letterHeight(HudArt::Bold, 9)) / 2}, now, kLine, {0, 0, 0, .45f});
    if (past.size() < 2 || high <= 0) return;
    const float each = (kGraph.x - 2) / float(most - 1), unit = art.unit();
    std::vector<ImVec2> points;
    for (size_t k = 0; k < past.size(); k++)
        points.push_back({(at.x + 1 + float(k + most - past.size()) * each) * unit, (at.y + kGraph.y - 2 - past[k] / high * (kGraph.y - 4)) * unit});
    art.list()->AddPolyline(points.data(), int(points.size()), kLine.packed(), 0, std::max(1.f, 1.2f * unit));
}
