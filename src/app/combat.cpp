// Who hits whom: the player's bullets and knife on the bots, the bots' bullets on the player, death and respawn.
#include "app/app.h"
#include <algorithm>
#include <chrono>
#include <random>
#include <utility>

// What takes time of the bots. It needs nothing of the place: it goes on while the map is read.
void App::readBots() {
    const std::wstring file = options.map.empty() ? L"" : (dataFolder / L"Bot.bot").wstring();
    std::error_code e;
    if (file.empty() || !std::filesystem::exists(file, e)) {
        botsError = "no file";
        return;
    }
    if (!botRenderer.init(renderer, file, botSkeleton, botsError)) message(botsError, "Bots not loaded", MB_ICONWARNING);
}

void App::startBots() {
    if (!botRenderer.isReady()) return;
    const double before = now();
    bots.fixedSpots = level.botSpots;
    bots.fixedYaw = level.botYaw;
    bots.pilot = drill.get();
    auto points = !test.bots.empty() && level.botSpots.empty() && !bots.pilot ? walkablePoints(level.world(), level.start.pos + Vec3{0, 0, 2}) : std::vector<Vec3>{};
    measures.pointsMs = (now() - before) * 1000;
    bots.arm(statsOf);
    bots.init(std::move(botSkeleton), std::move(points));
    AgentPool& pool = botRenderer.agents;
    pool.only = test.agent;
    pool.init(renderer.dev(), dataFolder / L"agents", test.on ? 7u : std::random_device{}());
    pool.step({}, mode->botRules(settings, true).living, test.on);
    // the first time, or after a new agent came to the game
    if (!test.on && pool.known() < std::max<size_t>(1, agents.size())) readingAgents = agentsReader.init({"agents", textOf(dataFolder)});
}

// In tests the bots only appear when asked for.
bool App::botsActive() const {
    return botRenderer.isReady() && botRenderer.agents.ready(bots.rules.living) && mode->hasBots(settings) && (!test.on || settings.botsEnabled > 0);
}

void App::restartBots() {
    chatMatch();
    life = kFullLife;
    deaths = 0;
    matchTime = 0;
    scoreboard = {};
    gameHud.clear();
    narrator.silence(sound);
    finisher.stop(hasSound ? &sound : nullptr);
    narration.reset(test.on ? 7u : std::random_device{}());
    waitsToStart = true;
    resetParts();
    bots.reset(test.on ? 7u : std::random_device{}());
    if (drill) drill->reset(test.on ? 7u : std::random_device{}());
    if (brawl && brawl->hasRounds()) {
        squad = {};
        duels.clear();
        standAtStart();
    }
}

// Its own key: everything from the start, with the 3, 2, 1.
// The music of the end of a round. It goes on into the next one, unless the player started that one right away.
void App::roundSounds() {
    const Drill::News news = drill->news();
    if (std::exchange(roundEnded, !news.text.empty()) || !roundEnded || !gameHud.art.ready()) return;
    sound.play(gameHud.art.sounds[news.good ? HudArt::RoundWon : HudArt::RoundLost]);
}

void App::stopRoundSounds() {
    roundEnded = false;
    if (!gameHud.art.ready()) return;
    sound.stop(gameHud.art.sounds[HudArt::RoundWon]);
    sound.stop(gameHud.art.sounds[HudArt::RoundLost]);
}

void App::restartDrill() {
    stopRoundSounds();
    backToStart();
    restartBots();
    weapon.clearKills();
}

// The skins, the banners and the kills on the corner count the streak: when it is lost, all of them start again from the first kill.
void App::drillKills() {
    if (drill->number() < drillStreak) {
        weapon.clearKills();
        Weapon::match.total = Weapon::match.inRound = drill->number();
    }
    drillStreak = drill->number();
    // the last one of a round, for the skins with a finisher
    if (drill->remaining() >= 0) Weapon::match.last = drill->remaining() == 1;
    if (deathmatch) {
        const auto table = deathmatch->table();
        const auto me = std::find_if(table.begin(), table.end(), [](const Deathmatch::Standing& s) { return s.who < 0; });
        Weapon::match.last = me != table.end() && me->kills == Deathmatch::kKills - 1;
    }
    if (!hasClient()) return;
    auto& medals = program.client->me.medals;
    const int now = Weapon::match.inRound;
    if (now >= 5 && std::exchange(roundKills, now) < 5) medals[Profile::Aces]++;
    roundKills = now;
    if (!deathmatch || firstKilled) return;
    int all = 0, mine = 0;
    for (const Deathmatch::Standing& s : deathmatch->table()) all += s.kills, mine += s.who < 0 ? s.kills : 0;
    firstKilled = all > 0;
    if (all == 1 && mine == 1) medals[Profile::FirstBloods]++;
}

void App::backToStart() {
    dropDefuse(false);
    player = previousPlayer = shown = level.start;
    yaw = level.startYaw;
    pitch = 0;
    bots.rise();
    refillAbilities();
}

void App::respawn() {
    if (brawl && brawl->hasRounds()) return nextRound();
    if (deathmatch) {
        // the others go on: only the player comes back, somewhere else
        if (const auto spot = deathmatch->playerSpot()) level.start.pos = spot->pos + Vec3{0, 0, 1}, level.startYaw = spot->yaw;
        backToStart();
        life = kFullLife;
        deathmatch->playerBack();
        if (weapon.ready()) weapon.reset();
        return;
    }
    backToStart();
    life = kFullLife;
    resetParts();
    bots.list.clear();
    bots.shots.clear();
    bots.steps.clear();
    if (drill) drill->playerBack();
    if (weapon.ready()) weapon.reset();
}

constexpr int kBones = 1024;  // a rider of Impacts: place of the bot times this, plus the bone

void App::connectCombat() {
    impacts.carrier = [this](int rider, Matrix& m) {
        const size_t who = size_t(rider / kBones);
        if (who >= bots.list.size() || !bots.list[who].alive) return false;
        const auto all = bots.bones(bots.list[who], drawAlpha);
        if (size_t(rider % kBones) >= all.size()) return false;
        m = all[size_t(rider % kBones)];
        return true;
    };
    weapon.onKill = [this](int turn, bool head, int state) {
        return banner.show(sound, turn, head, state, now(), Weapon::match.victim);
    };
    weapon.onShoot = [this](std::vector<Bullet>& bullets, const Damage& damage, bool isNew) { playerShot(bullets, damage, isNew); };
    knife.onKill = weapon.onKill;
    weapon.onSpeak = knife.onSpeak = [this](std::shared_ptr<SoundEvent> line, int priority) { narrator.speak(sound, std::move(line), priority, priority >= 3); };
    knife.onSwing = [this](const KnifeSwing& swing, int which) { knifeSwing(swing, which); };
}

// The bullets that reach the area of the orbs leave no mark behind it: the canvas shows where they passed.
void App::rhythmShot(std::vector<Bullet>& bullets) {
    hitSound(rhythm->shoot(bullets, 1. / std::max(weapon.num().shot.fireRate, .1f)));
}

void App::hitSound(Judgement judgement) {
    hitSounds.play(sound, int(settings.hitSound), judgement, test.on ? test.volume : settings.hitVolume, botRenderer.sounds);
}

// The kill sound, and what the skin says with it, belong to the banner: with the banner off the kill only counts.
bool App::showsBanner() const { return (rhythm ? settings.musicBanner : settings.killBanner) > 0; }

void App::celebrateKill(Weapon& by, bool head) {
    Weapon::match.loops = settings.loopKills > 0;
    showsBanner() ? by.killSound(sound, head, abilityKill) : by.silentKill();
    if (abilities && !abilityKill) abilities->killed(false);
}

// Counters and effects of the skins see each perfect as a kill. The kills of a song start from zero.
void App::rhythmKills() {
    const RhythmStage::News news = rhythm->takeNews();
    if (news.started) weapon.clearKills();
    for (int k = 0; k < news.perfects; k++) celebrateKill(weapon);
}

void App::feedKill(const Hit& hit, const std::string& weaponName, bool wall) {
    gameHud.killed({fighter(-1), fighter(hit.agent), weaponName, hit.region == Head, wall, Weapon::match.inRound}, time);
}

void App::hitEffect(const Hit& hit, const Vec3& at, const Vec3& dir, float falloff) {
    impacts.body(at, dir, hit.region == Head ? 1 : hit.region == Leg ? 2 : 0, hit.killed, settings.blood > 0, hit.dist, falloff,
        hit.killed || hit.who < 0 ? -1 : hit.who * kBones + hit.bone);
}

void App::playerShot(std::vector<Bullet>& bullets, const Damage& damage, bool isNew) {
    if (rhythm) return rhythmShot(bullets);
    if (!botsActive() || (drill && drill->wait() > 0)) return hitParts(bullets, damage);
    bool body = false, head = false;
    int dead = 0;
    std::vector<std::pair<Hit, bool>> kills;  // through a wall or not
    for (Bullet& b : bullets) {
        const Hit c = bots.shoot(b.from, b.dir, b.path.until, damage, drawAlpha, &b.path, bullets.size() > 1);
        scoreboard.shot(c, std::exchange(isNew, false));
        noteHit(c);
        damageDealt += long(c.damage);
        b.didHit = c.found;
        b.hitAt = c.dist;
        if (!c.found) continue;
        hitEffect(c, b.from + b.dir * c.dist, b.dir, damage.falloff(c.dist) * b.path.left(c.dist));
        (c.region == Head ? head : body) = true;
        dead += c.killed;
        if (!c.killed) continue;
        Weapon::match.victim = botRenderer.agents.portrait(c.agent);
        kills.emplace_back(c, b.path.left(c.dist) < 1);
    }
    hitParts(bullets, damage);
    if (head || body) sound.play(botRenderer.sounds[head ? 1 : 0]);
    if (dead) {
        celebrateKill(weapon, head);
        for (const auto& [hit, wall] : kills) feedKill(hit, weapon.name(), wall);
        finish(weapon, kills.back().first.who);
        for (size_t i = 0; i < kills.size(); i++) narrateKill(kills[i].first, false, int(kills.size() - 1 - i));
        gainFromKill();
    }
}

void App::knifeSwing(const KnifeSwing& g, int which) {
    Vec3 where;
    const Hit c = botsActive() ? bots.strike(knifeEye, knifeDir, g, level.world(), where, drawAlpha) : Hit{};
    if (!c.found) {
        const RayHit i = level.world().raycast(knifeEye, knifeEye + knifeDir * g.range);
        if (i.found) {
            knife.struck();
            if (i.part >= 0) parts.damage(i.part, g.damage);
            impacts.swing(knifeEye + knifeDir * (g.range * i.t), dot(i.n, knifeDir) > 0 ? i.n * -1 : i.n, knifeDir, which,
                brings(knife, {"VFX"}) ? plainColor(knife.skinColor()) : "");
            if (hasSound) surfaceSounds.knife(sound, knife.hitSound(), i.surface, g.range * i.t);
        }
        return;
    }
    knife.struck();
    scoreboard.kill(c);
    noteHit(c);
    hitEffect(c, where, knifeDir, 1);
    sound.play(botRenderer.sounds[0]);
    if (c.killed) {
        Weapon::match.victim = botRenderer.agents.portrait(c.agent);
        celebrateKill(knife);
        finish(knife, c.who);
        feedKill(c, kKnife, false);
        narrateKill(c, true);
        gainFromKill();
    }
}

Whence App::sideOf(const Vec3& from, const Vec3& ear) const {
    const Vec3 d = from - ear;
    const float n = std::max(1.f, std::sqrt(dot(d, d))), s = std::sin(yaw), c = std::cos(yaw), flat = d.x * c + d.y * s, ahead = std::cos(pitch), up = std::sin(pitch);
    return {(-d.x * s + d.y * c) / n, (flat * ahead + d.z * up) / n, (d.z * ahead - flat * up) / n};
}

// Nothing muffles while the ways of the map are still being found.
float App::detourTo(const Vec3& at, const Vec3& ear) const {
    using namespace std::chrono_literals;
    return ways.valid() && ways.wait_for(0s) == std::future_status::ready ? ways.get()->detour(level.world(), ear, at) : 0;
}

void App::hearSteps(const Vec3& ear) {
    if (hasSound)
        for (const BotStep& s : bots.steps)
            if (const AgentBody* a = botRenderer.agents.at(s.agent)) {
                const Vec3 d = s.at - ear;
                surfaceSounds.stepOf(sound, a->file, s.foot, surfaceUnder(s.at, groundSurface), std::sqrt(dot(d, d)), sideOf(s.at, ear), detourTo(s.at + Vec3{0, 0, 60}, ear));
            }
    bots.steps.clear();
}

// Around each one who has just come back in a deathmatch, and around the player too.
void App::hearShields(const Vec3& ear) {
    if (!hasSound || !deathmatch || botRenderer.shield.sound.empty()) return;
    SoundEvent& e = botRenderer.shield.sound[0];
    shieldsHeard.resize(bots.list.size() + 1);
    for (size_t k = 0; k < shieldsHeard.size(); k++) {
        const bool mine = k == bots.list.size(), is = mine ? alive && deathmatch->isShielded(Deathmatch::kPlayer) : bots.list[k].alive && deathmatch->guards(k);
        constexpr float kFar = 1500;  // ours: the sound of the game is measured for who is near
        const Vec3 at = mine ? ear : bots.list[k].j.pos, d = at - ear;
        const float away = std::sqrt(dot(d, d));
        static const std::vector<std::vector<float>> curves(8, [] {
            std::vector<float> c(41);
            for (size_t i = 0; i < c.size(); i++) c[i] = std::max(0.f, 1 - float(i) / 12);
            return c;
        }());
        const bool heard = is && away < kFar;
        if (heard && !shieldsHeard[k]) sound.playFollowed(e, curves, away, mine ? Whence{} : sideOf(at, ear), 0, int(k));
        else if (heard) sound.follow(e, curves, away, mine ? Whence{} : sideOf(at, ear), int(k));
        else if (shieldsHeard[k]) sound.stop(e, int(k));
        shieldsHeard[k] = heard;
    }
}

// What the body of the player falls with: the knife leaves its place to the weapon on the back.
BotGun App::gunInHand() const {
    const std::string& name = hand < 2 ? loadout[size_t(hand)] : loadout[0].empty() ? loadout[1] : loadout[0];
    for (int g = 0; g < kBotGuns; g++)
        if (name == gunName(BotGun(g))) return BotGun(g);
    return BotGun::Classic;
}

// Whoever kills while falling, or with what it left behind, stays dead: with the life back and the match waiting for it to come back, it went to
// the start two seconds later in the middle of a fight.
void App::gainFromKill() {
    if (life > 0) life = mode->lifeAfterKill(life, settings);
}

void App::die(int region, const Vec3& dir) {
    deaths++;
    if (drill) drill->playerDied();
    diedAt = now();
    if (usesAbilities()) abilities->drop();
    const AgentBody* body = botRenderer.agents.at(AgentPool::kPlayer);
    bots.fall(player, yaw, pitch, gunInHand(), region, dir, body ? AgentPool::kPlayer : -1, body ? body->body : 0);
    Weapon::match.inRound = 0;  // another life, another round
}

// In a deathmatch: the blood, the cry and the line of the kill.
void App::seeWounds(const Vec3& eye) {
    constexpr float kFar = 6000;
    for (const BotWound& w : bots.wounds) {
        const Vec3 d = w.at - eye;
        const float away = std::sqrt(dot(d, d));
        Hit h;
        h.region = w.region;
        h.killed = w.killed;
        h.dist = away;
        h.who = w.who;
        if (away < kFar) hitEffect(h, w.at, w.dir, 1);
        if (!w.killed) continue;
        if (narrates())
            if (const AgentBody* a = botRenderer.agents.at(w.agent)) narrator.deathOf(sound, a->file, away, sideOf(w.at, eye));
        gameHud.killed({fighter(w.byAgent, w.by), fighter(w.agent, w.who), gunName(w.gun), w.region == Head, w.wall, brawl ? brawl->streakOf(w.by) : 0}, time);
    }
    bots.wounds.clear();
}

void App::suffer(const Vec3& eye) {
    for (const BotShot& b : bots.shots) {
        const Vec3 d = b.from - eye;
        const float n = std::max(1.f, std::sqrt(dot(d, d)));
        if (hasSound)
            sound.playDistant(botRenderer.shot[size_t(b.gun)], botRenderer.curves[int(b.gun)], n, sideOf(b.from, eye),
                surfaceSounds.shotMuffle(detourTo(b.from, eye)));
        measures.shotsAgainst++;
        if (!botRenderer.isSilenced(b.gun) && b.at < 0) gameHud.danger(b.who, b.from, time);
        // who shoots without seeing leaves its marks on the wall: they say where the shots come through
        if (b.blind && bots.crosses)
            for (const Touch& touch : bots.crosses(level.world(), b.from, b.dir, b.dist + 600, b.gun).touches) {
                impacts.wall(b.from, b.dir, touch, gunName(b.gun), "", nullptr);
                const Vec3 at = b.from + b.dir * touch.dist, off = at - eye;
                if (hasSound) surfaceSounds.impact(sound, touch.kind, touch.surface, std::sqrt(dot(off, off)), sideOf(at, eye));
            }
        if (b.damage <= 0 || life <= 0 || (brawl && brawl->isShielded(Deathmatch::kPlayer))) continue;
        if (brawl) brawl->playerHurt(b.who, std::min(b.damage, life));
        if (Duel* d = spikeMatch ? duelWith(b.who) : nullptr) {
            d->in.damage += std::min(b.damage, life);
            d->in.hits[size_t(std::clamp(b.region, 0, 2))]++;
            d->gun = gunName(b.gun);
            d->killedMe |= b.damage >= life;
        }
        life -= b.damage;
        player.tag(b.wall ? Tag::ThroughWall : Tag::Bullet);
        measures.damageTaken += b.damage;
        gameHud.hurt(b.from, time);
        if (narrates()) narrator.say(sound, life > 0 ? narration.hurt(b.damage) : narration.died());
        if (life <= 0) {
            if (brawl) {
                brawl->playerKilled(b.who);
                if (deathmatch && size_t(b.who) < bots.list.size()) bots.list[size_t(b.who)].life = kFullLife;
            }
            die(b.region, d * (-1 / n));
            chatDeath(b);
            gameHud.killed({fighter(b.agent), fighter(-1), gunName(b.gun), b.region == Head, b.wall}, time);
        }
    }
    bots.shots.clear();
}
