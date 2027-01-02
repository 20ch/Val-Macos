// The matches in rounds played by the bots of the deathmatch: five against five with the spike, and the skirmish of one against one. How they start,
// the next round, planting, and, once the player is out, seeing through the eyes of its squad.
// The rules are in game/spike_match and game/skirmish.
#include "app/app.h"
#include "app/hud_style.h"
#include "app/game_hud/key_icon.h"
#include "app/menu/client/client_parts.h"
#include "game/modes/ranks.h"
#include <algorithm>
#include <cmath>
#include <utility>

namespace {
    constexpr double kFalls = 1.7;  // seconds of the own death before the squad is seen
    constexpr HudColor kFriend{.0931f, .7305f, .552f};
}

bool App::playMatch(const std::filesystem::path& what) {
    if (what == kDeathmatch) playDeathmatch();
    else if (what == kSpikeMatch) playSpikeMatch();
    else if (what == kSkirmish) playSkirmish();
    else return false;
    return true;
}

// Where the spike goes is in its own file, which is read from the game the first time: until then it waits (pollSpike calls again).
void App::playSpikeMatch() {
    if (!level.hasMap || level.isBackdrop) return;
    if (!spikeView.isReady() && isCurrent(spikeFile, SpikeView::kVersion) && spikeView.init(renderer, spikeFile, spikeError)) {
        botRenderer.defuser = spikeView.defuser();
        botRenderer.spike = spikeView.inTheirHands();
    }
    wantsSpikeMatch = !spikeView.isReady();
    if (wantsSpikeMatch) return;
    if (!theirs.opened) theirs.opened = theirs.weapon.init(renderer, theirs.error);  // now, as it takes a moment
    std::vector<Deathmatch::Spot> starts;
    for (const auto& p : level.map.spawnPoints) starts.push_back({p.pos, p.yaw});
    auto match = std::make_unique<SpikeMatch>(level.world(), ways.valid() ? ways.get() : nullptr, starts, spikeView.sites(textOf(level.name)));
    if (!match->isReady()) {
        chat.say(ChatLog::Channel::Error, "This map does not say where the spike goes.", time);
        return;
    }
    if (test.hasPosition) match->forced = Deathmatch::Spot{test.position, test.yaw}, match->first = true;
    drillFile.clear();
    editor.reset();
    deathmatch = nullptr;
    skirmish = nullptr;
    brawl = spikeMatch = match.get();
    drill = std::move(match);
    squad = {};
    duels.clear();
    enterMatch(SpikeMatch::place(), "Spike 5v5");
    ui.menuOpen = ui.shopOpen = false;
}

void App::playSkirmish() {
    if (!level.arena) return;
    const auto& ends = *level.arena;
    auto match = std::make_unique<Skirmish>(level.world(), ways.valid() ? ways.get() : nullptr, std::array<Deathmatch::Spot, 2>{{{ends[0], 0}, {ends[1], 3.1415927f}}});
    drillFile.clear();
    editor.reset();
    deathmatch = nullptr;
    spikeMatch = nullptr;
    brawl = skirmish = match.get();
    drill = std::move(match);
    squad = {};
    duels.clear();
    skirmish->arm(gunInHand());
    enterMatch(Skirmish::place(), "Skirmish");
    ui.menuOpen = ui.shopOpen = false;
}

void App::standAtStart() {
    const Deathmatch::Spot s = brawl->start();
    level.start = {};
    level.start.pos = s.pos + Vec3{0, 0, 1};
    level.startYaw = s.yaw;
    backToStart();
}

void App::nextRound() {
    if (skirmish) skirmish->arm(gunInHand());
    brawl->nextRound();
    squad = {};
    duels.clear();
    standAtStart();
    life = kFullLife;
    resetParts();
    bots.list.clear();
    bots.shots.clear();
    bots.wounds.clear();
    bots.steps.clear();
    if (weapon.ready()) weapon.reset();
}

// The ally the player looks at; null: nobody, or it is not time yet.
const Bot* App::watched() {
    if (!spikeMatch || alive || life > 0 || now() - diedAt < kFalls) return nullptr;
    const auto lives = [&](int who) { return who >= 0 && who < SpikeMatch::kAllies && size_t(who) < bots.list.size() && bots.list[size_t(who)].alive && !spikeMatch->isOut(who); };
    if (!lives(squad.who)) {
        const int before = std::max(squad.who, -1);
        squad.who = -1;
        for (int k = 1; k <= SpikeMatch::kAllies && squad.who < 0; k++)
            if (const int who = (before + k) % SpikeMatch::kAllies; lives(who)) squad.who = who;
        squad.smooth = false;
    }
    return squad.who >= 0 ? &bots.list[size_t(squad.who)] : nullptr;
}

// Through its eyes, with its weapon in the hands.
void App::watchSquad() {
    squad.inside = false;
    const Bot* b = watched();
    if (!b) {
        if (squad.seen) camera = squad.camera;
        return;
    }
    const float pitchOf = b->before.pitch + (b->motion.pitch - b->before.pitch) * drawAlpha;
    const float look = b->before.look + std::remainder(b->motion.look - b->before.look, 6.2831853f) * drawAlpha;
    if (!std::exchange(squad.smooth, true)) {
        squad.yaw = look;
        squad.tilt = pitchOf;
        squad.since = time;
        theirs.reloads = false;
    }
    const float k = 1 - std::exp(-dt * 20);
    squad.yaw = std::remainder(squad.yaw + std::remainder(look - squad.yaw, 6.2831853f) * k, 6.2831853f);
    squad.tilt += (pitchOf - squad.tilt) * k;
    yaw = squad.yaw;
    pitch = std::clamp(squad.tilt, -1.2f, 1.2f);
    holdTheirs(*b);
    const Deviation recoil = theirs.ready ? theirs.weapon.camera() : Deviation{};
    camera.yaw = yaw + recoil.lateral * .0174532925f;
    camera.tilt = pitch + recoil.vertical * .0174532925f;
    const float eyes = b->ant.eye + b->ant.smooth + (b->j.eye + b->j.smooth - b->ant.eye - b->ant.smooth) * drawAlpha;
    camera.eye = b->ant.pos + (b->j.pos - b->ant.pos) * drawAlpha + Vec3{0, 0, eyes};
    camera.fovH = zoomedFov(theirs.ready ? theirs.weapon.zoom() : 1);
    squad.camera = camera;
    squad.seen = squad.inside = true;
}

// The gun it has, with what it does with it. Its files are read in the background, and until then nothing is in front.
void App::holdTheirs(const Bot& b) {
    TheirHands& t = theirs;
    const std::string gun = gunName(b.gun);
    if (std::exchange(t.gun, gun) != gun) t.asked = t.ready = false;
    if (!t.asked && isCurrent(weaponFile(gun))) {
        t.weapon.silent = true;  // its shots are heard from where it is, as the ones of everybody
        t.weapon.tracers = false;
        t.weapon.keeps = 3;
        t.weapon.crosses = [](const World&, const Vec3&, const Vec3&, float) { return BulletPath{}; };
        if (t.opened) t.weapon.ask(renderer, gun, weaponFile(gun).wstring(), L"");
        t.asked = true;
    }
    if (t.opened && t.asked && !t.ready && t.weapon.receive(sound, t.error) == 1) t.ready = true;

    const auto* body = botRenderer.agents.at(b.agent);
    const std::string agent = body ? body->file : "";
    if (t.load.valid() && t.load.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
        try {
            t.hands[t.loading] = t.load.get();
        } catch (const std::exception&) {
            t.hands[t.loading] = nullptr;
        }
    }
    if (!agent.empty() && !t.hands.contains(agent) && !t.load.valid() && isCurrent(handsFile(handsFolder, agent), kHandsVersion)) {
        t.loading = agent;
        t.load = std::async(std::launch::async, [d = renderer.dev(), file = handsFile(handsFolder, agent)]() -> std::shared_ptr<const Hands> { return readHands(d, file); });
    }
    const auto own = t.hands.find(agent);
    t.weapon.hands = own != t.hands.end() && own->second ? own->second : weapon.hands;
    if (!t.ready) return;

    const bool reloading = b.reloading;
    WeaponButtons buttons;
    buttons.shoot = b.nShot > 0 && b.tFlash < .1f;
    buttons.aim = b.zoomed;
    buttons.reload = reloading && !t.reloads;
    t.reloads = reloading;
    const float fastest = settings.mov.maxSpeed * t.weapon.num().speed, goes = horizontalSpeed(b.j);
    const bool low = b.j.height < settings.mov.height - 1;
    t.weapon.walking = b.j.vel;
    t.weapon.pace = goes / std::max(1.f, fastest * (low ? settings.mov.crouchFactor : 1.f));
    if (!t.weapon.reloading()) t.weapon.bullets = std::max(b.magazine, buttons.shoot ? 1 : 0);
    if (buttons.reload) t.weapon.bullets = 0;
    t.weapon.leftHanded = settings.leftHanded > 0;
    t.weapon.update(dt, buttons, {goes / std::max(1.f, fastest), b.j.onGround, low, false}, camera.eye, yaw, pitch, level.world(), sound);
    t.weapon.errors.clear();
}

void App::squadKeys() {
    if (skirmish && skirmish->wait() > 0) skirmish->arm(gunInHand());
    if (!spikeMatch) return;
    if (ui.shopOpen && !test.shop && spikeMatch->phase() != SpikeMatch::Phase::Buy) ui.shopOpen = false;  // one buys before the round
    if (alive) {
        // whoever does not want it leaves it on the ground
        const Vec3 ahead{std::cos(yaw), std::sin(yaw), 0};
        if (clicked[ActSpike] && spikeMatch->carrier() == SpikeMatch::kPlayer && !spikeMatch->canPlant(player.pos)) {
            const RayHit wall = level.world().raycast(player.pos + Vec3{0, 0, 60}, player.pos + Vec3{0, 0, 60} + ahead * 190);
            Vec3 at = player.pos + ahead * (wall.found ? std::max(0.f, 190 * wall.t - 30) : 160.f);
            if (const RayHit floor = level.world().raycast(at + Vec3{0, 0, 60}, at - Vec3{0, 0, 400}); floor.found) at.z = at.z + 60 - 460 * floor.t;
            spikeMatch->drop(at);
        }
        return;
    }
    if (!watched()) return;
    const int turn = int(clicked[ActFire]) - int(clicked[ActAim]);
    for (int k = 1; turn && k < SpikeMatch::kAllies; k++) {
        const int who = ((squad.who + turn * k) % SpikeMatch::kAllies + SpikeMatch::kAllies) % SpikeMatch::kAllies;
        if (size_t(who) >= bots.list.size() || !bots.list[size_t(who)].alive) continue;
        squad.who = who;
        squad.smooth = false;
        break;
    }
}

// Over the head of each ally: who it is, as far as it may be.
void App::hudSquad() {
    if (!spikeMatch) return;
    HudArt& art = gameHud.art;
    float mv[16];
    cameraMatrix(viewCamera(), renderer.aspect(), mv);
    for (int who = 0; who < SpikeMatch::kAllies && size_t(who) < bots.list.size(); who++) {
        const Bot& b = bots.list[size_t(who)];
        if (!b.alive || (!alive && who == squad.who)) continue;
        const Vec3 p = b.ant.pos + (b.j.pos - b.ant.pos) * drawAlpha + Vec3{0, 0, bots.head(b) + 42};
        const float w = mv[12] * p.x + mv[13] * p.y + mv[14] * p.z + mv[15];
        if (w < 60) continue;
        const ImVec2 at{(1 + (mv[0] * p.x + mv[1] * p.y + mv[2] * p.z + mv[3]) / w) * art.width() / 2, (1 - (mv[4] * p.x + mv[5] * p.y + mv[6] * p.z + mv[7]) / w) * 540};
        if (at.x < -60 || at.x > art.width() + 60 || at.y < 0 || at.y > 1080) continue;
        const float seen = std::clamp(1.25f - w / 5200, .35f, .9f);
        const auto* body = botRenderer.agents.at(b.agent);
        art.centered(HudArt::Medium, 9.5f, {at.x, at.y - 15}, body ? nameOf(body->file) : "Ally", HudColor{.55f, 1, .86f, seen}, HudColor{0, 0, 0, .55f * seen}, .4f);
        art.diamond(at, 4, kFriend.faded(seen), true);
        if (spikeMatch->carrier() == who) art.image("spike_planted", {at.x - 15, at.y - 54}, {30, 30}, HudColor{1, 1, 1, seen});
    }
    if (!alive) return hudWatched();
}

// Who is being watched: its life and its weapon where the ones of the player are, and SpectatorWidget.
void App::hudWatched() {
    hudReport();
    const Bot* b = watched();
    if (!b) return;
    const auto [health, armor] = lifeAndArmor(b->life);
    gameHud.drawLife(health, armor, 50);
    const std::string gun = gunName(b->gun);
    const bool known = theirs.ready && theirs.weapon.name() == gun;
    if (known) gameHud.drawAmmo(gun, b->magazine, theirs.weapon.num().magazine, theirs.weapon.reserve, b->reloading);
    std::array<GameHud::Item, 3> items;
    const auto key = [&](size_t k) { const auto& keys = settings.keys.t[size_t(ActPrimary) + k]; return keyName(keys[0] ? keys[0] : keys[1]); };
    const int slot = slotOf(gun);
    items[size_t(slot)] = {gun, upper(gun), "", key(size_t(slot))};
    if (slot == 0) items[1] = {"Classic", "CLASSIC", "", key(1)};
    items[2] = {kKnife, "MELEE", "", key(2)};
    const auto& spike = settings.keys.t[ActSpike];
    gameHud.drawInventory(items, slot, duels.empty() && spikeMatch->carrier() == squad.who ? keyName(spike[0] ? spike[0] : spike[1]) : "");

    HudArt& art = gameHud.art;
    const auto* body = botRenderer.agents.at(b->agent);
    const float seen = std::clamp(float(time - squad.since) / .5f, 0.f, 1.f);
    constexpr float kLeft = 30, kTop = 795, kFace = 80, kWords = kLeft + 90;
    const HudColor white{1, 1, 1, seen}, shade{0, 0, 0, .4f * seen};
    art.rect({kLeft, kTop}, {1, kFace}, white.faded(.5f));
    art.rect({kLeft, kTop}, {1, 6}, white);
    art.rect({kLeft, kTop + kFace - 6}, {1, 6}, white);
    if (body) art.image(art.find("face:" + body->file), {kLeft + 1, kTop}, {kFace, kFace}, white);
    const std::string name = body ? nameOf(body->file) : "Ally";
    const ImVec2 tall = art.measure(HudArt::Medium, 18, name);
    art.text(HudArt::Medium, 18, {kWords, kTop + 40 - tall.y / 2}, name, white, shade);
    constexpr float kLine = kTop + 67;
    const auto arrow = [&](float x, float way) {
        const float u = art.unit();
        const ImVec2 p[3]{{(x - way * 2.5f) * u, (kLine - 5) * u}, {(x + way * 2.5f) * u, kLine * u}, {(x - way * 2.5f) * u, (kLine + 5) * u}};
        art.list()->AddPolyline(p, 3, white.packed(), 0, std::max(1.f, 1.3f * u));
    };
    arrow(kWords + 4, -1);
    art.image("mouse", {kWords + 9, kLine - 12}, {24, 24}, white);
    art.image("mouse_left", {kWords + 9, kLine - 12}, {24, 24}, HudColor{.0976f, .7231f, .552f, seen});
    arrow(kWords + 36, 1);
    const ImVec2 what = art.measure(HudArt::Medium, 10, "SWITCH PLAYER", .1f);
    art.text(HudArt::Medium, 10, {kWords + 46, kLine - what.y / 2}, "SWITCH PLAYER", white, shade, 1, .1f);
}

App::Duel* App::duelWith(int who) {
    if (who < 0 || size_t(who) >= bots.list.size()) return nullptr;
    for (Duel& d : duels)
        if (d.who == who) return &d;
    duels.push_back({who, bots.list[size_t(who)].agent, {}, {}, false, false, ""});
    return &duels.back();
}

void App::noteHit(const Hit& hit) {
    if (!spikeMatch || !hit.found) return;
    Duel* d = duelWith(hit.who);
    if (!d) return;
    d->out.damage += hit.damage;
    d->out.hits[size_t(std::clamp(hit.region, 0, 2))]++;
    d->killed |= hit.killed;
}

// The report of the round, once the player is out of it.
void App::hudReport() {
    if (duels.empty() || now() - diedAt < 1) return;
    GameHud::Report report;
    for (const Duel& d : duels) {
        const auto* body = botRenderer.agents.at(d.agent);
        GameHud::Report::Row r;
        r.face = body ? body->file : "";
        r.name = body ? nameOf(body->file) : "Bot";
        r.gun = d.gun;
        r.out = {d.out.damage, {d.out.hits[Head], d.out.hits[Body], d.out.hits[Leg]}};
        r.in = {d.in.damage, {d.in.hits[Head], d.in.hits[Body], d.in.hits[Leg]}};
        r.killed = d.killed;
        r.killedMe = d.killedMe;
        r.alive = size_t(d.who) < bots.list.size() && bots.list[size_t(d.who)].alive;
        report.rows.push_back(r);
        if (d.killedMe && program.client) {
            const std::vector<std::string> cards = program.client->art.names("card:");
            if (!cards.empty()) report.card = program.client->art.find("card:" + cards[std::hash<std::string>{}(r.face) % cards.size()] + ":W");
        }
    }
    std::stable_sort(report.rows.begin(), report.rows.end(), [](const auto& a, const auto& b) { return a.killedMe > b.killedMe; });
    gameHud.drawReport(report, std::clamp(float(now() - diedAt - 1) / .3f, 0.f, 1.f));
}

// Both teams, each one with its color.
void App::hudTeams() {
    std::array<std::vector<GameHud::TeamRow>, 2> rows;
    const int played = std::max(1, spikeMatch->won().first + spikeMatch->won().second + (spikeMatch->phase() == SpikeMatch::Phase::Live));
    auto table = spikeMatch->table();
    std::stable_sort(table.begin(), table.end(), [](const Deathmatch::Standing& a, const Deathmatch::Standing& b) { return a.score > b.score; });
    for (const Deathmatch::Standing& t : table) {
        const AgentBody* a = t.who >= 0 ? botRenderer.agents.at(t.agent) : nullptr;
        const bool me = t.who < 0, mine = spikeMatch->isMine(t.who);
        GameHud::TeamRow r;
        r.face = me ? agentInUse : a ? a->file : "";
        r.name = me ? (program.client ? program.client->me.name : "Me") : a ? nameOf(a->file) : "Bot";
        r.score = t.score / played, r.kills = t.kills, r.deaths = t.deaths, r.assists = t.assists;
        r.me = me, r.alive = t.alive;
        r.spike = mine && spikeMatch->carrier() == t.who;
        if (mine && t.alive) r.weapon = me ? (loadout[0].empty() ? loadout[1] : loadout[0]) : size_t(t.who) < bots.list.size() ? gunName(bots.list[size_t(t.who)].gun) : "";
        rows[mine ? 0 : 1].push_back(std::move(r));
    }
    const auto [won, lost] = spikeMatch->won();
    gameHud.drawTeams(rows[0], rows[1], won, lost, spikeMatch->attacks(), "SPIKE 5V5  -  " + mapTitle(level.name) + "  -  FIRST TO " + std::to_string(SpikeMatch::kToWin));
}

// What is special about the round that is about to start; empty: nothing.
std::string App::roundSays() const {
    if (spikeMatch) {
        const auto [won, lost] = spikeMatch->won();
        if (spikeMatch->round() > 2 * SpikeMatch::kHalfTime) return "DECIDING ROUND";
        if (spikeMatch->swaps()) return "SWITCHING SIDES";
        if (spikeMatch->isLast()) return won > lost ? "MATCH POINT" : "ENEMY MATCH POINT";
        if (spikeMatch->round() == SpikeMatch::kHalfTime) return "LAST ROUND OF THE HALF";
    }
    if (skirmish && skirmish->isLast()) return "MATCH POINT";
    return "";
}

// What whoever plays chooses there.
void App::roundsRows() {
    std::vector<std::string> ranks;
    for (const RankSkill& r : kRanks) ranks.push_back(r.name);
    int rank = int(settings.botsRank);
    kit.section(spikeMatch ? "SPIKE 5V5" : "SKIRMISH");
    if (kit.dropdown("Difficulty of the Bots", rank, ranks)) settings.botsRank = float(rank);
    kit.onOff("Show Hitboxes", settings.botsHitboxes);
    if (spikeMatch) kit.note("Four bots play with you against five: one of them stays close to you, and when you attack they go to the site you choose. First to 13, the sides change after 12 rounds, and at 12 to 12 one round decides. Hold the spike key on a site "
        "to plant, or next to it to defuse. Once you are out, you watch your squad until the next round.");
    else kit.note("You against one bot with the same weapon. The ends change after each round, and the first to 10 wins.");
}
