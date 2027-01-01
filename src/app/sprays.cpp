// The sprays of the player, on the walls of the match: a short press of the key paints the last one, and holding it opens the wheel.
#include "app/app.h"
#include "engine/core/file_reader.h"
#include <algorithm>
#include <cmath>
#include <cstring>

namespace {
    constexpr double kOpens = .18, kAgain = .6;  // seconds holding the key until the wheel; and between two sprays
    constexpr float kReach = 320, kWheel = 170;  // cm; units of the screen
}

// The drawing of a spray, read the first time it is used.
std::shared_ptr<const Impacts::Spray> App::sprayArtOf(const std::string& name) {
    if (const auto known = sprayArt.find(name); known != sprayArt.end()) return known->second;
    std::shared_ptr<Impacts::Spray> s;
    try {
        FileReader l;
        if (!readWhole(dataFolder / L"sprays" / (name + ".spray"), l.b)) throw std::runtime_error("no file");
        char mark[4];
        l.copy(mark, 4);
        if (std::memcmp(mark, "TRS1", 4)) throw std::runtime_error("bad file");
        const auto images = HudArt::readImages(renderer.dev(), l);
        s = std::make_shared<Impacts::Spray>();
        s->color = images.at("color").view;
        s->mask = images.at("mask").view;
        s->columns = std::clamp(l.one<int>(), 1, 16);
        s->rows = std::clamp(l.one<int>(), 1, 16);
        s->speed = l.one<float>();
    } catch (const std::exception&) { s = nullptr; }
    return sprayArt[name] = s;
}

// On what is in front of the eyes, near enough; standing straight on a wall, and looking at the player on the floor.
void App::paintSpray(size_t which) {
    if (time - sprayedAt < kAgain || !hasClient()) return;
    const Vec3 ahead{std::cos(yaw) * std::cos(pitch), std::sin(yaw) * std::cos(pitch), std::sin(pitch)};
    const RayHit wall = level.world().raycast(camera.eye, camera.eye + ahead * kReach);
    if (!wall.found) return;
    const Vec3 n = dot(wall.n, ahead) > 0 ? wall.n * -1 : wall.n;
    const bool lies = std::fabs(n.z) > .7f;
    const Vec3 up = lies ? Vec3{std::cos(yaw), std::sin(yaw), 0} : Vec3{0, 0, 1};
    const auto art = sprayArtOf(program.client->me.sprays[which]);
    if (!art) return;
    sprayedAt = time;
    impacts.spray(camera.eye + ahead * (kReach * wall.t), n, up, art);
    if (hasSound) sound.play(program.client->art.sounds[ClientArt::SprayCan]);
}

// Before the mouse moves the view: with the wheel open it is the one of the wheel.
void App::sprayKeys() {
    const bool holds = held[ActSpray] && playing() && alive && !ui.shopOpen && !editor && !rhythm && hasClient();
    if (holds && sprayWheel.since < 0) sprayWheel = {time, {}};
    if (sprayWheel.since < 0) return;
    const bool open = time - sprayWheel.since > kOpens;
    if (holds) {
        if (!open) return;
        ImVec2& p = sprayWheel.pull;
        p = {p.x + float(std::exchange(mouseX, 0)) * .6f, p.y + float(std::exchange(mouseY, 0)) * .6f};
        if (const float pulled = std::hypot(p.x, p.y); pulled > kWheel * .8f) p = {p.x * kWheel * .8f / pulled, p.y * kWheel * .8f / pulled};
        return;
    }
    const int chosen = open ? expressionAt(sprayWheel.pull, kWheel) : int(sprayLast);
    sprayWheel.since = -1;
    if (!playing() || !alive || chosen < 0) return;
    sprayLast = size_t(chosen);
    paintSpray(sprayLast);
}

void App::hudSprays() {
    if (sprayWheel.since < 0 || time - sprayWheel.since <= kOpens || !hasClient()) return;
    const Client& c = *program.client;
    const Brush b{kit, kit.art, c.art};
    const ImVec2 middle{kit.art.width() / 2, 540};
    const float in = std::min(1.f, float(time - sprayWheel.since - kOpens) / .1f);
    b.disc(middle, kWheel * (1.06f - .06f * (1 - in)), hex(0x0B1420, .45f * in));
    const int lit = expressionAt(sprayWheel.pull, kWheel);
    drawExpressions(b, c.me, middle, kWheel, lit, 1.6f);
    b.disc({middle.x + sprayWheel.pull.x, middle.y + sprayWheel.pull.y}, 5, hex(0xECE8E1, .9f));
    if (lit < 0) return;
    std::string name = c.art.text("spray:" + c.me.sprays[size_t(lit)]);
    for (char& l : name) l = char(std::toupper(static_cast<unsigned char>(l)));
    b.label(HudArt::Title, 26, {middle.x, middle.y + kWheel + 34}, name, hex(0xECE8E1), Brush::Middle);
}
