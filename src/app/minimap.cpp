// The map in the corner of the screen, with the name of the place one stands in, and the panel of the buy phase. Places, sizes and colors are
// measured on a recording of the game, on a screen of 1080 lines.
#include "app/app.h"
#include "app/menu/client/client_parts.h"
#include <algorithm>
#include <cmath>
#include <sstream>
#include <utility>

namespace {
    constexpr ImVec2 kMiddle{248, 272};
    constexpr float kRound = 230, kSide = 417;  // of the circle, and of the picture of the map inside it
    constexpr float kSight = 51.5f * .0174532925f;  // half of what the player sees
    constexpr float kFar = 4200, kHeard = 2900;     // how far the light of the eyes goes, and the steps
    constexpr double kStays = .35;                  // seconds an enemy stays in the map after it is out of sight

    // Where a point is in a box from -1 to 1; the rows of the box are its sides, and the last one its middle.
    bool isInside(const float* m, const Vec3& p) {
        const Vec3 d{p.x - m[9], p.y - m[10], p.z - m[11]};
        for (int k = 0; k < 3; k++) {
            const Vec3 side{m[k * 3], m[k * 3 + 1], m[k * 3 + 2]};
            if (std::fabs(dot(d, side)) > dot(side, side)) return false;
        }
        return true;
    }
}

// Once for each map: its numbers and the names of its places.
void App::readRadar() {
    radar = {};
    radar.map = level.name;
    if (!hasClient() || !level.hasMap || level.isSelect || level.isBackdrop) return;
    const ClientArt& art = program.client->art;
    const std::string map = textOf(level.name);
    radar.picture = art.find("minimap:" + map);
    std::istringstream numbers(art.text("radar:" + map));
    if (!(numbers >> radar.xBy >> radar.xPlus >> radar.yBy >> radar.yPlus)) radar.picture = nullptr;
    std::istringstream places(art.text("callouts:" + map));
    for (std::string line; std::getline(places, line);) {
        const size_t tab = line.find('\t');
        if (tab == line.npos) continue;
        Radar::Place p;
        p.name = line.substr(0, tab);
        std::istringstream box(line.substr(tab));
        for (float& v : p.box) box >> v;
        if (box) radar.places.push_back(std::move(p));
    }
    for (const Radar::Place& p : radar.places) {
        if (p.name == "Attacker Side Spawn") radar.attack = {p.box[9], p.box[10], 0};
        if (p.name.size() == 6 && p.name.ends_with(" Site") && std::none_of(radar.sites.begin(), radar.sites.end(), [&](const auto& q) { return q.first[0] == p.name[0]; }))
            radar.sites.push_back({p.name.substr(0, 1), {p.box[9], p.box[10], p.box[11]}});
        if (p.name == "Defender Side Spawn") radar.defense = {p.box[9], p.box[10], 0};
    }
}

void App::hudMinimap() {
    if (radar.map != level.name) readRadar();
    if (!radar.picture) return;
    const Brush b{kit, kit.art, program.client->art};
    HudArt& art = kit.art;
    const float size = std::clamp(settings.minimapSize, .5f, 1.5f), side = kSide * size * settings.minimapZoom, round = kRound * size;
    const ImVec2 middle{18 + round, 42 + round};
    // the side one plays for is always at the bottom
    const auto flat = [&](const Vec3& p) { return ImVec2{p.y * radar.xBy + radar.xPlus - .5f, p.x * radar.yBy + radar.yPlus - .5f}; };
    const bool attacks = drill && drill->attacks() && settings.minimapFixed <= 0;
    const ImVec2 mine = flat(attacks ? radar.attack : radar.defense), theirs = flat(attacks ? radar.defense : radar.attack), down{mine.x - theirs.x, mine.y - theirs.y};
    ImVec2 turn{1, 0};  // cosine and sine, by quarters
    if (std::fabs(down.x) > std::fabs(down.y)) turn = {0, down.x > 0 ? 1.f : -1.f};
    else if (down.y < 0) turn = {-1, 0};
    const auto turned = [&](ImVec2 v) { return ImVec2{v.x * turn.x - v.y * turn.y, v.x * turn.y + v.y * turn.x}; };
    // in the middle of the circle: the one who plays, or the map
    const ImVec2 heart = settings.minimapCentered > 0 ? turned(flat(viewCamera().eye)) : ImVec2{0, 0};
    const auto at = [&](const Vec3& p) {
        ImVec2 v = turned(flat(p));
        v.x -= heart.x, v.y -= heart.y;
        return ImVec2{middle.x + v.x * side, middle.y + v.y * side};
    };
    b.ring(middle, round, hex(0xFFFFFF, .2f), 1.4f);
    std::vector<Brush::Corner> corners;
    for (const ImVec2 uv : {ImVec2{0, 0}, ImVec2{1, 0}, ImVec2{1, 1}, ImVec2{0, 1}}) {
        ImVec2 v = turned({uv.x - .5f, uv.y - .5f});
        v.x -= heart.x, v.y -= heart.y;
        corners.push_back({{middle.x + v.x * side, middle.y + v.y * side}, uv, .9f});
    }
    b.cut(radar.picture, corners, .42f);
    // the letters go in the middle of where the spike is planted, or of the place while that is not read
    if (!std::exchange(radar.planted, spikeView.isReady()) && spikeView.isReady())
        for (const BombSite& q : spikeView.sites(textOf(level.name)))
            for (auto& [letter, pos] : radar.sites)
                if (q.name.starts_with(letter)) pos = (q.from + q.to) * .5f;
    for (const auto& [letter, pos] : radar.sites) b.label(HudArt::Bold, 17 * std::sqrt(size), at(pos), letter, hex(0x1E2326, .85f), Brush::Middle);

    // where one is, among the places of the map: the smallest box
    const Vec3 feet = shown.pos;
    const Radar::Place* here = nullptr;
    float least = 0;
    for (const Radar::Place& p : radar.places) {
        if (!isInside(p.box, feet + Vec3{0, 0, 60})) continue;
        const float big = std::hypot(p.box[0], p.box[1], p.box[2]) * std::hypot(p.box[3], p.box[4], p.box[5]);
        if (!here || big < least) here = &p, least = big;
    }
    if (here) radar.here = here->name;
    b.label(HudArt::Medium, 17, {middle.x + 1, 31}, radar.here, hex(0x000000, .45f), Brush::Middle, .3f);
    b.label(HudArt::Medium, 17, {middle.x, 30}, radar.here, hex(0xFFFFFF, .95f), Brush::Middle, .3f);

    const auto toMap = [&](float angle) {
        const ImVec2 v = turned({std::sin(angle) * radar.xBy, std::cos(angle) * radar.yBy});
        const float l = std::max(std::hypot(v.x, v.y), 1e-12f);
        return ImVec2{v.x / l, v.y / l};
    };
    if (const Spike* s = spikeHere(); s && s->state() == Spike::Planted) {
        const ImVec2 p = at(s->pos());
        b.glow(p, 16, hex(0xF0384F, .5f + .35f * std::sin(float(time) * 7)));
        b.diamond(p, 6, hex(0xF0384F));
        b.diamond(p, 6, hex(0xFFFFFF, .9f), 1.2f);
    }
    const float dot = 10 * std::sqrt(size);
    // the squad is always known, and what it sees too
    if (spikeMatch) {
        const auto lies = spikeMatch->dropped();
        if (lies && spikeMatch->attacks()) b.glow(at(*lies), 13, hex(0xF0D27A, .7f)), b.diamond(at(*lies), 5.5f, hex(0xF0D27A));
        for (size_t k = 0; k < bots.list.size(); k++) {
            const Bot& q = bots.list[k];
            if (!q.alive || !spikeMatch->isMine(int(k))) continue;
            const AgentBody* a = botRenderer.agents.at(q.agent);
            drawDot(b, at(q.j.pos), toMap(q.yaw), a ? a->file : "", hex(0x3FD6B4), dot);
            if (spikeMatch->carrier() == int(k)) b.diamond({at(q.j.pos).x + dot, at(q.j.pos).y - dot}, 4.5f, hex(0xF0D27A));
        }
    }
    if (!alive && !spikeMatch) return;
    const ImVec2 me = at(alive ? feet : camera.eye);
    const float scale = std::fabs(radar.xBy) * side;  // units for each centimeter
    if (alive && horizontalSpeed(player) > settings.mov.maxSpeed * .62f && player.onGround) {
        b.disc(me, kHeard * scale, hex(0xFFFFFF, .05f));
        b.ring(me, kHeard * scale, hex(0xFFFFFF, .2f), 1.2f);
    }
    // what the eyes reach: the walls cut it
    constexpr int kRays = 56;
    if (settings.minimapSight > 0 && alive) for (const float reach : {kFar * .45f, kFar * .75f, kFar}) {
        std::vector<ImVec2> light{me};
        for (int k = 0; k <= kRays; k++) {
            const float angle = yaw + kSight * (2 * float(k) / kRays - 1);
            const Vec3 ahead{std::cos(angle), std::sin(angle), 0}, until = camera.eye + ahead * reach;
            const RayHit h = level.world().raycast(camera.eye, until);
            light.push_back(at(camera.eye + ahead * (h.found ? reach * h.t : reach)));
        }
        b.fill(light, hex(0xFFFFFF, .13f));
    }
    // the enemies that are seen, or just were
    if (botsActive()) {
        radar.seen.resize(bots.list.size(), -9);
        for (size_t k = 0; k < bots.list.size(); k++) {
            const Bot& q = bots.list[k];
            if (spikeMatch && spikeMatch->isMine(int(k))) continue;
            if (!q.alive) {
                radar.seen[k] = -9;
                continue;
            }
            const Vec3 head = q.j.pos + Vec3{0, 0, bots.head(q)}, d = head - camera.eye;
            const float away = std::remainder(std::atan2(d.y, d.x) - yaw, 6.2831853f);
            if (std::fabs(away) < kSight && level.world().sees(camera.eye, head)) radar.seen[k] = time;
            if (spikeMatch && spikeMatch->spotted(int(k))) radar.seen[k] = time;
            if (time - radar.seen[k] > kStays) continue;
            const AgentBody* a = botRenderer.agents.at(q.agent);
            drawDot(b, at(q.j.pos), toMap(q.yaw), a ? a->file : "", hex(0xF0384F), dot);
        }
    }
    if (alive) drawDot(b, me, toMap(yaw), agentInUse, hex(0xEFD15C), dot);
    if (alive && spikeMatch && spikeMatch->carrier() == SpikeMatch::kPlayer) b.diamond({me.x + dot, me.y - dot}, 4.5f, hex(0xF0D27A));
}

// One of the players: its face in a drop that points where it looks.
void App::drawDot(const Brush& b, ImVec2 at, ImVec2 ahead, const std::string& agent, const HudColor& color, float r) {
    b.fill({{at.x + ahead.x * r * 1.55f, at.y + ahead.y * r * 1.55f}, {at.x - ahead.y * r * .8f + ahead.x * r * .6f, at.y + ahead.x * r * .8f + ahead.y * r * .6f},
        {at.x + ahead.y * r * .8f + ahead.x * r * .6f, at.y - ahead.x * r * .8f + ahead.y * r * .6f}}, color);
    b.disc(at, r, color);
    b.disc(at, r * .82f, hex(0x1B242B));
    std::vector<Brush::Corner> face;
    for (int k = 0; k < 20; k++) {
        const float c = std::cos(6.2831853f * float(k) / 20), s = std::sin(6.2831853f * float(k) / 20);
        face.push_back({{at.x + c * r * .82f, at.y + s * r * .82f}, {.5f + c * .42f, .46f + s * .42f}});
    }
    b.cut(b.art.find("face:" + agent), face);
}

// While the round has not started.
void App::hudBuyPhase() {
    if (!drill || (brawl && !brawl->hasRounds()) || drill->wait() <= 0 || !drill->news().text.empty() || ui.shopOpen || !hasClient()) return;
    const Brush b{kit, kit.art, program.client->art};
    HudArt& art = kit.art;
    const float m = art.width() / 2;
    constexpr float kWide = 312, kTop = 136, kTall = 145, kFoot = 33;
    const ImVec2 at{m - kWide / 2, kTop};
    gameHud.drawFrame(at, {kWide, kTall}, hex(0xD5E2EA, .2f));
    art.rect({at.x, kTop + kTall - kFoot}, {kWide, kFoot}, hex(0xFFFFFF, .08f));
    b.label(HudArt::Medium, 11, {m, 154.5f}, skirmish ? "ROUND " + std::to_string(skirmish->round()) + " ////// FIRST TO " + std::to_string(Skirmish::kToWin)
        : "ROUND " + std::to_string(spikeMatch ? spikeMatch->round() : drill->number() + 1) + " ////// " + (drill->attacks() ? "ATTACKERS" : "DEFENDERS"), hex(0xFFFFFF, .72f), Brush::Middle, 2.6f);
    b.label(HudArt::Title, 63 * std::min(1.f, 248 / std::max(art.measure(HudArt::Title, 63, "BUY PHASE").x, 1.f)), {m, 202}, "BUY PHASE", hex(0xFFFFFF, .97f), Brush::Middle);
    const auto& keys = settings.keys.t[ActShop];
    const std::string key = keyName(keys[0] ? keys[0] : keys[1]);
    const float box = std::max(23.f, art.measure(HudArt::Medium, 12, key).x + 12), press = art.measure(HudArt::Medium, 13, "PRESS", 2.8f).x, buy = art.measure(HudArt::Medium, 13, "TO BUY", 2.8f).x;
    const float from = m - (press + 9 + box + 11 + buy) / 2, y = 265;
    b.label(HudArt::Medium, 13, {from, y}, "PRESS", hex(0xFFFFFF, .92f), Brush::Left, 2.8f);
    b.line({{from + press + 9, y - 11.5f}, {from + press + 9 + box, y - 11.5f}, {from + press + 9 + box, y + 11.5f}, {from + press + 9, y + 11.5f}}, hex(0xFFFFFF, .9f), 1.3f, true);
    b.label(HudArt::Medium, 12, {from + press + 9 + box / 2, y}, key, hex(0xFFFFFF, .95f), Brush::Middle);
    b.label(HudArt::Medium, 13, {from + press + 20 + box, y}, "TO BUY", hex(0xFFFFFF, .92f), Brush::Left, 2.8f);
    if (const std::string says = roundSays(); !says.empty()) {
        const float wide = art.measure(HudArt::Medium, 12, says, 3).x + 44;
        gameHud.drawFrame({m - wide / 2, kTop + kTall + 10}, {wide, 30}, hex(0xF0D27A, .22f));
        b.label(HudArt::Medium, 12, {m, kTop + kTall + 25.5f}, says, hex(0xFFF4C8, .95f), Brush::Middle, 3);
    }
}
