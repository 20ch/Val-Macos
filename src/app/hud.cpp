// What is drawn over the image while playing: crosshair, HUD of the game, bots' hitboxes and scoreboard. The look is in hud_style.h.
#include "app/app.h"
#include "app/crosshair_view.h"
#include "app/hud_style.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <random>

namespace {
    ImVec2 screenSize() { return ImGui::GetIO().DisplaySize; }
}

void App::drawHud() {
    weapon.tracers = settings.tracers > 0;
    weapon.leftHanded = knife.leftHanded = settings.leftHanded > 0;
    weapon.noScopeDot = weapon.ready() && slotOf(weapon.name()) == 0
        && std::string(findWeapon(weapon.name())->category) == "Sniper Rifles";
    if (editor) {
        if (!ui.menuOpen && gameHud.art.ready()) {
            gameHud.begin(screenSize(), time);
            const auto key = [&](Action a) { return settings.keys.t[a][0] ? settings.keys.t[a][0] : settings.keys.t[a][1]; };
            editor->draw(gameHud, viewCamera(), renderer.aspect(), {key(ActRestart), key(ActWalk), key(ActJump), key(ActCrouch)});
        }
        return;
    }
    if (settings.showCrosshair > 0 && !bots.fallen) hudCrosshair();
    if (settings.showHud <= 0) {
        if (gameHud.art.ready()) {
            gameHud.begin(screenSize(), time);
            hudChat();
        }
        return;
    }
    if (rhythm) rhythm->drawHud(dpi);
    if (gameHud.art.ready()) {
        gameHud.begin(screenSize(), time);
        if (const float dark = darkness(); dark > 0) gameHud.art.rect({0, 0}, {gameHud.art.width(), 1080}, {0, 0, 0, dark});
        if (!rhythm) hudBeam(), hudGame();
        if (!rhythm && settings.minimap > 0) hudMinimap();
        hudTop();
        hudBuyPhase();
        gameHud.drawVersion(options.version);
        hudChat();
        if (valid[ActScoreboard] || (brawl && brawl->ended())) hudBoard();
        hudSprays();
    }
    if (botsActive() && settings.botsHitboxes > 0) hudHitboxes();
    if (settings.showHud > 0 && settings.showInfo > 0) hudInfo();
}

// How narrow what is drawn on the screen has to be, to have the shape of the world when the window stretches it.
float App::squeeze() const { return renderer.screenWidth() / renderer.screenHeight() / renderer.aspect(); }

void App::hudCrosshair() {
    ImDrawList* dl = ImGui::GetBackgroundDrawList();
    const ImVec2 screen = screenSize();
    const Crosshair& profile = settings.crosshair();
    const float px = screen.y * .5f / (std::tan(camera.fovH * .00872664626f) * 9 / 16);  // as in cameraMatrix
    const auto pixels = [&](float degrees) { return std::tan(degrees * .0174532925f) * px; };
    ImVec2 center{screen.x / 2, screen.y / 2};
    if (!weaponInHand()) {
        drawCrosshair(dl, profile.layerFor(false), center, 0, 0, 0, 1, false);
        return;
    }
    const bool aiming = weapon.aiming() > .5f;
    if (weapon.hasScope() && aiming) {
        const ScopeCrosshair& l = profile.scope;
        // The game's dot material (Sniper_Dot_MAT) is off with any spread at all: it only shows when the shot goes dead straight.
        const Weapon::AimError now = weapon.aimError();
        if (weapon.scope() && weapon.noScopeDot && l.point && l.size > 0 && now.shot + now.movement < 1e-3f) drawScopeDot(dl, l, center, screen.y);
        return;
    }
    const Weapon::AimError e = weapon.aimError();
    const std::string& name = weapon.name();
    const Deviation q = weapon.beyondCamera();
    center.x += pixels(q.lateral) * squeeze();
    center.y -= pixels(q.vertical);
    drawCrosshair(dl, profile.layerFor(aiming), center, pixels(openness(weaponJump(name), e.shot, e.sinceShot, e.fireRate)),
        pixels(e.movement), pixels(e.minimum), profile.fadeOnShot ? weapon.crosshairOpacity() : 1,
        roundCrosshair(name) && !profile.primaryForAll);
}

std::string App::nameOf(const std::string& file) const {
    for (const Agent& a : agents)
        if (a.file == file) return a.name;
    return file;
}

GameHud::Fighter App::fighter(int agent, int who) const {
    if (agent < 0 && who < 0) return {"Me", agentInUse, true};
    const bool ally = spikeMatch && who >= 0 && spikeMatch->isMine(who);
    const AgentBody* a = botRenderer.agents.at(agent);
    return a ? GameHud::Fighter{nameOf(a->file), a->file, false, ally} : GameHud::Fighter{"Bot", "", false, ally};
}

std::pair<float, float> App::lifeAndArmor() const {
    // armor absorbs 66% of the damage until its 50 points run out
    const float suffered = kFullLife - std::max(life, 0.f), absorbed = std::min(50.f, suffered * .66f);
    return {100 - (suffered - absorbed), 50 - absorbed};
}

// The beam of Neon, from her hand to what it hits. The colors are the ones of its emitters (Sprinter_X_1P_Beam01); how it trembles is ours, since the
// game stretches it in a program of the video card that is not read.
void App::hudBeam() {
    if (!usesAbilities() || abilityView.ray.age > .07f || !alive) return;
    float mv[16];
    cameraMatrix(viewCamera(), renderer.aspect(), mv);
    const ImVec2 screen = screenSize();
    const auto seen = [&](const Vec3& p, ImVec2& at) {
        const float w = mv[12] * p.x + mv[13] * p.y + mv[14] * p.z + mv[15];
        at = {(1 + (mv[0] * p.x + mv[1] * p.y + mv[2] * p.z + mv[3]) / w) * screen.x / 2, (1 - (mv[4] * p.x + mv[5] * p.y + mv[6] * p.z + mv[7]) / w) * screen.y / 2};
        return w > 3;
    };
    ImVec2 a, b;
    if (!seen(abilityView.ray.from, a) || !seen(abilityView.ray.to, b)) return;
    ImDrawList* dl = ImGui::GetBackgroundDrawList();
    const float unit = screen.y / 1080, n = std::max(1.f, std::hypot(b.x - a.x, b.y - a.y));
    const ImVec2 across{-(b.y - a.y) / n, (b.x - a.x) / n};
    constexpr int kParts = 18;
    std::minstd_rand dice(unsigned(time * 40) + 1);
    std::uniform_real_distribution<float> u(-1, 1);
    const auto bolt = [&](float off, float wide, ImU32 color) {
        std::array<float, kParts + 1> shifts{};
        for (int k = 1; k < kParts; k++) shifts[size_t(k)] = u(dice) * off * std::sin(3.1415927f * float(k) / kParts);
        for (int k = 0; k < kParts; k++) {
            ImVec2 q[4];
            for (int e = 0; e < 2; e++) {
                const float t = float(k + e) / kParts, shift = shifts[size_t(k + e)] * (1 - .6f * t) * unit, half = wide * (1 - .78f * t) * unit;
                const ImVec2 c{a.x + (b.x - a.x) * t + across.x * shift, a.y + (b.y - a.y) * t + across.y * shift};
                q[e ? 2 : 0] = {c.x - across.x * half, c.y - across.y * half};
                q[e ? 3 : 1] = {c.x + across.x * half, c.y + across.y * half};
            }
            dl->AddQuadFilled(q[0], q[1], q[3], q[2], color);
        }
    };
    bolt(4, 26, IM_COL32(20, 120, 255, 46));
    bolt(6, 14, IM_COL32(30, 170, 255, 90));
    bolt(5, 7, IM_COL32(120, 235, 255, 190));
    bolt(3, 3.4f, IM_COL32(250, 255, 205, 255));
    for (int k = 0; k < 2; k++) bolt(34, 1.6f, IM_COL32(90, 200, 255, 210));
    dl->AddCircleFilled(b, 9 * unit, IM_COL32(120, 235, 255, 110));
    dl->AddCircleFilled(b, 4 * unit, IM_COL32(250, 255, 215, 230));
}

// Where nobody is hurt, the life stays full.
void App::hudGame() {
    const Vec3 eye = camera.eye;
    if (dazed > 0 && alive) {
        const float strong = std::min(1.f, dazed / .6f);
        gameHud.art.blur({0, 0}, {gameHud.art.width(), 1080}, 14, strong);
        gameHud.art.rect({0, 0}, {gameHud.art.width(), 1080}, HudColor{.25f, .5f, 1, .1f * strong});
    }
    gameHud.drawDamage(eye, yaw);
    gameHud.drawWeak(alive && lifeAndArmor().first < GameHud::kWeak);
    if (alive) gameHud.drawDanger(eye, yaw, 2 / .0174532925f * std::atan(std::tan(camera.fovH * .00872664626f) * 9 / 16 * renderer.aspect()));
    const auto [health, armor] = lifeAndArmor();
    if (alive) gameHud.drawLife(health, armor, 50);
    if (weaponInHand() && alive && !mode->endlessMagazine(settings))
        gameHud.drawAmmo(weapon.name(), weapon.bullets, weapon.num().magazine, weapon.reserve, weapon.reloading());
    if (alive) hudAbilities();
    if (alive && abilityInHand() && abilities->ammo >= 0) gameHud.drawAmmo(kitKill("X"), abilities->ammo, abilities->magazine, -1, false);
    std::array<GameHud::Item, 3> items;
    const auto capitals = [](std::string t) {
        for (char& c : t) c = char(std::toupper(static_cast<unsigned char>(c)));
        return t;
    };
    for (size_t k = 0; k < items.size(); k++) {
        const std::string name = k < 2 ? loadout[k] : kKnife;
        const auto& keys = settings.keys.t[size_t(ActPrimary) + k];
        const Skin* skin = skinInUse[name].empty() ? nullptr : findSkin(name, skinInUse[name]);
        items[k] = {name, k < 2 ? capitals(name) : "MELEE", skin ? capitals(skin->name) : "", keyName(keys[0] ? keys[0] : keys[1])};
    }
    if (alive || !spikeMatch) gameHud.drawInventory(items, hand);
    hudSquad();
    if (parts.count() || !level.map.ropes.empty()) hudUse();
    hudSpike();
    gameHud.drawKills();
}

void App::hudHitboxes() {
    ImDrawList* dl = ImGui::GetBackgroundDrawList();
    const ImVec2 screen = screenSize();
    float mv[16];
    cameraMatrix(viewCamera(), renderer.aspect(), mv);
    const float narrow = squeeze(), scale = screen.y * .5f / (std::tan(viewCamera().fovH * .00872664626f) * 9 / 16);
    auto onScreen = [&](const Vec3& p, ImVec2& s, float& w) {
        w = mv[12] * p.x + mv[13] * p.y + mv[14] * p.z + mv[15];
        if (w < 10) return false;
        s = {(1 + (mv[0] * p.x + mv[1] * p.y + mv[2] * p.z + mv[3]) / w) * screen.x / 2,
            (1 - (mv[4] * p.x + mv[5] * p.y + mv[6] * p.z + mv[7]) / w) * screen.y / 2};
        return true;
    };
    for (const Bot& b : bots.list)
        if (b.alive) {
            const auto o = bots.bones(b, drawAlpha);
            for (const auto& cx : bots.skeleton.boxes) {
                ImVec2 p, q;
                float w1, w2;
                if (!onScreen(transformPoint(cx.a, o[size_t(cx.bone)]), p, w1)
                    || !onScreen(transformPoint(cx.b, o[size_t(cx.bone)]), q, w2))
                    continue;
                const ImU32 color = cx.region == Head ? IM_COL32(255, 70, 70, 255) : cx.region == Leg
                    ? IM_COL32(90, 170, 255, 255) : IM_COL32(255, 220, 70, 255);
                const float r1 = cx.radius * scale / w1, r2 = cx.radius * scale / w2;
                dl->AddEllipse(p, {r1 * narrow, r1}, color, 0, 24);
                dl->AddEllipse(q, {r2 * narrow, r2}, color, 0, 24);
                const float dx = (q.x - p.x) / narrow, dy = q.y - p.y, n = std::sqrt(dx * dx + dy * dy);
                if (n > 1)
                    for (float s : {-1.f, 1.f})
                        dl->AddLine({p.x - dy / n * r1 * s * narrow, p.y + dx / n * r1 * s},
                            {q.x - dy / n * r2 * s * narrow, q.y + dx / n * r2 * s}, color);
            }
        }
}

// The score of each mode: kills against deaths, kills against who got to the center, or the combo against the misses.
void App::hudTop() {
    GameHud::Top top;
    if (alive) top.mine.alive = {agentInUse}, top.mine.life = {lifeAndArmor().first / 100};
    top.me = alive;
    top.clock = matchTime;
    top.now = time;
    if (usesAbilities() && alive)
        top.ultimate = abilities->ultimate.active ? GameHud::Ultimate::Active
            : abilities->ultimate.now >= abilities->ultimate.most ? GameHud::Ultimate::Ready : GameHud::Ultimate::None;
    if (rhythm) {
        const RhythmStage::Standing s = rhythm->standing();
        top.mine.score = s.combo;
        top.theirs.score = s.misses;
        top.clock = std::ceil(s.left);
    } else {
        top.mine.score = drill ? drill->number() : scoreboard.kills;
        if (drill && drill->wait() > 0) top.clock = std::ceil(drill->wait());
        top.theirs.score = deaths;
        if (deathmatch) {
            // the best of the others
            for (const Deathmatch::Standing& s : deathmatch->table())
                if (const AgentBody* a = s.who >= 0 ? botRenderer.agents.at(s.agent) : nullptr; a && top.theirs.alive.empty()) top.theirs.alive.push_back(a->file);
        } else if (botsActive())
            for (size_t k = 0; k < bots.list.size(); k++) {
                const Bot& b = bots.list[k];
                const AgentBody* a = b.alive ? botRenderer.agents.at(b.agent) : nullptr;
                if (!a) continue;
                const bool ally = spikeMatch && spikeMatch->isMine(int(k));
                (ally ? top.mine : top.theirs).alive.push_back(a->file);
                if (ally) top.mine.life.push_back(b.life / kFullLife);
            }
    }
    if (drill) {
        if (const auto score = drill->score()) std::tie(top.mine.score, top.theirs.score) = *score;
        if (const auto left = drill->clock(); left && drill->wait() <= 0) top.clock = std::ceil(*left);
    }
    if (const Spike* s = spikeHere()) top.spike = s->state() == Spike::Planted && drill->wait() <= 0;
    // the free game of a map starts where the defenders do
    if (deathmatch || skirmish) top.role = GameHud::Role::None;
    else if (drill ? !drill->attacks() : level.hasMap && !level.isBackdrop) top.role = GameHud::Role::Defender;
    else if (drill) top.role = GameHud::Role::Attacker;
    gameHud.drawTop(top);
    if (!drill) return;
    if (const Drill::News news = drill->news(); !news.text.empty())
        gameHud.drawOutcome({news.text, news.with, news.good, news.since, news.left});
}

void App::hudBoard() {
    const auto percent = [](int part, int all) { return std::to_string(all ? 100 * part / all : 0) + "%"; };
    const auto text = [](int n) { return std::to_string(n); };
    GameHud::Board board{agentInUse, nameOf(agentInUse), level.name.empty() ? "" : "[ " + textOf(level.name) + " ]", alive, {}};
    const Scoreboard& s = scoreboard;
    if (spikeMatch) return hudTeams();
    if (rhythm) {
        const RhythmStage::Standing r = rhythm->standing();
        char accuracy[16];
        std::snprintf(accuracy, sizeof accuracy, "%.1f%%", r.accuracy * 100);
        if (!r.title.empty()) board.place = r.title;
        board.columns = {{"SCORE", 0, {text(r.score)}}, {"ACCURACY", 0, {accuracy}}, {"COMBO", 0, {text(r.combo)}},
            {"BEST", 0, {text(r.bestCombo)}}, {"PERFECT", 0, {text(r.perfects)}}, {"OK", 0, {text(r.oks)}}, {"MISS", 0, {text(r.misses)}}};
    } else if (deathmatch) {
        std::vector<GameHud::Standing> rows;
        for (const Deathmatch::Standing& t : deathmatch->table()) {
            const AgentBody* a = t.who >= 0 ? botRenderer.agents.at(t.agent) : nullptr;
            const bool me = t.who < 0;
            rows.push_back({me ? agentInUse : a ? a->file : "", me ? (program.client ? program.client->me.name : "Me") : a ? nameOf(a->file) : "Bot", t.kills, t.deaths, t.best, me, t.alive});
        }
        return gameHud.drawStandings(rows, std::string("DEATHMATCH  -  FIRST TO ") + text(Deathmatch::kKills));
    } else if (drill) {
        board.place = drillTitle;
        board.columns = {{"KILLS", 0, {text(s.kills)}}, {"DEATHS", 0, {text(deaths)}}, {"ACCURACY", 0, {percent(s.hits, s.shots)}},
            {"HS %", 0, {percent(s.head, s.hits)}}};
        for (const auto& [name, value] : drill->columns()) board.columns.push_back({name, 0, {value}});
    } else {
        // nobody plays from afar: the ping never changes
        board.columns = {{"ULTIMATE", 144, {abilities ? text(abilities->ultimate.now) + " / " + text(abilities->ultimate.most) : "0 / 7"}}, {"KDA", 144, {text(s.kills), text(deaths), "0"}},
            {"LOADOUT", 180, {}, loadout[0].empty() ? loadout[1] : loadout[0]}, {"PING", 66, {"0"}}};
    }
    for (GameHud::Column& c : board.columns)
        if (c.width == 0) c.width = GameHud::Board::kColumns / float(board.columns.size());
    gameHud.drawBoard(board);
}

void App::hudInfo() {
    if (!gameHud.art.ready()) return;
    gameHud.art.begin(screenSize());
    const auto whole = [](float v) { return std::to_string(int(std::lround(v))); };
    const auto ms = [](double v) {
        char b[24];
        std::snprintf(b, sizeof b, "%.1fms", v);
        return std::string(b);
    };
    // each one as text, as a graph, or both
    const struct { const char* name; float mode, now; std::string text; } all[kStats]{{"Client FPS", settings.statFps, averageFps, whole(averageFps)}, {"1% Low", settings.statLow, worstFps, whole(worstFps)},
        {"CPU (Game) Time", settings.statGame, float(cost.game), ms(cost.game)}, {"CPU (Render) Time", settings.statRender, float(cost.render), ms(cost.render)},
        {"GPU Render Time", settings.statGpu, float(cost.gpu), ms(cost.gpu)}, {"Used Physical Memory", settings.statMemory, memoryMb, whole(memoryMb) + "MB"},
        {"Speed", settings.statSpeed, horizontalSpeed(player), whole(horizontalSpeed(player))}};
    constexpr size_t kKept = 90;
    constexpr double kEach = .1;
    const bool keeps = time - statsAt > kEach;
    if (keeps) statsAt = time;
    std::vector<std::pair<std::string, std::string>> stats;
    float y = 250;
    for (size_t k = 0; k < kStats; k++) {
        const int mode = int(all[k].mode);
        if (mode == 1 || mode == 3) stats.push_back({all[k].name, all[k].text});
        std::vector<float>& past = statsPast[k];
        // what changes with each frame is measured here, and not only twice per second
        if (mode < 2) {
            past.clear();
            continue;
        }
        if (keeps && averageFps > 0) past.push_back(k == 0 ? std::min(float(1 / std::max(frameGap, 1e-4)), averageFps * 1.4f) : all[k].now);
        if (past.size() > kKept) past.erase(past.begin());
        gameHud.drawGraph(y, all[k].name, all[k].text, past, kKept);
        y += 62;
    }
    if (updateReady()) stats.push_back({"New version", "Esc"});
    gameHud.drawStats(stats);
}
