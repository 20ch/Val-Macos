// What every page of the main menu has around it: the bar with the icons, the column of the friends, the path of the page with its tabs, and the
// pieces the pages share. Places are the ones of the game at 1920 x 1080.
#include "app/app.h"
#include "app/menu/client/client_parts.h"
#include <algorithm>
#include <cmath>

std::string upper(std::string t) {
    for (char& c : t) c = char(std::toupper(static_cast<unsigned char>(c)));
    return t;
}

std::string dotted(long n) {
    std::string s = std::to_string(n);
    for (int k = int(s.size()) - 3; k > 0; k -= 3) s.insert(size_t(k), ",");
    return s;
}

std::string clockOf(long seconds) {
    char b[32];
    const long days = seconds / 86400, h = seconds / 3600 % 24, m = seconds / 60 % 60, s = seconds % 60;
    if (days) std::snprintf(b, sizeof b, "%ld:%02ld:%02ld:%02ld", days, h, m, s);
    else std::snprintf(b, sizeof b, "%02ld:%02ld:%02ld", h, m, s);
    return b;
}

// The act changes every two months, as in the game.
ActNow actNow() {
    const std::time_t now = std::time(nullptr);
    std::tm t{};
    localtime_s(&t, &now);
    static constexpr const char* kActs[]{"I", "II", "III", "IV", "V", "VI"};
    std::tm end = t;
    end.tm_mon = t.tm_mon / 2 * 2 + 2;
    end.tm_mday = 1;
    end.tm_hour = end.tm_min = end.tm_sec = 0;
    const int days = std::max(1, int(std::ceil(std::difftime(std::mktime(&end), now) / 86400)));
    return {t.tm_year + 1900, kActs[t.tm_mon / 2], days};
}

namespace {
    const HudColor kCream = hex(0xECE8E1);
}

void drawCredits(const Brush& b, ImVec2 m, float r, const HudColor& color) { b.picture("money:kc", {m.x - r, m.y - r}, {2 * r, 2 * r}, color); }
void drawPoints(const Brush& b, ImVec2 m, float r, const HudColor& color) { b.picture("money:vp", {m.x - r, m.y - r}, {2 * r, 2 * r}, color); }

// With a word between < > in the text of the game, what comes after it is in bold until </>.
float drawWords(const Brush& b, ImVec2 at, float wide, const std::string& text, float points, float line, const HudColor& color) {
    HudArt& art = b.art;
    const float gap = art.measure(HudArt::Regular, points, "a b").x - art.measure(HudArt::Regular, points, "ab").x;
    float x = 0, y = 0;
    bool bold = false;
    size_t k = 0;
    const auto put = [&](const std::string& word, bool spaced) {
        const HudArt::Face face = bold ? HudArt::Bold : HudArt::Regular;
        const float w = art.measure(face, points, word, .2f).x;
        if (x > 0 && x + (spaced ? gap : 0) + w > wide) x = 0, y += line;
        else if (spaced && x > 0) x += gap;
        b.label(face, points, {at.x + x, at.y + y + line / 2}, word, color, Brush::Left, .2f);
        x += w;
    };
    std::string word;
    bool spaced = false;
    const auto flush = [&] {
        if (!word.empty()) put(word, spaced), spaced = false;
        word.clear();
    };
    while (k < text.size()) {
        const char c = text[k];
        if (c == '<') {
            flush();
            const size_t end = text.find('>', k);
            if (end == text.npos) break;
            bold = text.compare(k, 3, "</>") != 0;
            k = end + 1;
            continue;
        }
        if (c == '\n') flush(), x = 0, y += line, spaced = false;
        else if (c == ' ') flush(), spaced = true;
        else word += c;
        k++;
    }
    flush();
    return y + line;
}

void drawPanel(const Brush& b, ImVec2 at, ImVec2 size, const HudColor& fill, float line) {
    b.art.rect(at, size, fill);
    b.kit.border(at, size, hex(0x7C8A92, line));
    b.kit.border({at.x + 1, at.y + 1}, {size.x - 2, size.y - 2}, hex(0x7C8A92, line * .7f));
}

// Of a section of the career: its name and the line under it.
void drawHeading(const Brush& b, ImVec2 at, float wide, const char* name) {
    b.label(HudArt::Medium, 12, {at.x, at.y + 11}, name, kCream, Brush::Left, .2f);
    b.art.rect({at.x, at.y + 25}, {wide, 1}, hex(0xECE8E1, .45f));
}

// The thick button of the game: a frame, open at its sides, around it.
bool heroButton(const Brush& b, const char* id, ImVec2 at, ImVec2 size, const HudColor& fill, bool on) {
    ImGui::BeginDisabled(!on);
    const bool pressed = b.kit.zone(id, at, size, nullptr, HudArt::MenuHover, HudArt::MenuClick);
    ImGui::EndDisabled();
    const float w = on ? b.kit.warm() : 0, in = 5 - 2 * w, gap = size.y * .46f;
    const HudColor edge = hex(0xECE8E1, on ? .9f : .35f);
    b.art.rect(at, {size.x, 1.3f}, edge);
    b.art.rect({at.x, at.y + size.y - 1.3f}, {size.x, 1.3f}, edge);
    for (const float x : {at.x, at.x + size.x - 1.3f}) {
        b.art.rect({x, at.y}, {1.3f, gap}, edge);
        b.art.rect({x, at.y + size.y - gap}, {1.3f, gap}, edge);
    }
    b.art.rect({at.x + in, at.y + in}, {size.x - 2 * in, size.y - 2 * in}, fill);
    if (w > .01f) b.art.rect({at.x + in, at.y + in}, {size.x - 2 * in, size.y - 2 * in}, hex(0xFFFFFF, .16f * w + .12f * b.kit.held()));
    return pressed;
}

// The card of somebody, as the lobby shows it. k: 1 is its size there; seen: how much of it there is
void drawLevel(const Brush& b, ImVec2 middle, int level, float k, float seen) {
    const int hundred = std::clamp((level - 1) / 100, 0, 4), tier = (level - 1) % 100 / 20 + 1;
    b.art.image(b.client.find("level:" + std::to_string(hundred + 1) + ":" + std::to_string(tier)), {middle.x - 38 * k, middle.y - 16 * k}, {76 * k, 32 * k}, {1, 1, 1, seen});
    b.label(HudArt::Medium, 10 * k, {middle.x, middle.y + .5f * k}, std::to_string(level), hex(0xECE8E1, seen), Brush::Middle, .3f);
}

void drawCard(const Brush& b, const CardSeen& s, ImVec2 top, float k, float seen) {
    HudArt& art = b.art;
    const auto p = [&](float x, float y) { return ImVec2{top.x + x * k, top.y + y * k}; };
    const auto tint = [&](unsigned rgb, float a = 1) { return hex(rgb, a * seen); };
    constexpr float kHalf = 123, kTall = 590;
    const HudImage* picture = b.client.find("card:" + s.card + ":L");
    const auto at = [&](float x, float y, float alpha) { return Brush::Corner{p(x, y), {(x + kHalf) / (2 * kHalf), std::clamp(y / kTall, 0.f, 1.f)}, alpha * seen}; };
    b.cut(picture, {at(-kHalf, 0, 1), at(kHalf, 0, 1), at(kHalf, 356, 1), at(-kHalf, 356, 1)});
    b.cut(picture, {at(-kHalf, 356, 1), at(kHalf, 356, 1), at(kHalf, 440, .97f), at(-kHalf, 440, .97f)}, .92f);
    b.cut(picture, {at(-kHalf, 440, .97f), at(kHalf, 440, .97f), at(kHalf, kTall, 0), at(-kHalf, kTall, 0)}, .92f);
    b.shade(p(-kHalf, 268), {2 * kHalf * k, 88 * k}, tint(0x0A1118, 0), tint(0x0A1118, .55f));
    b.shade(p(-kHalf, 358), {2 * kHalf * k, 130 * k}, tint(0x0A1118, .78f), tint(0x0A1118, 0));

    // the frame, of the level
    static constexpr unsigned kMetal[]{0x8A7050, 0xB5764B, 0xA8B4BC, 0xD9B75E, 0x6FC7C1};
    const int hundred = std::clamp((s.level - 1) / 100, 0, 4);
    const HudColor thin = tint(kMetal[hundred], .5f);
    art.rect(p(-kHalf, -5), {2 * kHalf * k, 6.5f * k}, tint(kMetal[hundred]));
    for (const float m : {-1.f, 1.f}) {
        b.line({p(kHalf * m, 0), p(kHalf * m, 412), p(0, 534)}, thin, 1);
        b.line({p(103.5f * m, 260), p(103.5f * m, 456), p(0, 559)}, thin, 1);
        b.fill({p(105 * m, 13), p(90 * m, 13), p(105 * m, 28)}, tint(0xC4A478, .9f));
        b.fill({p(101.5f * m, 422), p(59.5f * m, 463), p(59.5f * m, 488), p(101.5f * m, 447)}, tint(0xF0CB74));
    }
    drawLevel(b, p(0, -3.5f), s.level, k, seen);

    art.rect(p(-kHalf, 354), {2 * kHalf * k, 4 * k}, tint(s.ready ? 0x24FFC8 : 0x6B7780));
    if (s.ready) b.label(HudArt::Bold, 11.5f * k, p(0, 342.5f), "READY", tint(0x24FFC8), Brush::Middle, .2f);
    b.label(HudArt::Bold, 11.5f * k, p(0, 378), b.kit.shortened(HudArt::Bold, 11.5f * k, s.name, 200 * k), tint(0xF0CB74), Brush::Middle);
    b.label(HudArt::Medium, 9 * k, p(0, 394), s.title, tint(0xECE8E1), Brush::Middle);
    if (s.rank > 0) b.picture("rank:" + std::to_string(s.rank), p(-21, 424), {42 * k, 42 * k}, {1, 1, 1, seen});
    b.picture("icon:muted", p(-21, 457), {42 * k, 42 * k}, tint(0xECE8E1));
}

// The bar of the top. tab: the icon that is lit, in the order they have; -1: the one of PLAY
void App::clientBar(int tab) {
    Client& c = *program.client;
    const Brush b{kit, kit.art, c.art};
    const float right = kit.width() - 1920;
    b.across({0, 0}, {kit.width(), 50}, hex(0x0A0F16, .96f), hex(0x0F1C27, .93f));
    const auto leaves = [&](int to) {
        c.result.reset();
        c.choosing = false;
        page = to;
    };

    const bool plays = kit.zone("play", {0, 0}, {210, 50}, nullptr, HudArt::MenuHover, HudArt::MenuClick), here = tab < 0;
    const float w = kit.warm();
    b.fill({{0, 1}, {226, 1}, {184, 48.5f}, {0, 48.5f}}, here ? hex(0xECE8E1) : hex(0xFF4655));
    if (w > .01f) b.fill({{0, 1}, {226, 1}, {184, 48.5f}, {0, 48.5f}}, hex(0xFFFFFF, .18f * w));
    const HudColor dark = hex(0x0F1923);
    if (c.searches()) {
        // on every page, how long it has been looking
        const long gone = long(time - c.since);
        char clock[16];
        std::snprintf(clock, sizeof clock, "%ld:%02ld", gone / 60, gone % 60);
        b.label(HudArt::Bold, 10.5f, {22, 16}, c.found < 0 ? "IN QUEUE" : "MATCH FOUND", here ? dark : hex(0xECE8E1), Brush::Left, .5f);
        b.label(HudArt::Title, 19, {22, 34}, clock, here ? dark : hex(0xECE8E1));
        b.picture("logo", {128, 6}, {40, 40}, dark);
    } else {
        b.picture("logo", {23, -1}, {50, 50}, dark);
        b.label(HudArt::Title, 31.5f, {75, 26}, "PLAY", here ? dark : hex(0xECE8E1));
    }
    if (plays) leaves(MatchPage), c.go(Client::Lobby, time);

    static constexpr const char* kIcons[]{"battlepass", "agents", "career", "premier", "collection", "store"};
    static constexpr const char* kTips[]{"BATTLEPASS", "AGENTS", "CAREER", "PREMIER", "COLLECTION", "STORE"};
    for (int k = 0; k < 6; k++) {
        const float x = 289 + 75 * float(k);
        const bool pressed = kit.zone(kIcons[k], {x - 36, 0}, {72, 50}, nullptr, HudArt::MenuHover, HudArt::MenuClick), lit = k == tab;
        const float q = kit.warm();
        if (lit) b.fill({{x - 8, 4}, {x + 47.5f, 4}, {x + 9, 47}, {x - 46.5f, 47}}, hex(0xECE8E1));
        else if (q > .01f) {
            b.fill({{x - 8, 4}, {x + 47.5f, 4}, {x + 9, 47}, {x - 46.5f, 47}}, hex(0xECE8E1, .12f * q));
            kit.tip(kTips[k]);
        }
        const float side = k == 3 ? 39 : 28;
        b.picture(std::string("nav:") + kIcons[k], {x - side / 2, 25 - side / 2}, {side, side}, lit ? dark : hex(0xECE8E1, .92f + .08f * q));
        if (!pressed) continue;
        if (k == 3) {
            c.tell("Premier is played by teams: here you play alone.", time);
            continue;
        }
        leaves(k == 4 ? CollectionPage : MatchPage);
        if (k == 4) shelf = {};
        else c.go(k == 0 ? Client::Progression : k == 1 ? Client::Agents : k == 2 ? Client::Career : Client::Store, time);
    }

    // what there is to know, what one has, and the settings
    if (const std::string busy = readingLine(); !busy.empty()) {
        kit.zone("busy", {right + 1580, 6}, {34, 38}, nullptr, HudArt::Silent, HudArt::Silent);
        b.picture("icon:alert", {right + 1585, 14}, {23, 23});
        kit.tip(busy.c_str());
    }
    const bool unread = c.me.seen != kNews;
    if (kit.zone("mail", {right + 1612, 4}, {36, 42})) c.news = true;
    b.picture("icon:mail", {right + 1616, 14}, {24, 24}, kCream);
    if (unread) {
        b.fill({{right + 1624, 8}, {right + 1643, 8}, {right + 1643, 22}, {right + 1629, 22}, {right + 1624, 17}}, hex(0xF0CB74));
        b.label(HudArt::Medium, 8.5f, {right + 1633.5f, 15}, "1", dark, Brush::Middle);
    }
    drawPoints(b, {right + 1672, 25}, 12, kCream);
    b.label(HudArt::Medium, 10.5f, {right + 1688, 25}, "0", kCream);
    b.picture("money:rp", {right + 1729, 13}, {24, 24}, kCream);
    b.label(HudArt::Medium, 10.5f, {right + 1757, 25}, std::to_string(10 * (c.me.level() - 1)), kCream);
    drawCredits(b, {right + 1802, 25}, 12, kCream);
    b.label(HudArt::Medium, 10.5f, {right + 1818, 25}, dotted(c.me.credits), kCream);
    if (kit.zone("settings", {right + 1864, 0}, {50, 50})) leaves(GeneralPage);
    const float turn = 34 + 3 * kit.warm();
    b.picture("nav:settings", {right + 1889 - turn / 2, 25 - turn / 2}, {turn, turn}, kCream);
}

// The column of the friends: only the player is there, who plays alone.
void App::clientSocial() {
    Client& c = *program.client;
    const Brush b{kit, kit.art, c.art};
    HudArt& art = kit.art;
    const float x = kit.width() - 60, tall = kit.height();
    b.across({x - 8, 50}, {8, tall - 50}, hex(0x000000, 0), hex(0x000000, .25f));
    art.rect({x, 50}, {60, tall - 50}, hex(0x1B2129, .96f));
    art.rect({x, 50}, {60, 98}, hex(0x2C3035, .95f));
    if (kit.zone("party", {x, 50}, {60, 98})) c.tell("Nobody else here: every match is you against the bots.", time);
    b.picture("icon:party", {x + 12.5f, 81.5f}, {35, 35}, hex(0xECE8E1, .95f));

    // oneself
    const bool mine = kit.zone("me", {x + 3, 160}, {55, 54});
    b.picture("card:" + c.me.card + ":S", {x + 3, 160}, {55, 54});
    kit.border({x + 3, 160}, {55, 54}, hex(0xFFFFFF, .9f * kit.warm()));
    if (mine) c.picksCard = true;
    const auto dot = [&](float y, unsigned rgb) {
        b.disc({x + 52, y}, 6.5f, hex(0x1B2129));
        b.ring({x + 52, y}, 5, hex(rgb), 1.4f);
        b.disc({x + 52, y}, 3.2f, hex(rgb));
    };
    dot(204.5f, 0x7FD9BE);
    float y = 224;
    for (const char* name : {"logo", "icon:riot", "icon:discord"}) {
        art.rect({x, y}, {60, 40}, hex(0x4A4C4E));
        const float side = name[0] == 'l' ? 44 : 23;
        b.picture(name, {x + 30 - side / 2, y + 20 - side / 2}, {side, side}, hex(0xA3A3A2));
        y += 46;
    }
    y += 3;
    for (; y < tall; y += 62) {
        art.rect({x + 3, y}, {55, 54}, hex(0x282C31));
        b.picture("logo", {x + 1, y - 2}, {58, 58}, hex(0x4A4E52));
        dot(y + 45, 0x6B7175);
    }
}

// Under the bar: where one is, and the tabs of the page. Returns the tab that is open.
int App::clientCrumbs(const char* name, const std::vector<const char*>& tabs, int current) {
    const Brush b{kit, kit.art, program.client->art};
    HudArt& art = kit.art;
    b.across({0, 50}, {250, 35}, hex(0x0F1923, .8f), hex(0x0F1923, 0));
    b.fill({{47, 63.5f}, {54, 63.5f}, {58.5f, 68.5f}, {54, 73.5f}, {47, 73.5f}}, hex(0x8B8E8F));
    b.label(HudArt::Medium, 11.5f, {72, 68.5f}, name, hex(0x8B8E8F), Brush::Left, .3f);
    if (tabs.empty()) return current;
    constexpr float kPoints = 11.5f, kGap = 50.6f;
    std::vector<float> wide;
    float all = 0;
    for (const char* t : tabs) all += wide.emplace_back(art.measure(HudArt::Medium, kPoints, t, .2f).x) + kGap;
    b.fill({{257, 51}, {267 + all, 51}, {237 + all, 85}, {229, 85}}, hex(0x0F1923, .55f));
    float x = 267;
    for (size_t k = 0; k < tabs.size(); k++) {
        if (kit.zone(tabs[k], {x - kGap / 2, 51}, {wide[k] + kGap, 34}, nullptr, HudArt::SubtabHover) && int(k) != current) current = int(k);
        const float w = kit.warm();
        if (int(k) == current) {
            const float from = x - 10, to = x + wide[k] + 40;
            const HudColor none = hex(0xFFFFFF, .04f), lit = hex(0xFFFFFF, .3f);
            kit.skewed(from - 28, to - 29, 51, 84, 28, {none, none, lit, hex(0xFFFFFF, .1f)});
            art.rect({from - 28, 83.5f}, {to - from - 1, 2}, hex(0xECE8E1));
        }
        b.label(HudArt::Medium, kPoints, {x, 68}, tabs[k], HudColor{std::lerp(kCream.r, hex(0x24FFC8).r, w), std::lerp(kCream.g, hex(0x24FFC8).g, w), std::lerp(kCream.b, hex(0x24FFC8).b, w), 1}, Brush::Left, .2f);
        x += wide[k] + kGap;
    }
    return current;
}

// Around every page: what is behind it was drawn before.
void App::clientFrame(int tab) {
    clientSocial();
    clientChat();
    clientBar(tab);
}

// The line to write to the party, which is only oneself.
void App::clientChat() {
    Client& c = *program.client;
    const Brush b{kit, kit.art, c.art};
    HudArt& art = kit.art;
    const float y = kit.height() - 34;
    art.rect({3, y}, {444, 32}, hex(0x12161C, .88f));
    b.label(HudArt::Regular, 11.5f, {16, y + 15}, "Party:", hex(0x8C85C4));
    const ImVec2 m{432, y + 15};
    b.line({{m.x - 11, m.y + 12}, {m.x - 11, m.y - 1}, {m.x - 1, m.y - 11}, {m.x + 5, m.y - 11}, {m.x + 11, m.y - 6}, {m.x + 11, m.y + 1}, {m.x + 1, m.y + 12}}, hex(0xB9BABA), 1.4f, true);
    b.ring({m.x, m.y + .5f}, 6, hex(0xB9BABA), 1.3f);
    b.disc({m.x - 1.5f, m.y + 1.5f}, 3, hex(0xB9BABA));
    ImGui::SetCursorScreenPos(b.at({66, y + 4}));
    ImGui::PushFont(art.font(HudArt::Regular), art.letterHeight(HudArt::Regular, 11) * art.unit() / ImGui::GetStyle().FontScaleDpi);
    ImGui::PushStyleColor(ImGuiCol_FrameBg, 0);
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2{0, 0});
    ImGui::SetNextItemWidth(340 * art.unit());
    if (ImGui::InputText("##party chat", c.chat, sizeof c.chat, ImGuiInputTextFlags_EnterReturnsTrue) && c.chat[0]) {
        c.tell(c.me.name + ": " + c.chat, time);
        c.chat[0] = 0;
    }
    ImGui::PopStyleVar();
    ImGui::PopStyleColor();
    ImGui::PopFont();
}

void App::clientTold() {
    Client& c = *program.client;
    const float age = float(time - c.toldAt), part = std::clamp(std::min(age / .15f, (3.2f - age) / .3f), 0.f, 1.f);
    if (part <= 0 || c.told.empty()) return;
    const Brush b{kit, kit.art, c.art};
    const float m = (kit.width() - 60) / 2, wide = kit.art.measure(HudArt::Medium, 11.5f, c.told).x + 56, y = kit.height() - 170;
    kit.art.rect({m - wide / 2, y}, {wide, 44}, hex(0x0F1923, .95f * part));
    kit.border({m - wide / 2, y}, {wide, 44}, hex(0xECE8E1, .35f * part));
    kit.art.rect({m - wide / 2, y}, {3, 44}, hex(0x24FFC8, part));
    b.label(HudArt::Medium, 11.5f, {m, y + 22}, c.told, hex(0xECE8E1, part), Brush::Middle);
}

// What is new in this version, over the page.
void App::clientNews() {
    Client& c = *program.client;
    const Brush b{kit, kit.art, c.art};
    HudArt& art = kit.art;
    if (c.me.seen != kNews) c.me.seen = kNews;
    const float m = kit.width() / 2, y = kit.height() / 2 - 300;
    art.rect({0, 0}, {kit.width(), kit.height()}, hex(0x05080C, .8f));
    art.rect({m - 420, y}, {840, 600}, hex(0x0F1923));
    kit.border({m - 420, y}, {840, 600}, hex(0xECE8E1, .4f));
    art.rect({m - 420, y}, {5, 600}, hex(0xFF4655));
    b.label(HudArt::Title, 34, {m - 376, y + 58}, std::string("PATCH NOTES ") + kNews, kCream);
    static constexpr std::pair<const char*, const char*> kLines[]{
#ifdef __APPLE__
        {"A MAC APPLICATION", "The game runs on Apple silicon by itself, without Wine or Rosetta: it opens sooner, stutters less and asks less of your Mac."},
        {"ONE WINDOW FOR EVERYTHING", "Paste your key and the files of VALORANT are downloaded, with pause and resume. Hold Option while Val-Macos opens to see it again, for a new key or a new version of VALORANT."},
        {"IT UPDATES BY ITSELF", "New versions are downloaded while you play, and open the next time."},
#else
        {"THIS ONE IS THE OLD WAY", "Val-Macos is now an application of the Mac, without Wine: it opens sooner, stutters less, and updates by itself. Your files, settings and rank are kept."},
        {"HOW TO CHANGE", "Close the game, open Terminal in the folder of Val-Macos and write: git pull && mac/install.sh"},
#endif
        {"IN 1.09", "The finishers of the skins, and the agents come with their weapons and effects."}};
    float at = y + 122;
    for (const auto& [name, text] : kLines) {
        b.label(HudArt::Medium, 13, {m - 376, at}, name, hex(0x24FFC8), Brush::Left, .5f);
        at += 20 + kit.paragraph(HudArt::Regular, 11.5f, {m - 376, at + 14}, 750, text, hex(0xECE8E1, .85f)) + 30;
    }
    if (heroButton(b, "news ok", {m - 110, y + 526}, {220, 52}, kCream)) closePicker();
    b.label(HudArt::Medium, 14, {m, y + 552}, "CLOSE", hex(0x0F1923), Brush::Middle);
}
