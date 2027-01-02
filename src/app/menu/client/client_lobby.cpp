// Before a match: the card of the player, the mode and the wait for a match.
#include "app/app.h"
#include "app/menu/client/client_parts.h"
#include "game/modes/ranks.h"
#include <algorithm>
#include <cmath>
#include <utility>

namespace {
    const HudColor kCream = hex(0xECE8E1), kDark = hex(0x0F1923), kGreen = hex(0x24FFC8);

    // A place nobody is in. x: its middle; half: of how wide it is; top, side, tip: where it starts, where its sides end and its point
    void drawEmpty(const Brush& b, float x, float half, float top, float side, float tip, float line, float inner, float plus, float big, float seen) {
        const auto tint = [&](unsigned rgb, float a = 1) { return hex(rgb, a * seen); };
        const float tall = tip - top, middle = top + tall * .62f;
        // darker in its middle
        b.shade({x - half, top}, {2 * half, middle - top}, tint(0x0F1923, .97f), tint(0x080B10, .97f));
        b.shade({x - half, middle}, {2 * half, side - middle}, tint(0x080B10, .97f), tint(0x0D161E, .97f));
        b.fill({{x - half, side}, {x + half, side}, {x, tip}}, tint(0x0E1720, .97f));
        b.art.rect({x - half, top}, {2 * half, 3}, tint(0x6F7F87));
        b.line({{x - half, top}, {x - half, side}, {x, tip}, {x + half, side}, {x + half, top}}, tint(0x46535B, .7f), 1);
        b.line({{x - half, line}, {x, line + half}, {x + half, line}}, tint(0x53616A, .9f), 1.8f);
        for (const float s : {-1.f, 1.f}) b.shade({x + s * half - (s > 0), line - 150}, {1.6f, 150}, tint(0x53616A, 0), tint(0x53616A, .9f));
        const float in = half - 18.3f;
        b.line({{x - in, inner}, {x, inner + in}, {x + in, inner}}, tint(0x53616A, .9f), 1.3f);
        for (const float s : {-1.f, 1.f}) b.shade({x + s * in - .7f, inner - 210}, {1.3f, 210}, tint(0x53616A, 0), tint(0x53616A, .9f));
        b.diamond({x, plus}, big + 5, tint(0x0F1923));
        b.diamond({x, plus}, big + 5, tint(0x2B363D, .8f), 1);
        b.diamond({x, plus}, big, tint(0x2B363D), 1.8f);
        b.art.rect({x - 7.5f, plus - 1.6f}, {15, 3.2f}, tint(0xECE8E1));
        b.art.rect({x - 1.6f, plus - 7.5f}, {3.2f, 15}, tint(0xECE8E1));
    }
}

// The gold lines of the corners, with the black behind them.
static void drawCorners(const Brush& b) {
    const float right = b.kit.width() - 1920, tall = b.kit.height(), low = tall - 1080;
    const HudColor black = hex(0x131313), gold = hex(0xC8B273);
    b.fill({{0, 0}, {474, 0}, {0, 474}}, black);
    b.fill({{476, 0}, {511, 0}, {407, 104}, {374, 104}}, gold);
    b.fill({{374, 101}, {374, 104}, {197, 281}, {196, 279}}, gold);
    b.fill({{164, 277}, {198, 277}, {0, 475}, {0, 441}}, gold);
    const float x = right + 1920, sum = right + low + 2621;  // of the lines of the other corner
    b.fill({{x, sum - x}, {x, tall}, {sum - tall, tall}}, black);
    b.fill({{x, sum - x - 2}, {x, sum - x + 1}, {sum - tall + 77, tall - 77}, {sum - tall + 74, tall - 77}}, gold);
    b.fill({{sum - tall + 46, tall - 78}, {sum - tall + 76, tall - 78}, {sum - tall - 2, tall}, {sum - tall - 32, tall}}, gold);
}

// The video of the act, which starts again each time it ends. Without it, the night blue of the other pages stays.
void App::lobbyBackdrop() {
    if (settings.lobbyVideo <= 0) return lobbyVideo.reset();
    if (!lobbyVideo) {
        lobbyVideo = std::make_unique<VideoPlayer>();
        std::error_code e;
        std::filesystem::path newest;  // the ones of the acts before may still be there
        std::filesystem::file_time_type when{};
        for (const auto& f : std::filesystem::directory_iterator(dataFolder.parent_path() / L"valorant" / L"ShooterGame" / L"Content" / L"Movies" / L"Menu", e))
            if (f.path().filename().wstring().find(L"Homescreen") != std::wstring::npos && (newest.empty() || f.last_write_time(e) > when)) newest = f.path(), when = f.last_write_time(e);
        std::string why;
        if (!newest.empty() && lobbyVideo->init(renderer.dev(), why)) lobbyVideo->open(newest);
        lobbySeen = 0;
    }
    VideoPlayer& v = *lobbyVideo;
    v.setVolume(0);
    v.update();
    if (v.isReady() && !v.isPlaying()) v.play();
    if (!v.image()) return;
    HudImage g;
    g.view = v.image();
    g.w = 1920;
    g.h = 1920 / v.aspect();
    lobbySeen = std::min(lobbySeen + dt / .6f, 1.f);
    kit.art.cover(&g, {0, 0}, {kit.width(), kit.height()}, {1, 1, 1, lobbySeen});
}

void App::clientLobby() {
    Client& c = *program.client;
    const Brush b{kit, kit.art, c.art};
    HudArt& art = kit.art;
    const float right = kit.width() - 1920, m = (kit.width() - 60) / 2, age = float(time - c.screenAt), low = kit.height() - 1080;
    b.shade({0, 0}, {kit.width(), kit.height()}, hex(0x151B27, .25f), hex(0x1B3A58, .25f));
    lobbyBackdrop();
    drawCorners(b);

    // the day and the week
    const int done = c.me.steps / Profile::kSteps, now = std::min(done + 1, Profile::kCheckpoints), part = c.me.steps - done * Profile::kSteps;
    if (kit.zone("missions", {m - 140, 90}, {290, 80})) c.go(Client::Progression, time);
    const float hover = kit.warm();
    b.label(HudArt::Medium, 10.5f, {m - 77, 120}, "DAILIES", hex(0xECE8E1, .85f + .15f * hover), Brush::Right, .2f);
    b.label(HudArt::Medium, 10.5f, {m - 77, 137.5f}, std::to_string(done) + "/" + std::to_string(Profile::kCheckpoints), kCream, Brush::Right, .6f);
    clientCheckpoint({m - 32.5f, 129}, 31, now, done == Profile::kCheckpoints ? Profile::kSteps : part, done == Profile::kCheckpoints, true, 23);
    art.rect({m + 15.5f, 107}, {1, 44}, hex(0xECE8E1, .45f));
    int week = 0;
    for (const bool p : c.me.paid) week += p;
    b.label(HudArt::Medium, 10.5f, {m + 93, 120}, "MISSIONS", hex(0xECE8E1, .85f + .15f * hover), Brush::Right, .2f);
    b.label(HudArt::Medium, 10.5f, {m + 93, 137.5f}, std::to_string(week) + "/" + std::to_string(int(Profile::kCounts)), kCream, Brush::Right, .6f);
    for (size_t k = 0; k < Profile::kCounts; k++) art.rect({m + 100, 112 + 13.6f * float(k)}, {29, 4.6f}, c.me.paid[k] ? kGreen : kCream);

    // the seats: nobody else plays
    const auto arrives = [&](int k) {
        const float q = std::clamp((age - .05f * float(k)) / .3f, 0.f, 1.f);
        return 1 - (1 - q) * (1 - q) * (1 - q);
    };
    for (const float s : {-1.f, 1.f}) {
        const float last = arrives(2), close = arrives(1), up = 24 * (1 - last), rises = 24 * (1 - close);
        drawEmpty(b, m + s * 392, 108, 330 + up, 751 + up, 859 + up, 698 + up, 739 + up, 592 + up, 18, last);
        drawEmpty(b, m + s * 263.7f, 116.2f, 291 + rises, 744 + rises, 860 + rises, 686.5f + rises, 731 + rises, 572 + rises, 19.5f, close);
        ImGui::PushID(int(s));
        if (kit.zone("close seat", {m + s * 263.7f - 30, 540}, {60, 64}) | kit.zone("far seat", {m + s * 392 - (s < 0 ? 40.f : 10.f), 560}, {50, 64})) c.tell("Every match is you alone against the bots.", time);
        ImGui::PopID();
    }
    const float in = arrives(0);
    if (kit.zone("seat", {m - 123, 262}, {246, 590})) c.picksCard = true;
    drawCard(b, {c.me.card, c.me.name, c.me.title, c.me.level(), true, 0}, {m, 266 + 24 * (1 - in)}, 1, in);
    for (int q = 0; q < 4; q++) {
        static constexpr float kTall[]{6, 9.5f, 15, 20};
        art.rect({m + 90 + 5.6f * float(q), 256 - kTall[q]}, {5, kTall[q]}, kGreen.faded(in));
    }

    // the mode, and what can be done before a match
    const Client::Mode& mode = c.mode();
    const ImVec2 tile{41, 347};
    const bool changes = kit.zone("mode", tile, {239, 125}, nullptr, HudArt::GunHover, HudArt::GunSelect) && !c.searches();
    const float w = kit.warm();
    art.cover(c.art.find(std::string("tile:") + mode.id), tile, {239, 125}, {1, 1, 1}, 1.1f + .05f * w);
    b.shade({tile.x, tile.y + 50}, {239, 75}, hex(0x0F1923, 0), hex(0x0F1923, .8f));
    kit.border(tile, {239, 125}, hex(0x8B979F, .6f + .4f * w));
    art.rect({tile.x + 64, tile.y + 123.5f}, {111, 2}, hex(0xECE8E1, .9f));
    b.picture(std::string("mode:") + mode.id, {tile.x + 10, tile.y + 88}, {27, 27}, kCream);
    b.label(HudArt::Title, 19, {tile.x + 43, tile.y + 102.5f}, mode.name, kCream);
    if (changes) c.choosing = true, c.openedAt = time;
    const auto row = [&](const char* id, const char* text, float y, float tall, const char* icon, bool on) {
        ImGui::BeginDisabled(!on);
        const bool pressed = kit.zone(id, {41, y}, {239, tall}, nullptr, HudArt::MenuHover, HudArt::MenuClick);
        ImGui::EndDisabled();
        const float q = on ? kit.warm() : 0;
        art.rect({41, y}, {239, tall}, on ? hex(0x0F1923, .97f) : hex(0x53575B, .92f));
        if (q > .01f) art.rect({41, y}, {239, tall}, hex(0xECE8E1, .1f * q));
        kit.border({41, y}, {239, tall}, on ? hex(0x5D6971, .8f + .2f * q) : hex(0x6B7075, .6f));
        if (on) art.rect({41, y}, {3.5f, tall}, kCream);
        b.label(HudArt::Medium, 10.5f, {58, y + tall / 2}, kit.shortened(HudArt::Medium, 10.5f, text, icon ? 170.f : 205.f), on ? kCream : hex(0x85898C), Brush::Left, .1f);
        if (icon) b.picture(icon, {235, y + tall / 2 - 15}, {30, 30}, on ? kCream : hex(0xA0A3A5));
        return pressed;
    };
    if (row("range", "ENTER RANGE", 477, 50, "icon:range", true)) return go(L"Skins");
    if (row("code", "PARTY CODE", 532, 50, "icon:code", true)) c.tell("There is no party to join: here you play alone.", time);
    if (row("closed", c.me.closedParty ? "PARTY CLOSED" : "PARTY OPEN", 587, 52, nullptr, true)) c.me.closedParty = !c.me.closedParty, saveProfile();
    const float open = kit.glide("closed party", c.me.closedParty ? 0.f : 1.f, 16), kx = 220 + 32 * open;
    b.fill({{222, 607}, {257, 607}, {262, 613}, {257, 619}, {222, 619}}, hex(0x3A444C));
    b.line({{222, 607}, {257, 607}, {262, 613}, {257, 619}, {222, 619}}, kCream, 1.3f);
    b.picture(open > .5f ? "lock_open" : "lock_closed", {kx - 14, 599}, {28, 28});
    row("leave", "LEAVE PARTY", 644, 50, "icon:leave", false);
    // the drill is chosen here too
    if (c.me.mode == 0 && row("drill", chosenDrill().c_str(), 712, 50, "icon:map", !c.searches())) c.go(Client::Custom, time);

    // how good the bots are: each press goes to the next rank
    if (c.isMatch()) {
        const std::string rank = upper("BOTS: " + std::string(kRanks[size_t(settings.botsRank)].name));
        if (row("bots", rank.c_str(), 712, 50, "icon:range", !c.searches())) settings.botsRank = float((int(settings.botsRank) + 1) % int(std::size(kRanks)));
    }

    // what there is to see
    const float rx = right + 1581;
    const auto words = [&](float y, const std::string& title, const std::string& under) {
        b.label(HudArt::Title, 24, {rx + 16, y}, title, kCream);
        b.label(HudArt::Regular, 11.5f, {rx + 16, y + 22.5f}, under, kCream, Brush::Left, .2f);
    };
    const std::vector<std::string> bundles = c.art.names("bundle:");
    if (!bundles.empty()) {
        const std::string& today = bundles[size_t(std::time(nullptr) / 86400) % bundles.size()];
        const std::string shown = "bundle:" + (test.on ? "Hypebeast3" : today);
        if (kit.zone("featured", {rx, 184}, {239, 319}, nullptr, HudArt::GunHover, HudArt::GunSelect)) c.go(Client::Store, time);
        const float q = kit.warm();
        const HudImage* tall = c.art.find(shown + ":tall");
        art.cover(tall ? tall : c.art.find(shown), {rx, 184}, {239, 319}, {1, 1, 1}, 1 + .04f * q);
        b.shade({rx, 383}, {239, 120}, hex(0x0B0F16, 0), hex(0x0B0F16, .85f));
        kit.border({rx, 184}, {239, 319}, hex(0x8B979F, .5f + .5f * q));
        words(461.5f, "FEATURED", "COLLECTION");
    }
    {
        if (kit.zone("event", {rx, 508}, {239, 160}, nullptr, HudArt::GunHover, HudArt::GunSelect)) c.me.mode = 4, saveProfile();
        const float q = kit.warm();
        art.cover(c.art.find("tile:spike"), {rx, 508}, {239, 160}, {.8f, .8f, .8f}, 1.05f + .05f * q);
        b.shade({rx, 540}, {239, 128}, hex(0x0B0F16, .1f), hex(0x0B0F16, .85f));
        kit.border({rx, 508}, {239, 160}, hex(0x4D7FD6, .9f));
        // the light that runs around it
        const float beat = .75f + .25f * std::sin(float(time) * 3);
        for (const float s : {-1.f, 1.f}) {
            const float e = s < 0 ? rx : rx + 239;
            const std::vector<ImVec2> bolt{{e - s * 34, 508}, {e - s * 2, 536}, {e + s * 15, 572}, {e + s * 9, 606}, {e - s * 6, 628}, {e - s * 30, 668}};
            b.line(bolt, hex(0x3F7BFF, .35f * beat), 6);
            b.line(bolt, hex(0xA9CBFF, .95f * beat), 1.5f);
        }
        b.label(HudArt::Title, 24, {rx + 16, 574}, "SPIKE 5V5", kCream);
        b.label(HudArt::Medium, 11, {rx + 16, 606}, "NEW UPDATE", kCream);
        kit.paragraph(HudArt::Regular, 9.2f, {rx + 16, 614}, 212, "Four bots at your side against five. Plant, defuse, first to 13.", kCream);
    }
    {
        if (kit.zone("news", {rx, 672}, {239, 160}, nullptr, HudArt::GunHover, HudArt::GunSelect)) c.news = true;
        const float q = kit.warm();
        art.cover(c.art.find("card:Star_Gazing:W"), {rx, 672}, {239, 160}, {.75f, .75f, .75f}, 1.05f + .05f * q);
        b.shade({rx, 740}, {239, 92}, hex(0x0B0F16, 0), hex(0x0B0F16, .9f));
        kit.border({rx, 672}, {239, 160}, hex(0xB9C0C4, .85f));
        kit.border({rx + 1, 673}, {237, 158}, hex(0xB9C0C4, .6f));
        b.label(HudArt::Medium, 10.5f, {rx + 10, 794}, "HAPPY HOLIDAYS: BUDDIES,", kCream);
        const float x = b.label(HudArt::Medium, 10.5f, {rx + 10, 807.5f}, "RANKS AND A NEW MENU!", kCream);
        b.picture("icon:link", {rx + 15 + x, 802}, {10, 10}, kCream);
        for (int k = 0; k < 4; k++) k ? b.disc({rx + 98 + 14 * float(k), 825.5f}, 1.8f, kCream) : b.diamond({rx + 98, 825.5f}, 3, hex(0x6FD9BE));
    }
    {
        if (kit.zone("notes", {rx, 837}, {239, 59}, nullptr, HudArt::GunHover, HudArt::GunSelect)) c.news = true;
        art.rect({rx, 837}, {239, 59}, hex(0x0F1923, .97f));
        kit.border({rx, 837}, {239, 59}, hex(0x5D6971, .8f + .2f * kit.warm()));
        art.rect({rx, 837}, {3.5f, 59}, hex(0xFF4655));
        b.label(HudArt::Title, 18.5f, {rx + 10, 860}, "PATCH NOTES", kCream);
        b.label(HudArt::Regular, 10, {rx + 10, 880}, kNews, kCream, Brush::Left, .8f);
    }
    if (updateReady() && !c.searches()) {
        const bool pressed = heroButton(b, "update", {rx, 906}, {239, 44}, hex(0x24FFC8));
        b.label(HudArt::Medium, 12, {rx + 119.5f, 928}, "UPDATE AND RESTART", hex(0x0F1923), Brush::Middle);
        if (pressed || (test.update && elapsed() > 2 && !std::exchange(program.pressed, true))) openUpdate(level.name);
    }

    // the button
    const ImVec2 at{m - 110, low + 963};
    if (c.searches()) {
        const long gone = long(time - c.since);
        char clock[16];
        std::snprintf(clock, sizeof clock, "%ld:%02ld", gone / 60, gone % 60);
        b.label(HudArt::Title, 36, {m, low + 922}, clock, kCream, Brush::Middle);
        b.label(HudArt::Medium, 10.5f, {m, low + 890}, "IN QUEUE", kGreen, Brush::Middle, 1);
        if (heroButton(b, "cancel", at, {220, 52}, hex(0x2A3842), c.found < 0)) c.since = -1, sayClient(ClientArt::Cancelled);
        b.label(HudArt::Title, 24, {m, low + 989}, "CANCEL", hex(0xECE8E1, c.found < 0 ? 1.f : .4f), Brush::Middle);
    } else {
        if (heroButton(b, "start", at, {220, 52}, hex(0xFF4655))) startSearch();
        b.label(HudArt::Title, 24.5f, {m, low + 989}, mode.place ? "PLAY" : "FIND MATCH", kCream, Brush::Middle);
    }
    clientFrame(-1);
}

// A checkpoint of the day: the four sides of a diamond, lit from the top, clockwise.
void App::clientCheckpoint(ImVec2 at, float r, int number, int lit, bool whole, bool current, float points) {
    const Brush b{kit, kit.art, program.client->art};
    b.diamond(at, r - 4, hex(0x0F1923, .8f));
    const float gap = r * .1f;
    static constexpr ImVec2 kEnds[]{{0, -1}, {1, 0}, {0, 1}, {-1, 0}};
    for (int k = 0; k < 4; k++) {
        const ImVec2 f = kEnds[k], t = kEnds[(k + 1) % 4];
        const float l = r * 1.02f, sx = (t.x - f.x) * gap, sy = (t.y - f.y) * gap;
        const ImVec2 from{at.x + f.x * l + sx, at.y + f.y * l + sy}, to{at.x + t.x * l - sx, at.y + t.y * l - sy};
        b.line({from, to}, whole ? hex(0x6F7B80) : k < lit ? kGreen : hex(current ? 0x3A444B : 0x333C43), r * .1f);
    }
    if (whole) {
        const float k = r / 43;
        b.line({{at.x - 13 * k, at.y + 1 * k}, {at.x - 4 * k, at.y + 9.5f * k}, {at.x + 14 * k, at.y - 8.5f * k}}, kGreen, 6 * k);
        return;
    }
    b.label(HudArt::Title, points, at, std::to_string(number), current ? kCream : hex(0x5B6368), Brush::Middle);
    if (!current) return;
    static constexpr ImVec2 kNext[]{{0, -1}, {1, 0}, {0, 1}, {-1, 0}};
    const ImVec2 n = kNext[lit % 4];
    b.art.rect({at.x + n.x * r * 1.02f - 2.2f, at.y + n.y * r * 1.02f - 3}, {4.5f, 6}, kCream);
}

// Every mode that can be played, over the lobby.
void App::clientModes() {
    Client& c = *program.client;
    const Brush b{kit, kit.art, c.art};
    HudArt& art = kit.art;
    const float part = std::clamp(float(time - c.openedAt) / .14f, 0.f, 1.f), in = 1 - (1 - part) * (1 - part);
    art.rect({0, 50}, {kit.width() - 60, kit.height() - 50}, hex(0x000000, .55f * in));
    const ImVec2 at{294 - 20 * (1 - in), 174}, size{402, 798};
    art.rect(at, size, hex(0x0F1923, .985f * in));
    const HudColor edge = hex(0x6F7F87, in);
    for (const float y : {at.y, at.y + size.y - 1.5f}) {
        const float gap = y == at.y ? 76.f : 16.f;
        art.rect({at.x, y}, {size.x / 2 - gap, 1.5f}, edge);
        art.rect({at.x + size.x / 2 + gap, y}, {size.x / 2 - gap, 1.5f}, edge);
    }
    for (const float x : {at.x, at.x + size.x - 1.5f}) art.rect({x, at.y}, {1.5f, size.y}, edge);
    b.fill({{at.x + 138, at.y - 1}, {at.x + 263, at.y - 1}, {at.x + 260, at.y + 5}, {at.x + 141, at.y + 5}}, edge);
    b.fill({{at.x + 201, at.y + size.y - 7}, {at.x + 207, at.y + size.y}, {at.x + 195, at.y + size.y}}, edge);
    if (in < .9f) return;

    float y = 196;
    int chosen = -1;
    const auto row = [&](const char* name, bool is) {
        const bool pressed = kit.zone(name, {at.x + 9, y}, {373, 32}, nullptr, HudArt::MenuHover, HudArt::MenuClick);
        const float w = kit.warm();
        art.rect({at.x + 9, y}, {373, 32}, hex(0x273138));
        if (w > .01f) art.rect({at.x + 9, y}, {373, 32}, hex(0xECE8E1, .14f * w));
        b.label(HudArt::Medium, 12, {at.x + 22, y + 16.5f}, name, kCream, Brush::Left, .2f);
        if (is) b.line({{at.x + 354, y + 17}, {at.x + 361, y + 23.5f}, {at.x + 375, y + 9}}, kCream, 4.5f);
        y += 37;
        return pressed;
    };
    const auto title = [&](const char* name) {
        b.label(HudArt::Title, 24, {at.x + 13, y + 13}, name, kCream);
        y += 40;
    };
    std::string group;
    for (const int k : Client::kShown) {
        const Client::Mode& q = Client::kModes[size_t(k)];
        if (group != q.group) {
            if (!group.empty()) y += 13;
            title((group = q.group).c_str());
        }
        if (row(q.name, k == c.me.mode)) chosen = k;
    }
    y += 13;
    title("CUSTOM");
    const bool custom = row("CUSTOM GAME", false);
    if (chosen >= 0) {
        c.me.mode = chosen;
        c.choosing = false;
        saveProfile();
    } else if (custom) c.go(Client::Custom, time);
    else if (const ImVec2 mouse = ImGui::GetIO().MousePos; kit.zone("outside", {0, 50}, {kit.width() - 60, kit.height() - 50}, nullptr, HudArt::Silent, HudArt::Silent) && !(mouse.x > at.x * art.unit() && mouse.x < (at.x + size.x) * art.unit() && mouse.y > at.y * art.unit() && mouse.y < (at.y + size.y) * art.unit()))
        c.choosing = false;
}

// What START plays: the drill chosen, or that it is any of them.
std::string App::chosenDrill() {
    const std::string& file = program.client->me.drill;
    if (!file.empty())
        for (const auto& [map, title] : mapNames)
            for (const SavedDrill& d : drillsOf(textOf(map)))
                if (d.file.filename().string() == file) {
                    return upper(d.title);
                }
    return "RANDOM DRILL";
}

// Who the player is for the others: the card, the name and the title.
void App::clientCards() {
    Client& c = *program.client;
    const Brush b{kit, kit.art, c.art};
    HudArt& art = kit.art;
    const float wide = kit.width(), m = kit.center();
    b.glass({0, 0}, {wide, kit.height()}, hex(0x05080C, .8f));
    art.rect({0, 96}, {wide, 888}, hex(0x0F1B26, .985f));
    b.label(HudArt::Title, 34, {m, 145}, "PLAYER CARDS", hex(0xECE8E1), Brush::Middle);
    const bool closes = kit.zone("close", {m + 794, 117}, {52, 52});
    for (const float s : {-1.f, 1.f})
        for (const float t : {-1.f, 1.f}) b.line({{m + 820 + 3 * t, 143 + 3 * t * s}, {m + 820 + 15 * t, 143 + 15 * t * s}}, hex(0xECE8E1), 3);

    // as the others will see it
    drawCard(b, {c.me.card, c.me.name, c.me.title, c.me.level(), false, c.me.showsRank ? c.me.ranked.bestRank() : 0}, {m - 660, 230}, 1, 1);
    if (!std::exchange(c.renames, true)) std::snprintf(c.typed, sizeof c.typed, "%s", c.me.name.c_str());
    b.label(HudArt::Medium, 10, {m - 800, 884}, "NAME", hex(0xECE8E1, .6f), Brush::Left, 1);
    if (kit.typing(c.typed, sizeof c.typed, "Your name", {m - 800, 896}, {280, 44}, 12) && c.typed[0]) c.me.name = c.typed;

    static constexpr float kCardWide = 134, kCardTall = 320, kApart = 14;
    const std::vector<std::string> names = c.art.names("card:");
    const float left = m - 440;
    kit.beginArea("cards", {left, 203}, {1270, 737});
    const int columns = 8;
    for (int k = 0; k < int(names.size()); k++) {
        const ImVec2 at{left + (kCardWide + kApart) * float(k % columns), kit.areaTop() + (kCardTall + kApart + 18) * float(k / columns)};
        if (!kit.shows(at.y, kCardTall)) continue;
        ImGui::PushID(k);
        const bool chosen = kit.zone("card", at, {kCardWide, kCardTall}, nullptr, HudArt::GunHover, HudArt::SkinEquip);
        const float w = kit.warm();
        const bool is = names[size_t(k)] == c.me.card;
        art.cover(c.art.find("card:" + names[size_t(k)] + ":L"), at, {kCardWide, kCardTall}, {1, 1, 1}, 1 + .04f * w);
        kit.border(at, {kCardWide, kCardTall}, is ? hex(0x1FF0B4) : hex(0xFFFFFF, .2f + .7f * w));
        if (is) art.rect({at.x, at.y + kCardTall - 5}, {kCardWide, 5}, hex(0x1FF0B4));
        std::string title = c.art.text("card:" + names[size_t(k)]);
        if (title.ends_with(" Card")) title.resize(title.size() - 5);
        b.label(HudArt::Regular, 8.5f, {at.x + kCardWide / 2, at.y + kCardTall + 11}, kit.shortened(HudArt::Regular, 8.5f, title, kCardWide), hex(0xECE8E1, .6f + .4f * w), Brush::Middle);
        ImGui::PopID();
        if (!chosen) continue;
        c.me.card = names[size_t(k)];
        saveProfile();
    }
    kit.endArea(float((int(names.size()) + columns - 1) / columns) * (kCardTall + kApart + 18));
    if (closes) closePicker();
}
