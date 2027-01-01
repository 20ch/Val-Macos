// The crosshair, with every option of the game: the preview, the profiles and the lines.
#include "app/app.h"
#include "app/crosshair_view.h"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace {
    void colorRows(MenuKit& kit, const char* name, int& color, unsigned& rgba, bool& own) {
        static const std::vector<std::string> kNames{"White", "Green", "Yellow Green", "Green Yellow", "Yellow", "Cyan", "Pink", "Red", "Custom"};
        std::vector<unsigned> samples(std::begin(kCrosshairColors), std::end(kCrosshairColors));
        samples.push_back(rgba >> 8);
        int q = own ? 8 : std::clamp(color, 0, 8);
        if (kit.dropdown(name, q, kNames, nullptr, samples)) {
            color = q;
            own = q == 8;
        }
        if (q != 8) return;
        kit.inside(true);
        kit.color("Custom Color", rgba);
        kit.inside(false);
    }

    void whole(MenuKit& kit, const char* name, float& v, int least, int most) { kit.slider(name, v, float(least), float(most), 0); }
    void real(MenuKit& kit, const char* name, float& v, float most) { kit.slider(name, v, 0, most, 3); }

    // Inner or outer lines.
    void lineRows(MenuKit& kit, const std::string& which, CrosshairLines& l, int longest, int farthest) {
        const auto name = [&](const char* what) { return which + what; };
        std::string title = which + " Lines";
        for (char& c : title) c = char(std::toupper(static_cast<unsigned char>(c)));
        kit.section(title.c_str());
        ImGui::PushID(which.c_str());
        kit.onOff(("Show " + which + " Lines").c_str(), l.shows);
        if (l.shows) {
            real(kit, name(" Line Opacity").c_str(), l.opacity, 1);
            whole(kit, name(" Line Length").c_str(), l.length, 0, longest);
            if (kit.onOff("Independent Vertical Length", l.separate)) l.vertical = l.length;
            kit.inside(true);
            if (l.separate) whole(kit, name(" Line Length (Vertical)").c_str(), l.vertical, 0, 20);
            else l.vertical = l.length;
            kit.inside(false);
            whole(kit, name(" Line Thickness").c_str(), l.thickness, 0, 10);
            whole(kit, name(" Line Offset").c_str(), l.offset, 0, farthest);
            kit.onOff("Movement Error", l.movement);
            kit.inside(true);
            if (l.movement) real(kit, "Movement Error Multiplier", l.movementScale, 3);
            kit.inside(false);
            kit.onOff("Firing Error", l.shot);
            kit.inside(true);
            if (l.shot) real(kit, "Firing Error Multiplier", l.firingScale, 3);
            kit.inside(false);
        }
        ImGui::PopID();
    }

    // One of the two screens of the crosshair: normal or aiming.
    void layerRows(MenuKit& kit, CrosshairLayer& m) {
        kit.section("CROSSHAIR");
        colorRows(kit, "Crosshair Color", m.color, m.rgba, m.customColor);
        kit.onOff("Outlines", m.outline);
        if (m.outline) {
            kit.inside(true);
            real(kit, "Outline Opacity", m.outlineOpacity, 1);
            kit.slider("Outline Thickness", m.outlineThickness, 1, 6, 0);
            kit.inside(false);
        }
        kit.onOff("Center Dot", m.point);
        if (m.point) {
            kit.inside(true);
            real(kit, "Center Dot Opacity", m.dotOpacity, 1);
            kit.slider("Center Dot Thickness", m.dotThickness, 1, 6, 0);
            kit.inside(false);
        }
        kit.onOff("Override Firing Error Offset With Crosshair Offset", m.noMinError);
        lineRows(kit, "Inner", m.inside, 20, 20);
        lineRows(kit, "Outer", m.outside, 10, 40);
    }

    constexpr float kPreviewTall = 150, kListTop = 414;
}

void App::crosshairPage() {
    kit.narrow(true);
    Crosshair& before = settings.crosshairs[size_t(settings.currentCrosshair)];
    std::vector<const char*> tabs{"GENERAL", "PRIMARY"};
    if (before.advanced) tabs.insert(tabs.end(), {"AIM DOWN SIGHTS", "SNIPER SCOPE"});
    int& tab = subpage[CrosshairPage];
    tab = std::min(tab, int(tabs.size()) - 1);
    crosshairProfiles();
    // the buttons above may have changed the profile in use
    Crosshair& c = settings.crosshairs[size_t(settings.currentCrosshair)];
    crosshairPreview(c);
    kit.subtabs(tabs, tab);
    kit.beginList("crosshair", kListTop);
    switch (tab) {
        case 0: {
            Crosshair& now = c;
            kit.section("CUSTOMIZATION");
            kit.onOff("Use Advanced Options", now.advanced);
            if (now.advanced) {
                kit.onOff("Override All Primary Crosshairs With My Primary Crosshair", now.primaryForAll);
                if (bool copies = now.primaryWhenAiming; kit.onOff("Copy Primary Crosshair for Aim Down Sights", copies)) {
                    now.primaryWhenAiming = copies;
                    if (!copies && now.sight.color == 0) now.sight = now.primary;
                }
            }
            kit.section("OTHER");
            kit.onOff("Show Spectated Player's Crosshair", now.spectated);
            kit.onOff("Fade Crosshair With Firing Error", now.fadeOnShot);
            bool off = settings.showCrosshair <= 0;
            if (kit.onOff("Disable Crosshair", off)) settings.showCrosshair = off ? 0.f : 1.f;
            break;
        }
        case 1:
            layerRows(kit, c.primary);
            break;
        case 2:
            if (c.primaryWhenAiming) kit.note("It copies the primary crosshair. Turn off \"Copy Primary Crosshair for Aim Down Sights\", in General, to have another one here.");
            else layerRows(kit, c.sight);
            break;
        default: {
            ScopeCrosshair& l = c.scope;
            kit.section("CENTER DOT");
            kit.onOff("Center Dot", l.point);
            if (!l.point) break;
            colorRows(kit, "Center Dot Color", l.color, l.rgba, l.customColor);
            real(kit, "Center Dot Opacity", l.opacity, 1);
            real(kit, "Center Dot Thickness", l.size, 4);
        }
    }
    kit.endList();
}

// On the wall of the game: the one of the tab that is open; in the first one, those that are not the same.
void App::crosshairPreview(const Crosshair& c) {
    const float left = kit.listLeft(), whole = 970, y = 180, screen = ImGui::GetIO().DisplaySize.y, unit = kit.art.unit();
    static constexpr const char* kNames[3]{"PRIMARY", "AIM DOWN SIGHTS", "SNIPER SCOPE"};
    const int tab = subpage[CrosshairPage];
    std::vector<int> shown{0};
    if (tab > 0) shown = {tab - 1};
    else if (c.advanced) shown = {0, 1, 2};
    ImDrawList* l = ImGui::GetWindowDrawList();
    if (const HudImage* wall = kit.picture ? kit.picture("crosshair_wall") : nullptr) {
        l->PushClipRect({left * unit, y * unit}, {(left + whole) * unit, (y + kPreviewTall) * unit}, true);
        kit.art.image(wall, {left, y - 335}, {whole, whole / 2});
        l->PopClipRect();
    }
    else kit.art.rect({left, y}, {whole, kPreviewTall}, {.2f, .17f, .13f});
    const float each = whole / float(shown.size());
    for (size_t k = 0; k < shown.size(); k++) {
        const ImVec2 at{left + float(k) * each, y}, middle{std::floor((at.x + each / 2) * unit), std::floor((at.y + kPreviewTall / 2) * unit)};
        l->PushClipRect({at.x * unit, at.y * unit}, {(at.x + each) * unit, (at.y + kPreviewTall) * unit}, true);
        const float least = 3.3f * unit;
        const int which = shown[k];
        if (which < 2) drawCrosshair(l, c.layerFor(which == 1), middle, least, 0, least, 1, false);
        else if (c.scope.point) drawScopeDot(l, c.scope, middle, screen);
        l->PopClipRect();
        const float wide = kit.art.measure(HudArt::Medium, 12, kNames[which]).x;
        kit.art.rect({at.x + each / 2 - wide / 2 - 4.5f, y + 22}, {wide + 9, 28}, hex(0x36312B, .8f));
        kit.middle(HudArt::Medium, 12, {at.x + each / 2, y + 36}, kNames[which], {1, 1, 1});
        if (k) kit.art.rect({at.x, y}, {1, kPreviewTall}, {0, 0, 0, .4f});
    }
}

// Under it: the profile in use and what is done with it as a whole.
void App::crosshairProfiles() {
    Crosshair& now = settings.crosshairs[size_t(settings.currentCrosshair)];
    const bool fits = settings.crosshairs.size() < kMaxCrosshairs;
    const auto add = [&](Crosshair fresh) {
        settings.crosshairs.push_back(std::move(fresh));
        settings.currentCrosshair = float(settings.crosshairs.size() - 1);
    };
    const float left = kit.listLeft(), y = 330;
    HudArt& art = kit.art;
    art.rect({left, y}, {970, 52}, hex(0x26323C, .95f));
    art.rect({left + 503, y}, {467, 52}, MenuKit::cream(.05f));
    const auto key = [&](const char* name, const char* icon, float x, const char* hint, bool on, bool red = false) {
        ImGui::BeginDisabled(!on);
        const bool pressed = kit.zone(name, {left + x, y + 6}, {42, 41});
        ImGui::EndDisabled();
        const float w = on ? kit.warm() : 0;
        art.rect({left + x, y + 6}, {42, 41}, on ? MenuKit::cream(.15f + .12f * w) : HudColor{0, 0, 0, .15f});
        if (kit.picture) art.image(kit.picture(icon), {left + x + 9, y + 14.5f}, {24, 24}, red ? hex(0xF0919B, on ? 1.f : .3f) : MenuKit::cream(on ? 1.f : .3f));
        if (on) kit.tip(hint);
        return pressed;
    };
    art.text(HudArt::Medium, 10.5f, {left + 12, y + 17}, "Crosshair Profile", MenuKit::cream());
    const bool deletes = key("delete", "icon:trash", 219, "Delete this profile", settings.crosshairs.size() > 1, true);
    art.rect({left + 270.5f, y + 10}, {1.2f, 32}, MenuKit::cream());
    if (key("export", "icon:upload", 282, "Copy the code of this profile", true)) {
        ImGui::SetClipboardText(writeCode(now).c_str());
        crosshairNotice = "Profile code copied to the clipboard.";
    }
    const bool imports = key("import", "icon:download", 333, "Import a profile code from the clipboard", fits), copies = key("duplicate", "icon:duplicate", 385, "Duplicate this profile", fits);
    static bool renames = false;
    static char typed[48];
    if (key("rename", "icon:edit", 437, "Rename this profile", true)) {
        renames = !renames;
        std::snprintf(typed, sizeof typed, "%s", now.name.c_str());
    }
    if (renames) {
        if (kit.typing(typed, sizeof typed, "Name", {left + 512, y + 8}, {400, 36}, 11.5f, false)) {
            now.name = typed;
            std::erase_if(now.name, [](char q) { return q == '\t' || q == '\n' || q == '\r'; });
        }
        if (kit.button("OK", {left + 918, y + 8}, {44, 36}) || ImGui::IsKeyPressed(ImGuiKey_Enter)) renames = false;
    } else {
        std::vector<std::string> names;
        for (const Crosshair& q : settings.crosshairs) names.push_back(q.name);
        int which = int(settings.currentCrosshair);
        if (kit.choice("profile", {left + 503, y}, {467, 52}, which, names)) settings.currentCrosshair = float(which), crosshairNotice.clear();
    }
    if (!crosshairNotice.empty()) art.text(HudArt::Regular, 9.5f, {left + 8, y + 59}, crosshairNotice, MenuKit::green());

    if (copies) {
        Crosshair copy = now;
        copy.name += " (Copy)";
        return add(std::move(copy));
    }
    if (imports) {
        const char* copied = ImGui::GetClipboardText();
        Crosshair fresh;
        fresh.name = "Imported Profile " + std::to_string(settings.crosshairs.size());
        if (!copied || !*copied) crosshairNotice = "Copy a profile code first: it is taken from the clipboard.";
        else if (parseCode(copied, fresh, crosshairNotice)) {
            crosshairNotice = "Profile imported.";
            return add(std::move(fresh));
        }
    }
    if (kit.bottom("RESET TAB TO DEFAULT", -1)) kit.ask("reset crosshair");
    if (deletes) kit.ask("delete crosshair");
    if (kit.confirm("reset crosshair", "RESET PROFILE", "\"" + now.name + "\" goes back to the default crosshair.", "RESET")) {
        const std::string title = now.name;
        now = Crosshair{};
        now.name = title;
    }
    if (kit.confirm("delete crosshair", "DELETE PROFILE", "Delete \"" + now.name + "\"?", "DELETE")) {
        settings.crosshairs.erase(settings.crosshairs.begin() + ptrdiff_t(settings.currentCrosshair));
        settings.currentCrosshair = std::min(settings.currentCrosshair, float(settings.crosshairs.size() - 1));
    }
}
