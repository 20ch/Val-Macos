// The abilities in the hands of whoever plays: their keys, what they do to the movement and to the weapon, and who they hit. The rules
// are in game/abilities/ability_kit.h and what is seen and heard in game/abilities/ability_view.h.
#include "app/app.h"
#include <algorithm>
#include <cmath>
#include <utility>

namespace {
    constexpr float kDaggerRange = 10000;
    // Ability_Wushu_X_Dagger_Production: the same at any distance
    Damage daggerDamage() {
        Damage d;
        d.distance = {1, 0, 50, 0, 0};
        d.regions = {1, 3, .85f};
        return d;
    }
    // Projectile_Sprinter_HeavyLightningGun
    Damage lightningDamage(float away) {
        Damage d;
        const float much = away < 1500 ? 25.f : away < 3250 ? 15.f : 7.5f;
        d.distance = {1, 0, much, 0, 0};
        d.regions = {1, 3, .85f};
        return d;
    }
    constexpr float kLaneReach = 85, kLaneHurts = 30;  // Comp_Actor_WallMeshOverlap, and Buff_Sprinter_4_Shocked: 1 each 0.0333 s
    // the events that count as one use, and the ones everybody near hears
    bool isUse(const std::string& n) {
        for (const char* k : {"updraft", "smoke.throw", "dash.prime", "lane.cast", "bolt.cast", "slide", "beam.cast"}) if (n == k) return true;
        return n.starts_with("knives.throw") || n.starts_with("knives.burst");
    }
    bool isHeard(const std::string& n) {
        for (const char* k : {"updraft", "dash.right", "dash.reverse", "slide", "lane.cast", "bolt.cast", "beam.cast", "sprint"}) if (n == k) return true;
        return n.starts_with("dash.f") || n.starts_with("dash.l");
    }
}

// Not in a deathmatch nor in a skirmish, nor over the music, which has no ground to move on, nor with the editor or the main menu open.
bool App::usesAbilities() const { return abilities && !rhythm && !editor && !deathmatch && !skirmish && !level.isMenu; }

bool App::abilityInHand() const { return usesAbilities() && abilities->takesHands(); }

// Read from the game once, in the background.
void App::pollAbilities() {
    if (abilitiesOf != agentInUse) {
        abilitiesOf = agentInUse;
        abilityView.quiet(hasSound ? &sound : nullptr);
        abilityView.forget();
        abilities = kitOf(agentInUse);
        abilitiesError.clear();
        if (std::exchange(abilityTook, false)) (hand == 2 ? knife : weapon).unholster();
    }
    if (static double checked = 0; readingAbilities && time - checked > .5) {
        checked = time;
        const int r = abilitiesReader.check();
        if (r) readingAbilities = false;
        if (r == 2) abilitiesError = "could not be read from the game";
    }
    if (!usesAbilities() || abilityView.isReady() || readingAbilities || !abilitiesError.empty() || !hasWeapons) return;
    const auto file = dataFolder / abilities->file();
    if (isCurrent(file, AbilityView::kVersion)) abilityView.init(renderer, file, abilitiesError);
    else readingAbilities = abilitiesReader.init({"abilities", agentInUse, textOf(file)});
}

void App::refillAbilities() {
    if (!abilities) return;
    abilityClicks = {};
    abilities->refill();
    if (std::exchange(abilityTook, false) && !abilities->takesHands()) (hand == 2 ? knife : weapon).unholster();
}

// Once per frame, before the steps: a click waits for the step that will use it.
void App::abilityKeys() {
    for (size_t k = 0; k < kAbilities; k++) {
        abilityClicks.down[k] = held[ActAbilityC + k];
        abilityClicks.clicked[k] |= clicked[ActAbilityC + k];
    }
    for (int a = ActPrimary; a <= ActLastWeapon; a++) abilityClicks.leaves |= clicked[size_t(a)];
    // the click that chose something in a menu does not throw a knife
    const bool shoots = triggerReleased && !ui.shopOpen && !(drill && drill->holds());
    abilityClicks.fire = shoots && valid[ActFire];
    abilityClicks.burst = shoots && valid[ActAim];
}

void App::pushAbilities(Command& c, float step) const {
    c.jumpHeld = held[ActJump] && alive;
    if (usesAbilities() && alive) abilities->push(c, player, level.world(), step);
}

// After each step of the movement.
void App::stepAbilities(const Command& c) {
    if (!usesAbilities()) return;
    level.veils().clear();
    AbilityInput in = std::exchange(abilityClicks, [&] {
        AbilityInput next = abilityClicks;
        next.clicked = {};
        next.leaves = false;
        return next;
    }());
    if (!alive || defuse.since >= 0 || (drill && drill->holds())) in = {};
    in.eye = player.pos + Vec3{0, 0, player.eye};
    in.look = {std::cos(yaw) * std::cos(pitch), std::sin(yaw) * std::cos(pitch), std::sin(pitch)};
    in.moves = c;
    abilities->endless = settings.endlessAbilities > 0;
    dazed = std::max(0.f, dazed - kStep);
    const bool wasQuick = abilities->blocksWeapons();
    abilities->step(in, player, level.world(), kStep);
    for (const SmokeCloud& s : abilities->clouds)
        if (s.left() > 0) level.veils().push_back({s.center, s.radius()});
    stepLanes(kStep);
    for (const AbilityShock& s : std::exchange(abilities->shocks, {})) {
        if (botsActive()) bots.daze(s.at, s.radius, s.seconds);
        const Vec3 d = player.pos - s.at;
        if (alive && std::hypot(d.x, d.y) < s.radius && std::fabs(d.z) < 300) dazed = std::max(dazed, s.seconds);
    }
    const bool takes = abilities->takesHands();
    if (takes == std::exchange(abilityTook, takes)) return;
    if (takes) {
        (hand == 2 ? knife : weapon).store(sound);
        if (settings.autoEquip > 0) pickStrongest();
        return;
    }
    (hand == 2 ? knife : weapon).unholster(abilities->returns == AbilityKit::AtOnce ? Weapon::Draw::Instant : wasQuick || abilities->returns == AbilityKit::Quickly ? Weapon::Draw::Quick : Weapon::Draw::Normal);
}

// The walls of Neon: nobody sees through them, and whoever stands against the electricity burns.
void App::stepLanes(float dt) {
    auto& curtains = level.curtains();
    curtains.clear();
    for (const ElectricLane& l : abilities->lanes) {
        for (const auto& wall : l.walls)
            for (size_t k = 1; k < wall.size(); k++) {
                const ElectricLane::Point &a = wall[k - 1], &b = wall[k];
                if (b.along - a.along > 260) continue;  // there was no ground between them
                if (l.hides) curtains.push_back({a.at, b.at, l.height(a.along), l.height(b.along)});
            }
        if (!l.hurts || !botsActive()) continue;
        for (size_t i = 0; i < bots.list.size(); i++) {
            const Bot& b = bots.list[i];
            if (!b.alive || (spikeMatch && bots.isAlly(int(i)))) continue;
            bool touches = false;
            for (const auto& wall : l.walls)
                for (size_t k = 1; k < wall.size() && !touches; k++) {
                    const Vec3 &a = wall[k - 1].at, way = wall[k].at - a;
                    if (wall[k].along - wall[k - 1].along > 260) continue;
                    const Vec3 d = b.j.pos - a;
                    const float n = way.x * way.x + way.y * way.y, t = std::clamp((d.x * way.x + d.y * way.y) / std::max(n, 1.f), 0.f, 1.f);
                    touches = std::hypot(d.x - way.x * t, d.y - way.y * t) < kLaneReach && d.z > -100 && d.z < l.height(wall[k].along);
                }
            if (!touches) continue;
            const Hit h = bots.zap(i, kLaneHurts * dt);
            damageDealt += long(h.damage);
            scoreboard.kill(h);
            noteHit(h);
            if (h.killed) abilityKills({{h, false}}, "Neon:C");
        }
    }
}

// The knives that left in the last steps, and what is seen and heard of everything.
void App::playAbilities() {
    if (!usesAbilities()) return;
    for (const AbilityEvent& e : abilities->events)
        abilitiesUsed += isUse(e.name);
    for (const AbilityEvent& e : abilities->events)
        if (isHeard(e.name) && bots.pilot && botsActive())
            bots.pilot->heard(player.pos);
    abilityView.update(*abilities, hasSound ? &sound : nullptr, {camera.eye, [this](const Vec3& from) { return sideOf(from, camera.eye); }, dt},
        drawAlpha);
    if (abilities->rays()) abilityView.rays(endOfBeam());
    for (AbilityView::Line& l : std::exchange(abilityView.said, {}))
        if (narrates()) narrator.speak(sound, std::move(l.sound), l.priority, false, l.delay, l.patience);
    for (const AbilityShot& s : std::exchange(abilities->shots, {})) s.kind == AbilityShot::Lightning ? strikeLightning(s) : throwKnives(s);
}

// RunBeamTrace: straight ahead, up to 60 m.
Vec3 App::endOfBeam() const {
    constexpr float kFar = 6000;
    const Vec3 dir{std::cos(camera.yaw) * std::cos(camera.tilt), std::sin(camera.yaw) * std::cos(camera.tilt), std::sin(camera.tilt)};
    const RayHit wall = level.world().raycast(camera.eye, camera.eye + dir * kFar);
    float until = wall.found ? wall.t * kFar : kFar;
    if (botsActive()) {
        size_t who = 0;
        if (const Hit h = bots.aimAt(camera.eye, dir, until, drawAlpha, &who); h.found) until = h.dist;
    }
    return camera.eye + dir * until;
}

void App::throwKnives(const AbilityShot& s) {
    static const Damage damage = daggerDamage();
    const Vec3 x = s.dir, y = Vec3{-std::sin(yaw), std::cos(yaw), 0}, z = cross(x, y);
    std::vector<std::pair<Hit, bool>> dead;
    bool head = false, body = false, isNew = true;
    for (int k = 0; k < s.count; k++) {
        // in a burst, one in the middle and the others around it
        const float turn = s.count > 1 && k > 0 ? 6.2831853f * float(k - 1) / float(s.count - 1) : 0, off = k > 0 ? s.spread * .0174532925f : 0;
        Vec3 dir = x + (y * std::cos(turn) + z * std::sin(turn)) * std::tan(off);
        dir = dir * (1 / std::sqrt(dot(dir, dir)));
        const RayHit wall = level.world().raycast(camera.eye, camera.eye + dir * kDaggerRange);
        Bullet b{camera.eye, dir, {}};
        b.path.until = wall.found ? wall.t * kDaggerRange : kDaggerRange;
        const Hit hit = botsActive() && !(drill && drill->wait() > 0)
            ? bots.shoot(b.from, dir, b.path.until, damage, drawAlpha, &b.path, s.count > 1) : Hit{};
        scoreboard.shot(hit, std::exchange(isNew, false));
        noteHit(hit);
        const float reach = hit.found ? hit.dist : b.path.until;
        abilityView.flies(s.first + k + 1, b.from + dir * reach, !hit.found && wall.found);
        if (hit.found) {
            hitEffect(hit, b.from + dir * hit.dist, dir, 1);
            (hit.region == Head ? head : body) = true;
            if (hit.killed) dead.emplace_back(hit, false);
        } else if (wall.found) {
            if (wall.part >= 0) parts.damage(wall.part, damage.at(b.path.until, 0));
            impacts.swing(b.from + dir * b.path.until, dot(wall.n, dir) > 0 ? wall.n * -1 : wall.n, dir, 0, "");
            if (hasSound) surfaceSounds.knife(sound, "", wall.surface, b.path.until);
        }
    }
    if ((head || body) && hasSound) sound.play(botRenderer.sounds[head ? 1 : 0]);
    abilityKills(dead, kitKill("X"));
}

// What the kills of an ability are in the line of the kills: the agent, as people know it, and the key.
std::string App::kitKill(const char* key) const { return std::string(agentInUse == "Sprinter" ? "Neon:" : "Jett:") + key; }

void App::abilityKills(const std::vector<std::pair<Hit, bool>>& dead, const std::string& with) {
    if (dead.empty()) return;
    for (size_t i = 0; i < dead.size(); i++) {
        const Hit& hit = dead[i].first;
        Weapon::match.victim = botRenderer.agents.portrait(hit.agent);
        abilityKill = true;
        celebrateKill(weapon, hit.region == Head);
        abilityKill = false;
        feedKill(hit, with, false);
        narrateKill(hit, false, int(dead.size() - 1 - i));
        abilities->killed(true);
    }
    gainFromKill();
}

// The beam of the overdrive: each shot of it is as a bullet that no wall lets through.
void App::strikeLightning(const AbilityShot& s) {
    constexpr float kFar = 20000;
    const RayHit wall = level.world().raycast(camera.eye, camera.eye + s.dir * kFar);
    const float until = wall.found ? wall.t * kFar : kFar;
    Hit hit;
    if (botsActive() && !(drill && drill->wait() > 0)) {
        size_t who = 0;
        const Hit first = bots.aimAt(camera.eye, s.dir, until, drawAlpha, &who);
        if (first.found) hit = bots.shoot(camera.eye, s.dir, until, lightningDamage(first.dist), drawAlpha, nullptr, true);
    }
    scoreboard.shot(hit, true);
    noteHit(hit);
    damageDealt += long(hit.damage);
    const float reach = hit.found ? hit.dist : until;
    if (s.wild) abilityView.strikes(camera.eye + s.dir * reach, !hit.found && wall.found);
    if (bots.pilot && botsActive()) bots.pilot->heard(camera.eye);
    if (wall.found && !hit.found && wall.part >= 0) parts.damage(wall.part, lightningDamage(until).at(until, 0));
    if (!hit.found) return;
    hitEffect(hit, camera.eye + s.dir * hit.dist, s.dir, 1);
    if (hasSound) sound.play(botRenderer.sounds[hit.region == Head ? 1 : 0]);
    if (hit.killed) abilityKills({{hit, false}}, "Neon:X");
}

void App::hudAbilities() {
    if (!usesAbilities()) return;
    const AbilityKit& a = *abilities;
    GameHud::Abilities h;
    h.agent = agentInUse;
    for (size_t k = 0; k < kAbilities; k++) {
        const auto& keys = settings.keys.t[ActAbilityC + k];
        h.slots[k] = {a.slots[k].charges, a.slots[k].most, a.slots[k].ready, a.slots[k].held, keys[0] ? keys[0] : keys[1]};
    }
    for (size_t k = 0; k < h.uses.size(); k++) {
        const auto& keys = settings.keys.t[k ? ActAim : ActFire];
        h.uses[k] = keys[0] ? keys[0] : keys[1];
    }
    h.points = a.ultimate.now;
    h.pointsMost = a.ultimate.most;
    // the kills only count while the ability is spent
    h.kills = a.slots[AbilityE].ready ? -1 : a.recharge.now;
    h.killsNeeded = a.recharge.needed;
    h.left = a.timer.whole > 0 ? a.timer.left / a.timer.whole : -1;
    h.says = a.timer.says;
    gameHud.drawAbilities(h);
}
