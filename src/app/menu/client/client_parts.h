// Pieces the pages of the main menu share. They are in client_frame.cpp.
#pragma once
#include "app/menu/client/client_art.h"
#include <string>

inline constexpr const char* kNews = "1.09";  // the version the patch notes are of

std::string upper(std::string t);
std::string dotted(long n);          // 4,652
std::string clockOf(long seconds);   // 06:25:41, with the days before when there are

struct ActNow { int year; const char* act; int days; };  // days: to its end
ActNow actNow();

struct CardSeen {
    std::string card, name, title;
    int level = 1;
    bool ready = true;
    int rank = 0;  // 0: it is not shown
};
void drawCard(const Brush& b, const CardSeen& s, ImVec2 top, float k, float seen);  // top: the middle of its upper side
void drawLevel(const Brush& b, ImVec2 middle, int level, float k, float seen);  // the frame of a level and its number
void drawBurst(const Brush& b, ImVec2 middle, float wide, float age);           // the light a picture of a map comes in with
void drawCredits(const Brush& b, ImVec2 middle, float r, const HudColor& color);    // the sign of KC
void drawPoints(const Brush& b, ImVec2 middle, float r, const HudColor& color);     // and the one of VP
// Text that wraps, with its words in bold as the game marks them. at: the top; line: how far apart they are. Returns how tall it is
float drawWords(const Brush& b, ImVec2 at, float wide, const std::string& text, float points, float line, const HudColor& color);
void drawPanel(const Brush& b, ImVec2 at, ImVec2 size, const HudColor& fill, float line = .55f);
void drawHeading(const Brush& b, ImVec2 at, float wide, const char* name);
bool heroButton(const Brush& b, const char* id, ImVec2 at, ImVec2 size, const HudColor& fill, bool on = true);
