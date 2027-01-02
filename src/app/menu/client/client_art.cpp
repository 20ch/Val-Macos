#include "app/menu/client/client_art.h"
#include "engine/core/file_reader.h"
#include <algorithm>
#include <cmath>
#include <cstring>

HudColor hex(unsigned rgb, float alpha) {
    const auto linear = [](unsigned v) {
        const float c = float(v & 255) / 255;
        return c <= .04045f ? c / 12.92f : std::pow((c + .055f) / 1.055f, 2.4f);
    };
    return {linear(rgb >> 16), linear(rgb >> 8), linear(rgb), alpha};
}

bool ClientArt::read(ID3D11Device* d, const std::filesystem::path& file, std::string& error) {
    try {
        FileReader l;
        if (!readWhole(file, l.b)) throw std::runtime_error("no file");
        char mark[4];
        l.copy(mark, 4);
        if (std::memcmp(mark, kVersion, 4)) throw std::runtime_error("bad file");
        std::map<std::string, HudImage> images = HudArt::readImages(d, l);
        for (size_t n = l.count(8); n > 0; n--) {
            const std::string name = l.text();
            texts_[name] = l.text();
        }
        sounds = readEvents(l);
        if (sounds.size() != kSounds) throw std::runtime_error("missing sound");
        images_ = std::move(images);
        return true;
    } catch (const std::exception& e) {
        error = e.what();
        return false;
    }
}

const HudImage* ClientArt::find(const std::string& name) const {
    if (const auto i = images_.find(name); i != images_.end()) return &i->second;
    // until an older file is read again
    for (const auto& [id, other] : {std::pair{":spike", ":drills"}, {":skirmish", ":deathmatch"}})
        if (const size_t at = name.find(id); at != name.npos && at + std::strlen(id) == name.size())
            if (const auto i = images_.find(name.substr(0, at) + other); i != images_.end()) return &i->second;
    return nullptr;
}

const std::string& ClientArt::text(const std::string& name) const {
    static const std::string none;
    const auto i = texts_.find(name);
    return i == texts_.end() ? none : i->second;
}

std::vector<std::string> ClientArt::names(const std::string& start) const {
    std::vector<std::string> r;
    for (auto i = texts_.lower_bound(start); i != texts_.end() && i->first.starts_with(start); ++i)
        if (i->first.find(':', start.size()) == std::string::npos) r.push_back(i->first.substr(start.size()));
    return r;
}

float Brush::label(HudArt::Face face, float points, ImVec2 place, const std::string& text, const HudColor& color, Align align, float spacing) const {
    if (text.empty()) return 0;
    const float wide = art.measure(face, points, text, spacing).x;
    art.centered(face, points, {align == Middle ? place.x : align == Left ? place.x + wide / 2 : place.x - wide / 2, place.y}, text, color, {0, 0, 0, 0}, spacing);
    return wide;
}

void Brush::line(const std::vector<ImVec2>& points, const HudColor& color, float thick, bool closed) const {
    std::vector<ImVec2> p;
    for (const ImVec2& v : points) p.push_back(at(v));
    art.list()->AddPolyline(p.data(), int(p.size()), color.packed(), closed ? ImDrawFlags_Closed : 0, std::max(thick * art.unit(), 1.f));
}

void Brush::fill(const std::vector<ImVec2>& points, const HudColor& color) const {
    std::vector<ImVec2> p;
    for (const ImVec2& v : points) p.push_back(at(v));
    art.list()->AddConcavePolyFilled(p.data(), int(p.size()), color.packed());
}

void Brush::disc(ImVec2 middle, float radius, const HudColor& color) const { art.list()->AddCircleFilled(at(middle), radius * art.unit(), color.packed()); }

void Brush::glow(ImVec2 middle, float radius, const HudColor& color, float tall, float hard) const {
    constexpr int kRings = 10, kSides = 48;
    ImDrawList* l = art.list();
    const ImVec2 white = ImGui::GetFontTexUvWhitePixel(), m = at(middle);
    l->PrimReserve(kRings * kSides * 6, (kRings + 1) * kSides);
    const unsigned first = l->_VtxCurrentIdx;
    for (int k = 0; k < kRings; k++)
        for (int i = 0; i < kSides; i++) {
            const int n = (i + 1) % kSides, a = k * kSides + i, b = k * kSides + n;
            for (const int v : {a, b, b + kSides, a, b + kSides, a + kSides}) l->PrimWriteIdx(ImDrawIdx(first + unsigned(v)));
        }
    for (int k = 0; k <= kRings; k++) {
        const float part = float(k) / kRings, r = radius * art.unit() * (k ? hard + (1 - hard) * part : 0), left = 1 - part;
        const ImU32 tint = color.faded(left * left * (3 - 2 * left)).packed();
        for (int i = 0; i < kSides; i++) {
            const float turn = 6.2831853f * float(i) / kSides;
            l->PrimWriteVtx({m.x + std::cos(turn) * r, m.y + std::sin(turn) * r * tall}, white, tint);
        }
    }
}

void Brush::ray(ImVec2 from, ImVec2 to, float thick, const HudColor& color) const {
    ImDrawList* l = art.list();
    const ImVec2 white = ImGui::GetFontTexUvWhitePixel(), a = at(from), b = at(to), m{(a.x + b.x) / 2, (a.y + b.y) / 2};
    const float long_ = std::max(std::hypot(b.x - a.x, b.y - a.y), .01f), x = -(b.y - a.y) / long_ * thick * art.unit(), y = (b.x - a.x) / long_ * thick * art.unit();
    l->PrimReserve(12, 5);
    const unsigned first = l->_VtxCurrentIdx;
    for (const int v : {4, 0, 2, 4, 2, 1, 4, 1, 3, 4, 3, 0}) l->PrimWriteIdx(ImDrawIdx(first + unsigned(v)));
    const ImU32 none = color.faded(0).packed();
    for (const ImVec2 p : {a, b, ImVec2{m.x + x, m.y + y}, ImVec2{m.x - x, m.y - y}}) l->PrimWriteVtx(p, white, none);
    l->PrimWriteVtx(m, white, color.packed());
}

void Brush::ring(ImVec2 middle, float radius, const HudColor& color, float thick, float from, float part) const {
    constexpr float kTurn = 6.2831853f, kTop = -kTurn / 4;
    if (part <= 0) return;
    ImDrawList* l = art.list();
    l->PathArcTo(at(middle), radius * art.unit(), kTop + from * kTurn, kTop + (from + std::min(part, 1.f)) * kTurn, 48);
    l->PathStroke(color.packed(), part >= 1 ? ImDrawFlags_Closed : 0, thick * art.unit());
}

void Brush::shade(ImVec2 from, ImVec2 size, const HudColor& top, const HudColor& bottom) const {
    kit.skewed(from.x, from.x + size.x, from.y, from.y + size.y, 0, {top, top, bottom, bottom});
}

void Brush::across(ImVec2 from, ImVec2 size, const HudColor& left, const HudColor& right) const {
    kit.skewed(from.x, from.x + size.x, from.y, from.y + size.y, 0, {left, right, right, left});
}

void Brush::cut(const HudImage* image, const std::vector<Corner>& c, float light) const {
    if (!image || c.size() < 3) return;
    ImDrawList* l = art.list();
    const int n = int(c.size());
    l->PushTexture(ImTextureID(reinterpret_cast<intptr_t>(image->view.Get())));
    l->PrimReserve((n - 2) * 3, n);
    const unsigned first = l->_VtxCurrentIdx;
    for (int k = 2; k < n; k++)
        for (const int i : {0, k - 1, k}) l->PrimWriteIdx(ImDrawIdx(first + unsigned(i)));
    for (const Corner& k : c) l->PrimWriteVtx(at(k.at), k.uv, HudColor{light, light, light, k.alpha}.packed());
    l->PopTexture();
}

void Brush::diamond(ImVec2 m, float r, const HudColor& color, float thick) const {
    const std::vector<ImVec2> p{{m.x, m.y - r}, {m.x + r, m.y}, {m.x, m.y + r}, {m.x - r, m.y}};
    if (thick > 0) line(p, color, thick, true);
    else fill(p, color);
}

void Brush::glass(ImVec2 from, ImVec2 size, const HudColor& tint) const {
    art.blur(from, size, 3.2f);
    art.rect(from, size, tint);
}

// The letters of the logo, on a board of 1387 x 194.
void Brush::wordmark(ImVec2 from, float wide, const HudColor& color) const {
    const float k = wide / 1387;
    const auto piece = [&](std::vector<ImVec2> p) {
        for (ImVec2& v : p) v = {from.x + v.x * k, from.y + v.y * k};
        fill(p, color);
    };
    piece({{0, 0}, {36, 0}, {36, 134}, {147, 0}, {192, 0}, {40, 194}, {0, 194}});              // V
    piece({{90, 194}, {240, 0}, {279, 0}, {134, 194}});                                        // A
    piece({{240, 0}, {279, 0}, {279, 194}, {243, 194}, {243, 20}});
    piece({{205, 97}, {244, 146}, {244, 194}, {226, 194}, {178, 134}});
    piece({{319, 0}, {355, 0}, {355, 158}, {449, 158}, {424, 194}, {319, 194}});               // L
    ring({from.x + 542 * k, from.y + 97 * k}, 83.5f * k, color, 37 * k);                       // O
    piece({{672, 0}, {828, 0}, {828, 12}, {790, 60}, {782, 34}, {708, 34}, {708, 194}, {672, 194}});  // R
    piece({{828, 12}, {762, 96}, {846, 194}, {799, 194}, {716, 97}, {770, 30}});
    piece({{867, 0}, {907, 0}, {1056, 194}, {1012, 194}, {903, 52}, {903, 194}, {867, 194}});  // A
    piece({{940, 97}, {968, 134}, {921, 194}, {902, 194}, {902, 146}});
    piece({{1024, 0}, {1062, 0}, {1169, 133}, {1169, 0}, {1205, 0}, {1205, 194}, {1174, 194}, {1060, 53}, {1060, 134}, {1024, 90}});  // N
    piece({{1232, 0}, {1360, 0}, {1387, 34}, {1323, 34}, {1323, 194}, {1287, 194}, {1287, 34}, {1232, 34}});  // T
}
