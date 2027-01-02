// The matches in rounds played by the bots of the deathmatch: five against five with the spike, and the skirmish of one against one. How they start,
// the next round, planting, and, once the player is out, looking over the shoulder of its squad or going on in the body of one of them.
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
    if (!spikeView.isReady() && isCurrent(spikeFile, SpikeView::kVersion) && spikeView.init(renderer, spikeFile, spikeError)) botRenderer.defuser = spikeView.defuser();
    wantsSpikeMatch = !spikeView.isReady();
    if (wantsSpikeMatch) return;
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
    giveBackLoadout();
    if (skirmish) skirmish->arm(gunInHand());
    brawl->nextRound();
    squad = {};
    standAtStart();
    life = kFullLife;
    resetParts();
    bots.list.clear();
    bots.shots.clear();
    bots.wounds.clear();
    bots.steps.clear();
    if (weapon.ready()) weapon.reset();
}

// The player took the weapon of the ally it went on with.
void App::giveBackLoadout() {
    if (!squad.took) return;
    squad.took = false;
    const auto had = squad.loadout;
    const int which = std::min(squad.hand, 1);
    loadout = had;
    if (!had[size_t(which)].empty()) use(had[size_t(which)], skinInUse[had[size_t(which)]]);
    hand = squad.hand;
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

// Behind its shoulder, where it looks.
void App::watchSquad() {
    const Bot* b = watched();
    if (!b) {
        if (squad.seen) camera = squad.camera;
        return;
    }
    constexpr float kBack = 190, kSide = 38, kUp = 22, kProbe = 14;
    const float pitchOf = b->before.pitch + (b->motion.pitch - b->before.pitch) * drawAlpha;
    const float look = b->before.look + std::remainder(b->motion.look - b->before.look, 6.2831853f) * drawAlpha;
    if (!std::exchange(squad.smooth, true)) squad.yaw = look, squad.tilt = pitchOf;
    const float k = 1 - std::exp(-dt * 14);
    squad.yaw = std::remainder(squad.yaw + std::remainder(look - squad.yaw, 6.2831853f) * k, 6.2831853f);
    squad.tilt += (pitchOf - squad.tilt) * k;
    camera.yaw = yaw = squad.yaw;
    camera.tilt = pitch = std::clamp(squad.tilt, -1.2f, 1.2f);
    camera.fovH = 103;
    const Vec3 feet = b->ant.pos + (b->j.pos - b->ant.pos) * drawAlpha, head = feet + Vec3{0, 0, bots.head(*b)};
    const Vec3 ahead{std::cos(camera.yaw) * std::cos(camera.tilt), std::sin(camera.yaw) * std::cos(camera.tilt), std::sin(camera.tilt)}, aside{-std::sin(camera.yaw), std::cos(camera.yaw), 0};
    const Vec3 to = head + aside * kSide + Vec3{0, 0, kUp} - ahead * kBack, way = to - head;
    const float reach = std::sqrt(dot(way, way));
    const RayHit wall = level.world().raycast(head, head + way * ((reach + kProbe) / reach));
    camera.eye = wall.found ? head + way * (std::max(0.f, (reach + kProbe) * wall.t - kProbe) / reach) : to;
    squad.camera = camera;
    squad.seen = true;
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
    if (clicked[ActUse]) takeOver(squad.who);
}

void App::takeOver(int who) {
    if (!spikeMatch || !spikeMatch->canTake(who) || size_t(who) >= bots.list.size()) return;
    Bot& b = bots.list[size_t(who)];
    if (!b.alive) return;
    const std::string gun = gunName(b.gun);
    dropDefuse(false);
    player = previousPlayer = shown = b.j;
    yaw = b.yaw;
    pitch = b.motion.pitch;
    life = std::clamp(b.life, 1.f, kFullLife);
    alive = true;
    const auto* body = botRenderer.agents.at(b.agent);
    chat.say(ChatLog::Channel::Match, "You go on as " + (body ? nameOf(body->file) : std::string("your ally")), time);
    spikeMatch->take(who);
    b.alive = b.exists = false;
    b.tDeath = 0;
    bots.rise();
    if (!std::exchange(squad.took, true)) squad.loadout = loadout, squad.hand = hand;
    squad.seen = false;
    weapon.refill(gun);
    use(gun, skinInUse[gun]);
    triggerReleased = false;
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
    if (spikeMatch->carrier() != SpikeMatch::kPlayer || defuse.since >= 0) return;
    // the spike among what it carries
    const auto& keys = settings.keys.t[ActSpike];
    const int key = keys[0] ? keys[0] : keys[1];
    const ImVec2 box{art.width() - 106, 636};
    art.blur(box, {86, 76}, 6);
    art.rect(box, {86, 76}, HudColor{1, 1, 1, .1f});
    art.rect({box.x + 83, box.y}, {3, 76}, kFriend);
    art.image("spike_planted", {box.x + 18, box.y + 1}, {50, 50});
    const float wide = keyIcon::width(art, key) * .7f;
    keyIcon::draw(art, key, {box.x + 43 - wide / 2 / .7f, box.y + 44}, .9f);
}

// Who is being watched, and what can be done about it.
void App::hudWatched() {
    const Bot* b = watched();
    if (!b) return;
    HudArt& art = gameHud.art;
    const auto* body = botRenderer.agents.at(b->agent);
    const float m = art.width() / 2, top = 866;
    constexpr float kWide = 430, kTall = 92;
    gameHud.drawFrame({m - kWide / 2, top}, {kWide, kTall}, HudColor{.05f, .1f, .12f, .55f});
    if (body) art.image(art.find("face:" + body->file), {m - kWide / 2 + 10, top + 10}, {72, 72});
    const float x = m - kWide / 2 + 98;
    art.text(HudArt::Medium, 9, {x, top + 12}, "SPECTATING", HudColor{1, 1, 1, .6f}, {0, 0, 0, 0}, 1, 1.6f);
    art.text(HudArt::Title, 21, {x, top + 22}, upper(body ? nameOf(body->file) : "ALLY"), HudColor{1, 1, 1, .95f});
    const float full = std::clamp(b->life / kFullLife, 0.f, 1.f);
    art.rect({x, top + 72}, {190, 6}, HudColor{1, 1, 1, .2f});
    art.rect({x, top + 72}, {190 * full, 6}, full < .4f ? HudColor{.87f, .2f, .18f} : kFriend);
    if (const HudImage* gun = art.find("gun:" + std::string(gunName(b->gun)))) {
        const float s = std::min(104 / gun->w, 34 / gun->h);
        art.image(gun, {m + kWide / 2 - 14 - gun->w * s, top + 44 - gun->h * s / 2}, {gun->w * s, gun->h * s}, HudColor{1, 1, 1, .9f});
    }
    const auto hint = [&](float at, Action action, const char* what) {
        const auto& keys = settings.keys.t[action];
        const int key = keys[0] ? keys[0] : keys[1];
        const float icon = keyIcon::width(art, key);
        keyIcon::draw(art, key, {at, top + kTall + 10});
        art.text(HudArt::Medium, 11, {at + icon + 6, top + kTall + 17}, what, HudColor{1, 1, 1, .9f}, HudColor{0, 0, 0, .4f});
        return at + icon + 6 + art.measure(HudArt::Medium, 11, what).x + 26;
    };
    float at = m - 250;
    at = hint(at, ActFire, "NEXT");
    at = hint(at, ActAim, "PREVIOUS");
    if (spikeMatch->canTake(squad.who)) hint(at, ActUse, "TAKE CONTROL");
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
    if (spikeMatch) kit.note("Four bots play with you against five. First to 13, the sides change after 12 rounds, and at 12 to 12 one round decides. Hold the spike key on a site "
        "to plant, or next to it to defuse. Once you are out, you watch your squad and can take control of whoever is still alive.");
    else kit.note("You against one bot with the same weapon. The ends change after each round, and the first to 10 wins.");
}
