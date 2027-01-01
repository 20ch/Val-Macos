// What the Collection has of the player next to the weapons: the card and the wheel of expressions, with the list of sprays.
#include "app/app.h"
#include <algorithm>
#include <cmath>

namespace {
    std::string upper(std::string t) {
        for (char& c : t) c = char(std::toupper(static_cast<unsigned char>(c)));
        return t;
    }

    constexpr ImVec2 kTo[Profile::kSprays]{{0, -1}, {1, 0}, {0, 1}, {-1, 0}};

    // Where the mouse is taken for a place of the wheel.
    ImVec2 placeOf(size_t k, ImVec2 at, float r) { return {at.x + kTo[k].x * r * .66f - r * .34f, at.y + kTo[k].y * r * .66f - r * .34f}; }
}

void drawExpressions(const Brush& b, const Profile& me, ImVec2 at, float r, int lit, float strong) {
    const float hole = r * .31f;
    b.disc(at, r, hex(0x0B1A28, .5f));
    if (lit >= 0) {
        // a quarter of the ring
        std::vector<ImVec2> out;
        const float middle = std::atan2(kTo[lit].y, kTo[lit].x);
        for (int k = 0; k <= 16; k++) {
            const float a = middle + (float(k) / 16 - .5f) * 1.5708f;
            out.push_back({at.x + r * std::cos(a), at.y + r * std::sin(a)});
        }
        for (int k = 16; k >= 0; k--) {
            const float a = middle + (float(k) / 16 - .5f) * 1.5708f;
            out.push_back({at.x + hole * std::cos(a), at.y + hole * std::sin(a)});
        }
        b.fill(out, hex(0xECE8E1, .2f * strong));
    }
    b.ring(at, r, hex(0xC9D8E2, .5f), 1.6f);
    b.ring(at, hole, hex(0xC9D8E2, .4f), 1.3f);
    b.ring(at, hole * .32f, hex(0xC9D8E2, .25f), 1);
    for (const float x : {-.7071f, .7071f})
        for (const float y : {-.7071f, .7071f}) b.line({{at.x + x * hole, at.y + y * hole}, {at.x + x * r, at.y + y * r}}, hex(0xC9D8E2, .3f), 1.2f);
    for (size_t k = 0; k < Profile::kSprays; k++) {
        const float size = r * .48f * (int(k) == lit ? 1 + .1f * strong : 1);
        b.kit.fit(b.client.find("spray:" + me.sprays[k]), {at.x + kTo[k].x * r * .66f - size / 2, at.y + kTo[k].y * r * .66f - size / 2}, {size, size});
    }
}

int expressionAt(ImVec2 from, float r) {
    if (std::hypot(from.x, from.y) < r * .31f) return -1;
    int best = 0;
    for (int k = 1; k < int(Profile::kSprays); k++)
        if (from.x * kTo[k].x + from.y * kTo[k].y > from.x * kTo[best].x + from.y * kTo[best].y) best = k;
    return best;
}

// The column at the right of the weapons.
void App::clientLoadout(float x, float wide) {
    Client& c = *program.client;
    const Brush b{kit, kit.art, c.art};
    HudArt& art = kit.art;
    const float k = wide / 240, m = x + wide / 2, top = 149;
    kit.middle(HudArt::Title, 25 * std::min(k * 1.1f, 1.f), {m, 116}, "PLAYER CARDS", MenuKit::cream());
    const bool opens = kit.zone("player card", {x, top}, {wide, 545 * k}, nullptr, HudArt::GunHover, HudArt::GunSelect);
    const float w = kit.warm();
    const auto p = [&](float a, float y) { return ImVec2{m + a * k, top + y * k}; };
    const HudImage* card = c.art.find("card:" + c.me.card + ":L");
    // whole as far as the name, and then it fades in the point of the frame
    const auto at = [&](float a, float y, float alpha) { return Brush::Corner{p(a, y), {(a + 110) / 220, std::clamp((y - 8) / 525, 0.f, 1.f)}, alpha}; };
    b.fill({p(-110, 8), p(110, 8), p(110, 442), p(32, 524), p(-32, 524), p(-110, 442)}, hex(0x0B1A28, .5f));
    b.cut(card, {at(-110, 8, 1), at(110, 8, 1), at(110, 338, 1), at(-110, 338, 1)}, 1 + .12f * w);
    b.cut(card, {at(-110, 372, .6f), at(110, 372, .6f), at(110, 442, .4f), at(32, 524, .05f), at(-32, 524, .05f), at(-110, 442, .4f)}, .8f);
    const HudColor edge = hex(0xE9F4FA, .75f + .25f * w);
    art.rect(p(-119, 0), {238 * k, 5 * k}, hex(0xECEFF2));
    for (const float s : {-1.f, 1.f}) {
        b.line({p(116 * s, 8), p(116 * s, 338)}, hex(0xE9F4FA, .4f), 1.3f);
        b.line({p(116 * s, 372), p(116 * s, 444), p(32 * s, 526), p(32 * s, 545)}, edge, 1.8f);
    }
    art.rect(p(-119, 338), {238 * k, 34 * k}, hex(0xF5D06E));
    b.label(HudArt::Medium, 11.5f * k, p(0, 355.5f), kit.shortened(HudArt::Medium, 11.5f * k, c.me.name, 210 * k), hex(0x2A2A22), Brush::Middle, .4f);
    b.label(HudArt::Medium, 9 * k, p(0, 388), upper(c.me.title), hex(0xECE8E1, .85f), Brush::Middle, 1.6f);
    if (opens) c.picksCard = true;

    const float r = 128 * k;
    const ImVec2 wheel{m, 882};
    kit.middle(HudArt::Title, 25 * std::min(k * 1.1f, 1.f), {m, 882 - r - 28}, "EXPRESSIONS", MenuKit::cream());
    int lit = -1;
    float strong = 0;
    for (size_t n = 0; n < Profile::kSprays; n++) {
        ImGui::PushID(int(n));
        if (kit.zone("expression", placeOf(n, wheel, r), {r * .68f, r * .68f}, nullptr, HudArt::GunHover, HudArt::GunSelect)) c.picksSpray = int(n), c.wanted[0] = 0;
        if (const float h = kit.warm(); h > strong) strong = h, lit = int(n);
        ImGui::PopID();
    }
    drawExpressions(b, c.me, wheel, r, lit, strong);
}

// Every spray, for the place of the wheel that is lit.
void App::clientSprays() {
    Client& c = *program.client;
    const Brush b{kit, kit.art, c.art};
    HudArt& art = kit.art;
    const float wide = kit.width(), m = kit.center(), half = std::min(820.f, wide / 2 - 40);
    b.glass({0, 0}, {wide, 1080}, hex(0x05080C, .8f));
    art.rect({0, 96}, {wide, 888}, hex(0x0F1B26, .985f));
    b.label(HudArt::Title, 34, {m, 145}, "EXPRESSIONS", hex(0xECE8E1), Brush::Middle);
    const bool closes = kit.zone("close", {m + half - 26, 117}, {52, 52});
    for (const float s : {-1.f, 1.f})
        for (const float t : {-1.f, 1.f}) b.line({{m + half + 3 * t, 143 + 3 * t * s}, {m + half + 15 * t, 143 + 15 * t * s}}, hex(0xECE8E1), 3);

    constexpr float r = 176;
    const ImVec2 wheel{m - half + r, 500};
    for (size_t n = 0; n < Profile::kSprays; n++) {
        ImGui::PushID(int(n));
        if (kit.zone("place", placeOf(n, wheel, r), {r * .68f, r * .68f}, nullptr, HudArt::MenuHover, HudArt::MenuClick)) c.picksSpray = int(n);
        ImGui::PopID();
    }
    std::string& mine = c.me.sprays[size_t(c.picksSpray)];
    drawExpressions(b, c.me, wheel, r, c.picksSpray, 1);
    b.label(HudArt::Title, 26, {wheel.x, wheel.y + r + 46}, upper(c.art.text("spray:" + mine)), hex(0xECE8E1), Brush::Middle);
    b.label(HudArt::Regular, 10.5f, {wheel.x, wheel.y + r + 80}, "Choose a place, and then its spray.", hex(0xECE8E1, .6f), Brush::Middle);
    kit.typing(c.wanted, sizeof c.wanted, "Search", {m - half, 203}, {2 * r, 46}, 12, true);

    constexpr float kSide = 138, kPitch = 150, kRow = 172;
    const float left = m - half + 2 * r + 60, room = m + half + 26 - left;
    const int columns = std::max(int(room / kPitch), 1);
    const ImGuiTextFilter filter(c.wanted);
    kit.beginArea("sprays", {left, 203}, {room, 737});
    int k = 0;
    for (const std::string& name : c.art.names("spray:")) {
        const std::string& title = c.art.text("spray:" + name);
        if (!filter.PassFilter(title.c_str())) continue;
        const ImVec2 at{left + kPitch * float(k % columns), kit.areaTop() + kRow * float(k / columns)};
        k++;
        if (!kit.shows(at.y, kRow)) continue;
        ImGui::PushID(name.c_str());
        const bool chosen = kit.zone("spray", at, {kSide, kSide}, nullptr, HudArt::GunHover, HudArt::SkinEquip);
        ImGui::PopID();
        const float w = kit.warm(), in = 14 - 6 * w;
        const bool is = name == mine;
        b.shade(at, {kSide, kSide}, hex(0xECE8E1, .05f + .06f * w), hex(0xECE8E1, .12f + .1f * w));
        kit.fit(c.art.find("spray:" + name), {at.x + in, at.y + in}, {kSide - 2 * in, kSide - 2 * in});
        kit.border(at, {kSide, kSide}, is ? hex(0x1FF0B4) : hex(0xFFFFFF, .15f + .6f * w));
        if (is) art.rect({at.x, at.y + kSide - 4}, {kSide, 4}, hex(0x1FF0B4));
        b.label(HudArt::Regular, 8.8f, {at.x + kSide / 2, at.y + kSide + 13}, kit.shortened(HudArt::Regular, 8.8f, title, kSide), hex(0xECE8E1, .6f + .4f * w), Brush::Middle);
        if (!chosen) continue;
        mine = name;
        saveProfile();
    }
    kit.endArea(float((k + columns - 1) / columns) * kRow);
    if (!k) b.label(HudArt::Regular, 11, {left + 6, 224}, "No spray with this name.", hex(0xECE8E1, .6f));
    if (closes) closePicker();
}
