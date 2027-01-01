// The doors, the glass and the plates of the map: the key, the bullets, and what is seen and heard of them.
#include "app/app.h"
#include "app/game_hud/key_icon.h"
#include <algorithm>
#include <cmath>

namespace {
    // Switch_BlackMarket: what comes out of the switch of a door that broke, until the next round
    constexpr const char *kDeadSwitch = "Amb_DestroyedSwitch_VFX_Burst", *kDeadSwitchStays = "Amb_DestroyedSwitch_VFX_Loop";

    Matrix matrixOf(const float (&m)[16], const Vec3& way) {
        Matrix r;
        std::copy(m, m + 16, r.begin());
        r[12] += way.x;
        r[13] += way.y;
        r[14] += way.z;
        return r;
    }
}

void App::showLasting() {
    for (const MapCpu::Lasting& e : level.map.lasting) impacts.endOfPart(e.effect);
    for (const MapCpu::Lasting& e : level.map.lasting) impacts.ofPart(e.effect, matrixOf(e.at, {}), true);
}

void App::resetParts() {
    showLasting();
    if (!parts.count()) return;
    impacts.endOfPart(kDeadSwitchStays);
    for (PartSound& s : level.map.partSounds) sound.stop(s.event);
    parts.reset();
    placeParts();
}

void App::placeParts() {
    for (int k = 0; k < int(parts.count()); k++) {
        const PartCpu& p = level.map.parts[size_t(k)];
        for (const PartCpu::Piece& i : p.pieces) {
            Scene::Change now{.move = parts.moved(k), .turn = parts.turned(k), .pivot = p.hinge, .axis = {0, 0, 1}, .gone = parts.broken(k), .glows = i.showsLife};
            if (i.showsLife) now.glow = parts.glow(k);
            scene.changePiece(renderer, i.index, now);
        }
        for (const PartCpu::Switch& q : p.switches) {
            if (q.lamp >= 0) scene.changePiece(renderer, q.lamp, {.glows = true, .glow = parts.lamp(k)});
            if (q.lever >= 0) scene.changePiece(renderer, q.lever, {.turn = q.turn * parts.lever(k), .pivot = q.pivot, .axis = q.axis});
        }
    }
}

void App::stepParts() {
    const MapParts::Hand nearby = alive && parts.count() ? parts.atHand(camera.eye) : MapParts::Hand{};
    if (clicked[ActUse] && alive && !nearby && !level.map.ropes.empty()) useRequested = true;
    if (!parts.count()) return;
    const float radius = settings.mov.radius;
    if (nearby && clicked[ActUse]) parts.use(nearby.part);
    parts.step(dt, player.pos, radius, player.height);
    for (const MapParts::News& n : parts.takeNews()) {
        const PartCpu& p = level.map.parts[size_t(n.part)];
        const Box box = parts.box(n.part);
        const Vec3 middle = (box.min + box.max) * .5f;
        if (n.what != MapParts::Arrives) impacts.clearInside(box);
        const std::string &starts = n.opening || p.closing.empty() ? p.opening : p.closing, &ends = n.opening || p.closed.empty() ? p.opened : p.closed;
        if (n.what != MapParts::Starts) partSound(starts, middle, true);
        partSound(n.what == MapParts::Starts ? starts : n.what == MapParts::Arrives ? ends : p.breaks, middle, false);
        if (n.what != MapParts::Breaks) continue;
        // the glass bursts half its height above its own place
        impacts.ofPart(p.effect, matrixOf(p.at, p.touch ? Vec3{0, 0, (p.box.max.z - p.box.min.z) / 2} : parts.moved(n.part)));
        for (const PartCpu::Switch& q : p.switches) {
            impacts.ofPart(kDeadSwitch, matrixOf(q.at, {}));
            impacts.ofPart(kDeadSwitchStays, matrixOf(q.at, {}), true);
        }
    }
    placeParts();
}

void App::partSound(const std::string& name, const Vec3& at, bool stops) {
    for (PartSound& s : level.map.partSounds) {
        if (s.event.name != name) continue;
        const Vec3 d = at - camera.eye;
        if (stops) sound.stop(s.event);
        else sound.playDistant(s.event, s.curves, std::sqrt(dot(d, d)), sideOf(at, camera.eye));
    }
}

// Each bullet once on each part, with the force it has when it gets there.
void App::hitParts(const std::vector<Bullet>& bullets, const Damage& damage) {
    for (const Bullet& b : bullets) {
        int last = -1;
        for (const Touch& t : b.path.touches)
            if (t.part >= 0 && t.part != last && t.dist <= (b.didHit ? b.hitAt : b.path.until) + 1)
                parts.damage(last = t.part, damage.at(t.dist, 0) * b.path.left(t.dist - 1));
    }
}

// The words of the switches (Interactable_Strings), on a panel that hangs in the world next to the switch and faces the camera. The
// numbers are of InWorldUsableWidgetZOffsetCurve and InWorldUsableWidgetScalingCurve, by the distance to the player.
void App::hudUse() {
    const MapParts::Hand at = alive && parts.count() ? parts.atHand(camera.eye) : MapParts::Hand{};
    if (!at) {
        const int rope = !alive || player.ropeWait > 0 ? -1 : player.rope >= 0 ? player.rope : ropeAtHand(player, level.map.ropes);
        if (rope < 0 || (player.rope >= 0 && level.map.ropes[size_t(rope)].carries)) return;
        const RopeCpu& r = level.map.ropes[size_t(rope)];
        const Vec3 there = ropePoint(r, ropeNearest(r, camera.eye)), side = camera.eye - there;
        const float (&b)[16] = r.box;
        // on the rope itself, or ahead of who holds it
        const Vec3 ahead{std::cos(yaw), std::sin(yaw), 0};
        const Vec3 on = player.rope >= 0 || dot(side, side) < 80 * 80 ? camera.eye + ahead * 120 + Vec3{0, 0, -25} : there;
        const float m[16]{b[0], b[1], b[2], 0, b[4], b[5], b[6], 0, 0, 0, 1, 0, on.x, on.y, on.z + 30, 1};
        hangWords(m, player.rope >= 0 ? "DETACH" : "ATTACH", true);
        return;
    }
    const int seconds = int(std::ceil(parts.wait(at.part)));
    hangWords(level.map.parts[size_t(at.part)].switches[size_t(at.which)].at,
        seconds ? "Available in " + std::to_string(seconds) + (seconds == 1 ? " Second" : " Seconds") : "TOGGLE DOOR", !seconds);
}

void App::hangWords(const float (&m)[16], const std::string& words, bool works) {
    const Vec3 d = player.pos + Vec3{0, 0, player.height / 2} - Vec3{m[12], m[13], m[14]};
    const float away = std::sqrt(dot(d, d)) / 12000, up = -30 - 320 * away, size = std::sqrt(m[8] * m[8] + m[9] * m[9] + m[10] * m[10]);
    const Vec3 center{m[12] + m[8] * up, m[13] + m[9] * up, m[14] + m[10] * up};
    const float unit = (.2f + 9.1f * away) * size;
    Vec3 ahead = center - viewCamera().eye;
    ahead = ahead * (1 / std::max(1.f, std::sqrt(dot(ahead, ahead))));
    const Vec3 flat{-ahead.y, ahead.x, 0}, right = flat * (1 / std::max(1e-3f, std::sqrt(dot(flat, flat)))), down = cross(right, ahead);
    float vp[16];
    cameraMatrix(viewCamera(), renderer.aspect(), vp);
    const ImVec2 screen = ImGui::GetIO().DisplaySize;
    const auto place = [&](ImVec2 at) {
        const Vec3 p = center + right * (at.x * unit) + down * (at.y * unit);
        const float w = std::max(1.f, vp[12] * p.x + vp[13] * p.y + vp[14] * p.z + vp[15]);
        return ImVec2{(1 + (vp[0] * p.x + vp[1] * p.y + vp[2] * p.z + vp[3]) / w) * screen.x / 2,
            (1 - (vp[4] * p.x + vp[5] * p.y + vp[6] * p.z + vp[7]) / w) * screen.y / 2};
    };
    if (vp[12] * center.x + vp[13] * center.y + vp[14] * center.z + vp[15] < 5) return;  // behind
    gameHud.drawUse(settings.keys.t[ActUse][0] ? settings.keys.t[ActUse][0] : settings.keys.t[ActUse][1],
        words, works, place);
}
