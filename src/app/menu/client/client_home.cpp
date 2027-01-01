// The home of the main menu: the place of the season, the rewards, the missions and the modes worth playing.
#include "app/app.h"
#include <algorithm>
#include <cmath>

namespace {
    std::string dotted(long n) {  // 4,652
        std::string s = std::to_string(n);
        for (int k = int(s.size()) - 3; k > 0; k -= 3) s.insert(size_t(k), ",");
        return s;
    }
}

// The picture of the season, or its video when the player asks for it.
void App::clientBackdrop() {
    Client& c = *program.client;
    HudArt& art = kit.art;
    const HudImage* still = c.art.find("home");
    const float moves = std::sin(float(time) * .11f);
    art.cover(still, {0, 0}, {kit.width(), 1080}, {}, 1.035f + .015f * moves);
    if (!c.me.liveHome) {
        if (std::exchange(c.videoTried, false)) c.video.close();
        return;
    }
    if (!std::exchange(c.videoTried, true)) {
        std::string why;
        std::error_code e;
        std::filesystem::path newest;  // the ones of the seasons before stay there
        std::filesystem::file_time_type when{};
        for (const auto& f : std::filesystem::directory_iterator(dataFolder.parent_path() / L"valorant" / L"ShooterGame" / L"Content" / L"Movies" / L"Menu", e))
            if (f.path().filename().wstring().find(L"Homescreen") != std::wstring::npos && (newest.empty() || f.last_write_time(e) > when)) newest = f.path(), when = f.last_write_time(e);
        if (!newest.empty() && c.video.init(renderer.dev(), why)) c.video.open(newest);
    }
    c.video.setVolume(0);
    c.video.update();
    if (c.video.isReady() && !c.video.isPlaying()) c.video.play();  // the first time, and each time it ends
    if (!c.video.image()) return;
    HudImage g;
    g.view = c.video.image();
    g.w = 1920;
    g.h = 1920 / c.video.aspect();
    art.cover(&g, {0, 0}, {kit.width(), 1080});
}

void App::clientHome() {
    Client& c = *program.client;
    const Brush b{kit, kit.art, c.art};
    HudArt& art = kit.art;
    clientBackdrop();
    const float arrives = std::clamp(float(time - c.screenAt) / .35f, 0.f, 1.f), in = 1 - (1 - arrives) * (1 - arrives);

    // the name of the game and of the season
    const float m = kit.center() - 1;
    const HudColor white = hex(0xFFFFFF, in);
    b.wordmark({m - 303, 493 + 10 * (1 - in)}, 602, white);
    b.label(HudArt::Medium, 7.5f, {m + 286, 575}, "TM", white);
    art.rect({m - 310, 602}, {620, 34}, hex(0xE25F5F, .96f * in));
    b.label(HudArt::Medium, 21, {m + 6, 619.5f}, "IGNITION : ACT 1", white, Brush::Middle, 12.5f);

    constexpr float x = 100, wide = 400;
    const HudColor glass = hex(0x544A6C, .64f), head = hex(0x35343F, .74f);
    const auto panel = [&](float y, float tall, float top) {
        b.glass({x, y}, {wide, tall}, glass);
        b.shade({x, y}, {wide, tall}, hex(0x4B4764, 0), hex(0x343248, .4f));
        art.rect({x, y}, {wide, top}, head);
        // the edges: thin, and heavier at the corners
        for (const float line : {y, y + tall}) {
            art.rect({x, line - .5f}, {wide, 1}, hex(0xFFFFFF, .55f));
            for (const float side : {x, x + wide - 8}) art.rect({side, line - .8f}, {8, 1.6f}, hex(0xFFFFFF, .9f));
        }
    };

    // the next levels and what comes with them
    panel(232, 181, 45);
    const int level = c.me.level();
    b.label(HudArt::Bold, 12.2f, {300, 247.5f}, "PLAY TO UNLOCK FREE AGENTS", hex(0xFFFFFF), Brush::Middle, .9f);
    b.label(HudArt::Medium, 10, {300, 264}, dotted(c.me.toGo()) + " XP TO GO", hex(0x7FE3CB), Brush::Middle, .8f);
    const std::vector<std::string> cards = c.art.names("card:");
    for (int k = 0; k < 5; k++) {
        const float left = 126 + 72 * float(k);
        const bool last = k == 4;
        b.label(HudArt::Medium, 10.5f, {left + 30, 290}, std::to_string(level + k), k ? hex(0xE6E4F2, .85f) : hex(0x6FE3C6), Brush::Middle, .6f);
        art.list()->AddRectFilled(b.at({left - 3, 303}), b.at({left + 63, 310}), (last ? hex(0x6B6455, .8f) : hex(0x3E3D4E, .95f)).packed(), 3 * art.unit());
        if (last) art.list()->AddRect(b.at({left - 3, 303}), b.at({left + 63, 310}), hex(0xC9BC93, .8f).packed(), 3 * art.unit());
        if (k == 0) art.rect({left, 305}, {60 * float(c.me.xp % Profile::kLevel) / float(Profile::kLevel), 3}, hex(0x6FE3C6));
        art.rect({left, 318}, {60, 60}, hex(0x474855));
        if (k == 1) {
            b.ring({left + 30, 348}, 28, hex(0xFFFFFF, .35f), 3.6f);
            b.label(HudArt::Bold, 26, {left + 30, 348}, "R", hex(0xFFFFFF), Brush::Middle);
        } else if (!cards.empty()) b.picture("card:" + cards[size_t(level * 5 + k * 17) % cards.size()] + ":S", {left, 318}, {60, 60});
        if (last) kit.border({left, 318}, {60, 60}, hex(0xE8DFB8, .8f));
    }
    const bool details = kit.zone("details", {220, 385}, {160, 26});
    b.label(HudArt::Medium, 10.4f, {286, 398}, "VIEW DETAILS", hex(0xFFFFFF, .45f + .5f * kit.warm()), Brush::Middle, .7f);
    b.fill({{345, 394}, {354, 394}, {354, 402.5f}, {351, 399.5f}, {348, 402.5f}, {345, 399.5f}}, hex(0xFFFFFF, .5f + .5f * kit.warm()));
    if (details) c.go(Client::Agents, time);

    // the missions, of the week and of the day
    panel(420, 298, 31);
    b.label(HudArt::Bold, 12.2f, {300, 436.5f}, "MISSIONS", hex(0xFFFFFF), Brush::Middle, 1.1f);
    for (size_t k = 0; k < Profile::kCounts; k++) {
        const Profile::Mission& q = Profile::kMissions[k];
        const float y = 473.5f + 44 * float(k), bar = y + 16.5f;
        b.picture(q.weekly ? "icon:weekly" : "icon:clock", {117.5f, y - 8}, {16, 16}, hex(0xFFFFFF, .95f));
        b.label(HudArt::Medium, 10.4f, {140, y}, q.name, hex(0xE6E4F2, .8f), Brush::Left, .62f);
        float right = 487;
        right -= b.label(HudArt::Bold, 10.8f, {right, bar}, "+" + dotted(q.xp) + "XP", hex(0x6FE3C6), Brush::Right, 0) + 7;
        b.disc({right, bar}, 1.5f, hex(0xFFFFFF, .45f));
        right -= 6;
        const long done = std::min(c.me.counts[k], q.goal);
        right -= b.label(HudArt::Medium, 11.2f, {right, bar}, c.me.paid[k] ? "COMPLETE" : dotted(done) + " / " + dotted(q.goal), hex(0xFFFFFF), Brush::Right, .2f) + 11;
        art.list()->AddRectFilled(b.at({113, bar - 3.5f}), b.at({right, bar + 3.5f}), hex(0xFFFFFF, .2f).packed(), 3 * art.unit());
        if (done > 0) art.rect({116, bar - 1.5f}, {(right - 119) * float(done) / float(q.goal), 3}, hex(0x6FE3C6));
    }
    const long now = long(std::time(nullptr)), left = 86400 - now % 86400;
    char clock[16];
    std::snprintf(clock, sizeof clock, "%02ld:%02ld:%02ld", left / 3600, left / 60 % 60, left % 60);
    b.picture("icon:clock", {196, 691}, {16, 16}, hex(0xFFFFFF, .95f));
    b.label(HudArt::Medium, 10.6f, {219, 699}, "DAILY EXPIRATION IN:", hex(0xFFFFFF), Brush::Left, .42f);
    b.label(HudArt::Medium, 10.6f, {369, 699}, clock, hex(0xFFFFFF), Brush::Left, .8f);

    panel(724.5f, 141, 32);
    b.label(HudArt::Bold, 12.2f, {300, 741}, "FEATURED MODES", hex(0xFFFFFF), Brush::Middle, 1.1f);
    for (int k = 0; k < 2; k++) {
        const int queue = k ? 3 : 0;
        const Queue& q = Client::kQueues[size_t(queue)];
        const float y = 764 + 47 * float(k);
        ImGui::PushID(k);
        const bool chosen = kit.zone("featured", {110, y}, {380, 45}, nullptr, HudArt::MenuHover, HudArt::MenuClick);
        ImGui::PopID();
        const float w = kit.warm();
        art.rect({110, y}, {45, 45}, hex(0xA9A6BC, .5f + .2f * w));
        art.rect({155, y}, {240, 45}, hex(0x8A86A0, .42f + .25f * w));
        art.rect({395, y}, {95, 45}, hex(0x5A5870, .5f + .2f * w));
        b.picture(q.icon, {115, y + 5}, {35, 35});
        b.label(HudArt::Medium, 12.6f, {165, y + 23}, q.name, hex(0xFFFFFF), Brush::Left, .55f);
        b.label(HudArt::Medium, 9.8f, {442, y + 22}, q.minutes, hex(0xFFFFFF, .92f), Brush::Middle, 1);
        if (!chosen) continue;
        c.queue = queue;
        c.go(Client::Lobby, time);
    }

    // what whoever comes for the first time has to know
    if (c.me.matches.empty()) {
        b.fill({{524, 308}, {524, 338}, {509, 323}}, hex(0x655F86, .82f));
        art.rect({524, 270}, {299, 106}, hex(0x655F86, .82f));
        art.rect({823, 270}, {4, 106}, hex(0xF5E9A8));
        b.label(HudArt::Medium, 13, {544, 311.5f}, "Play games to earn XP to unlock", hex(0xFFFFFF), Brush::Left, .3f);
        b.label(HudArt::Medium, 13, {544, 334.5f}, "rewards and Agents", hex(0xFFFFFF), Brush::Left, .3f);
    }
    b.label(HudArt::Regular, 11.5f, {12, 1064}, "Party:", hex(0xFFFFFF, .35f));
    b.line({{428, 1068}, {436, 1060}, {444, 1068}}, hex(0xFFFFFF, .35f), 3);
    clientBar(0);
    if (c.social) clientSocial();
    else if (kit.zone("open social", {kit.width() - 60, 0}, {60, 51})) c.social = true;
    if (!c.social) b.picture("icon:friends", {kit.width() - 42, 14}, {24, 24}, hex(0xFFFFFF, .95f));
}
