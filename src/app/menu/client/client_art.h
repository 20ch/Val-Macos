// What the main menu shows as the one of the game does: pictures, words and sounds read from Client.hud (format in tools/extractor/Hud/Client.cs), and
// the brushes its screens share. Places and sizes are in units of a screen of 1080 lines, measured on the game at 1920 x 1080.
#pragma once
#include "app/menu/menu_kit.h"
#include <filesystem>
#include <map>
#include <string>
#include <vector>

HudColor hex(unsigned rgb, float alpha = 1);  // as it is written in the web

class ClientArt {
public:
    static constexpr const char* kVersion = "TRC3";
    bool read(ID3D11Device* d, const std::filesystem::path& file, std::string& error);
    bool ready() const { return !images_.empty(); }
    const HudImage* find(const std::string& name) const;
    const std::string& text(const std::string& name) const;  // empty: there is none
    std::vector<std::string> names(const std::string& start) const;  // of the texts that start so and have nothing else after, in order
    enum Sounds { Intro, StartPressed, StartHover, Cancelled, MatchFound, PartyOpens, SlotAppears, ResultOpens, Mvp, HomeVideo, SprayCan, kSounds };
    std::vector<SoundEvent> sounds;

private:
    std::map<std::string, HudImage> images_;
    std::map<std::string, std::string> texts_;
};

// One frame of the menu, with what every screen draws with.
struct Brush {
    MenuKit& kit;
    HudArt& art;
    const ClientArt& client;

    enum Align { Left, Middle, Right };
    ImVec2 at(ImVec2 p) const { return {p.x * art.unit(), p.y * art.unit()}; }
    // y: the middle of the letters. Returns how wide it is
    float label(HudArt::Face face, float points, ImVec2 place, const std::string& text, const HudColor& color, Align align = Left, float spacing = 0) const;
    void line(const std::vector<ImVec2>& points, const HudColor& color, float thick = 1, bool closed = false) const;
    void fill(const std::vector<ImVec2>& points, const HudColor& color) const;  // any shape without holes
    void disc(ImVec2 middle, float radius, const HudColor& color) const;
    // A light that fades towards its edge. tall: of how much of its width; hard: the part in the middle that is full
    void glow(ImVec2 middle, float radius, const HudColor& color, float tall = 1, float hard = 0) const;
    void ray(ImVec2 from, ImVec2 to, float thick, const HudColor& color) const;  // thin and clear at both ends
    void ring(ImVec2 middle, float radius, const HudColor& color, float thick, float from = 0, float part = 1) const;  // from the top, clockwise
    void shade(ImVec2 from, ImVec2 size, const HudColor& top, const HudColor& bottom) const;
    void across(ImVec2 from, ImVec2 size, const HudColor& left, const HudColor& right) const;
    void picture(const std::string& name, ImVec2 from, ImVec2 size, const HudColor& tint = {}) const { art.image(client.find(name), from, size, tint); }
    // A piece of a picture with any convex shape. middle, uv: of each corner; alpha: how much of it is seen there
    struct Corner { ImVec2 at, uv; float alpha = 1; };
    void cut(const HudImage* image, const std::vector<Corner>& corners, float light = 1) const;
    void diamond(ImVec2 middle, float radius, const HudColor& color, float thick = 0) const;  // thick 0: filled
    void glass(ImVec2 from, ImVec2 size, const HudColor& tint) const;  // out of focus behind it
    void wordmark(ImVec2 from, float wide, const HudColor& color) const;
};
