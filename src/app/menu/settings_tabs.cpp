// The settings: general, controls, video and audio. The crosshair has a file of its own.
#include "app/app.h"
#include <algorithm>
#include <cmath>

void App::generalPage() {
    kit.narrow(true);
    kit.beginList("general", MenuKit::kTop);
    kit.section("ACCESSIBILITY");
    kit.pair("Text Language", settings.language, "English", "Français");
    kit.onOff("Show Enemy Highlight", settings.outline);
    kit.inside(true);
    kit.enabled(settings.outline > 0);
    int color = int(settings.outlineColor);
    // in the order of BotHighlight
    if (kit.dropdown("Enemy Highlight Color", color, {"Red (Default)", "Purple (Tritanopia)", "Yellow (Deuteranopia)"})) settings.outlineColor = float(color);
    kit.enabled(true);
    kit.inside(false);

    kit.section("MOUSE");
    kit.slider("Sensitivity: Aim", settings.sens, .01f, 3, 3, "The same number as in VALORANT. Click the box to write it.");
    kit.slider("Scoped Sensitivity Multiplier", settings.scopeSens, .1f, 3, 3);
    kit.slider("ADS Sensitivity Multiplier", settings.adsSens, .1f, 3, 3);

    kit.section("MAP");
    kit.onOff("Show Minimap", settings.minimap, "Off: no map in the corner of the screen.");
    kit.inside(true);
    kit.enabled(settings.minimap > 0);
    kit.pair("Rotate", settings.minimapFixed, "Based on Side", "Always the Same", "Based on side: where you start is always at the bottom.");
    kit.onOff("Keep Player Centered", settings.minimapCentered);
    kit.slider("Minimap Size", settings.minimapSize, .5f, 1.5f, 2);
    kit.slider("Minimap Zoom", settings.minimapZoom, .8f, 2.f, 2);
    kit.onOff("Minimap Vision Cones", settings.minimapSight);
    kit.enabled(true);
    kit.inside(false);

    kit.section("OTHER");
    kit.pair("First Person Handedness", settings.leftHanded, "Right", "Left", "The hand that holds the weapons, the knife and the abilities.");

    kit.section("INTERFACE");
    kit.onOff("Animated Lobby", settings.lobbyVideo, "Off: the lobby stays night blue, and uses less of the Mac.");
    kit.onOff("Show HUD", settings.showHud, "Off: only the crosshair and the kill banner stay.");
    const auto& chatKey = settings.keys.t[ActChat];
    kit.onOff("Show Chat", settings.showChat, ("Off: no message comes up. " + keyName(chatKey[chatKey[0] ? 0 : 1]) + " still opens it.").c_str());
    kit.onOff("Show Kill Banner", settings.killBanner, "Off: no kill sound either.");
    kit.onOff("Show Finishers", settings.finishers, "With the last kill of a round, when the skin has one.");
    kit.inside(true);
    kit.enabled(settings.killBanner > 0);
    if (kit.onOff("Show Skull in the Default Banner", settings.skull)) banner.skull(settings.skull > 0);
    kit.enabled(true);
    kit.inside(false);

    kit.endList();
}

void App::keyRow(Action a) {
    auto& slots = settings.keys.t[size_t(a)];
    const int box = kit.keys(kActionInfos[size_t(a)].name, keyName(slots[0]), keyName(slots[1]), ui.captureAction == a ? ui.captureSlot : -1);
    if (box < 0 || ui.captureAction >= 0 || ui.captureRest > 0) return;
    if (box >= 2) slots[size_t(box - 2)] = 0;
    else {
        ui.captureAction = a;
        ui.captureSlot = box;
        ui.captureBegins = true;
    }
}

void App::controlsPage() {
    struct Group { const char* section; std::vector<Action> keys; int tab; };
    static const std::vector<Group> kGroups{
        {"ABILITIES", {ActAbilityC, ActAbilityQ, ActAbilityE, ActUltimate}, 0}, {"MOVEMENT", {ActForward, ActBack, ActLeft, ActRight, ActWalk, ActJump, ActCrouch}, 0}, {"WORLD", {ActUse, ActSpike}, 0},
        {"EQUIP", {ActPrimary, ActSecondary, ActMelee, ActNextWeapon, ActPreviousWeapon, ActLastWeapon}, 1}, {"WEAPONS", {ActFire, ActAim, ActReload, ActInspect}, 1}, {"INTERFACE", {ActShop, ActScoreboard, ActChat, ActSpray, ActRestart}, 2}};
    kit.narrow(true);
    HudArt& art = kit.art;
    constexpr float kSide = 318;
    const float x = kit.listLeft() - 368;
    kit.button("CREATE NEW AGENT PROFILE", {x, 180}, {kSide, 52}, MenuKit::Look::Plain, false);
    static char wanted[32];
    kit.typing(wanted, sizeof wanted, "Search", {x, 237}, {kSide, 48}, 12, ui.captureAction < 0);
    art.rect({x, 300}, {kSide, 70}, MenuKit::cream(.14f));
    art.rect({x, 300}, {70, 70}, MenuKit::cream(.14f));
    kit.border({x, 300}, {kSide, 70}, MenuKit::cream(.3f));
    if (kit.picture) art.image(kit.picture("nav:agents"), {x + 8, 307}, {54, 54}, {1, 1, 1});
    art.text(HudArt::Medium, 9.5f, {x + 80, 317}, "AGENT PROFILE", MenuKit::cream(.5f));
    art.text(HudArt::Medium, 11, {x + 85, 334}, "DEFAULT", MenuKit::cream());
    art.rect({x - 7, 375}, {340, 1}, MenuKit::cream(.35f));
    kit.paragraph(HudArt::Regular, 9.5f, {x, 388}, kSide, "Click a box and press a key, a mouse button or the wheel. Esc cancels, and the right button clears it.", MenuKit::cream(.55f));
    if (kit.bottom("RESET TAB TO DEFAULT", -1)) kit.ask("reset keys");
    if (kit.confirm("reset keys", "RESET KEY BINDINGS", "Every key of the three pages goes back to the default.", "RESET")) settings.keys.standard();

    kit.subtabs({"ACTIONS", "EQUIPMENT", "INTERFACE"}, subpage[ControlsPage]);
    kit.beginList("controls", MenuKit::kUnderSubtabs);
    const ImGuiTextFilter filter(wanted);
    for (const auto& g : kGroups) {
        const bool finds = wanted[0];
        if (!finds && g.tab != subpage[ControlsPage]) continue;
        bool named = false;
        const auto shows = [&](const char* name) {
            if (finds && !filter.PassFilter(name)) return false;
            if (!std::exchange(named, true)) kit.section(g.section);
            return true;
        };
        for (const Action a : g.keys) {
            if (shows(kActionInfos[size_t(a)].name)) keyRow(a);
            if (a == ActWalk && shows("Toggle Walk")) kit.onOff("Toggle Walk", settings.toggleWalk);
            if (a == ActCrouch && shows("Toggle Crouch")) kit.onOff("Toggle Crouch", settings.toggleCrouch);
            if (a == ActAim && shows("Aim Down Sights")) kit.pair("Aim Down Sights", settings.toggleAim, "Hold", "Toggle");
            if (a == ActAim && shows("Sniper Rifle Aim")) kit.pair("Sniper Rifle Aim", settings.toggleScope, "Hold", "Toggle");
            if (a == ActLastWeapon && shows("Auto-Equip Prioritizes"))
                kit.pair("Auto-Equip Prioritizes", settings.autoEquip, "Most Recent", "Strongest", "Which weapon comes back after an ability or the spike.");
        }
    }
    kit.endList();
}

// The window always covers the monitor: what changes is the size of what is drawn, stretched to it.
void App::resolutionRow() {
    struct Shape { int w, h; const char* name; };
    static constexpr Shape kKnown[]{
        {2560, 1440, "16:9"}, {1920, 1080, "16:9"}, {1760, 990, "16:9"}, {1600, 900, "16:9"}, {1366, 768, "16:9"}, {1280, 720, "16:9"},
        {2560, 1600, "16:10"}, {1920, 1200, "16:10"}, {1728, 1080, "16:10"}, {1680, 1050, "16:10"}, {1440, 900, "16:10"}, {1280, 800, "16:10"},
        {1920, 1440, "4:3"}, {1600, 1200, "4:3"}, {1440, 1080, "4:3"}, {1400, 1050, "4:3"}, {1280, 960, "4:3"}, {1152, 864, "4:3"}, {1024, 768, "4:3"},
        {1350, 1080, "5:4"}, {1280, 1024, "5:4"}};
    const int w = int(renderer.windowWidth()), h = int(renderer.windowHeight());
    std::vector<Shape> all{{0, 0, "Monitor"}};
    for (const Shape& s : kKnown)
        if (s.w <= w && s.h <= h && (s.w != w || s.h != h)) all.push_back(s);
    std::vector<std::string> names;
    int current = 0;
    for (size_t k = 0; k < all.size(); k++) {
        names.push_back(std::to_string(k ? all[k].w : w) + " x " + std::to_string(k ? all[k].h : h) + " (" + all[k].name + ")");
        if (k && all[k].w == int(settings.resolutionWidth) && all[k].h == int(settings.resolutionHeight)) current = int(k);
    }
    if (!kit.dropdown("Resolution", current, names, "Always stretched to the whole monitor.")) return;
    settings.resolutionWidth = float(all[size_t(current)].w);
    settings.resolutionHeight = float(all[size_t(current)].h);
    // whoever takes 4:3 on a wide monitor wants the bots wide
    if (current && std::abs(float(all[size_t(current)].w * h - w * all[size_t(current)].h)) > .01f * float(w) * float(all[size_t(current)].h)) settings.trueStretch = 1;
}

// Any size at all, such as 1280 x 880 or 1080 x 1080.
void App::customResolution() {
    const int w = int(renderer.windowWidth()), h = int(renderer.windowHeight());
    int wide = int(renderer.screenWidth()), tall = int(renderer.screenHeight());
    const bool a = kit.slider("Custom Width", wide, std::min(640, w), w, "Drag it, or click the box and write it: 1280 x 880, 1568 x 1080, 1080 x 1080...");
    const bool b = kit.slider("Custom Height", tall, std::min(480, h), h);
    if (!a && !b) return;
    const bool whole = wide == w && tall == h;
    settings.resolutionWidth = whole ? 0 : float(wide);
    settings.resolutionHeight = whole ? 0 : float(tall);
}

void App::videoPage() {
    const auto fps = [&](const char* name, float& v, const char* hint = nullptr, const char* none = "Unlimited") {
        int n = int(v);
        if (kit.slider(name, n, 0, 500, hint, none)) v = n > 0 && n < 30 ? 30.f : float(n);
    };
    const auto chosen = [&](const char* name, float& v, const std::vector<std::string>& options, const char* hint = nullptr) {
        int k = std::clamp(int(v), 0, int(options.size()) - 1);
        if (kit.dropdown(name, k, options, hint)) v = float(k);
    };
    kit.narrow(true);
    kit.subtabs({"GENERAL", "GRAPHICS QUALITY", "STATS"}, subpage[VideoPage]);
    kit.beginList("video", MenuKit::kUnderSubtabs + 40);
    if (subpage[VideoPage] == 1) {
        int scale = int(settings.renderScale);
        if (kit.slider("Render Scale", scale, 50, 200, "Of the world only. Below 100: more FPS and less detail. Above it: smoother edges and fewer FPS.", nullptr, "%"))
            settings.renderScale = float(scale);
        chosen("Texture Quality", settings.textures, {"Low", "Medium", "High"}, "Of the map. Low: walls are plainer, and the bots stand out more.");
        chosen("Detail Quality", settings.detail, {"Low", "Medium", "High"}, "Below high, small things are not drawn from far.");
        kit.onOff("Vignette", settings.vignette, "The corners of the screen a little darker.");
        kit.onOff("VSync", settings.vsync, "No tearing, and more delay between the mouse and the screen. Off to play.");
        chosen("Anti-Aliasing", settings.antialias, {"None", "FXAA"}, "The jagged edges. For more than that, raise the Render Scale.");
        static constexpr int kTimes[]{1, 2, 4, 8, 16};
        int filter = int(std::find(std::begin(kTimes), std::end(kTimes), int(settings.anisotropic)) - std::begin(kTimes));
        if (filter >= 5) filter = 4;
        if (kit.dropdown("Anisotropic Filtering", filter, {"1x", "2x", "4x", "8x", "16x"}, "How clear the floor is far away.")) settings.anisotropic = float(kTimes[filter]);
        kit.onOff("Improve Clarity", settings.clarity, "More contrast in what is small.");
        kit.onOff("Experimental Sharpening", settings.sharpening);
        kit.onOff("Bloom", settings.bloom, "A halo around what shines.");
        kit.section("IN THE MATCH");
        kit.onOff("Show Blood", settings.blood, "Off: sparks.");
        kit.onOff("Show Corpses", settings.corpses, "Off: whoever dies goes away at once.");
        kit.onOff("Show Bullet Tracers", settings.tracers);
        return kit.endList();
    }
    if (subpage[VideoPage] == 2) {
        kit.onOff("Show Stats", settings.showInfo);
        kit.enabled(settings.showInfo > 0);
        const std::vector<std::string> how{"Hidden", "Text Only", "Graph Only", "Both"};
        chosen("Client FPS", settings.statFps, how);
        chosen("1% Low", settings.statLow, how, "How fast the slowest frames go: what one feels as stutter.");
        chosen("CPU (Game) Time", settings.statGame, how);
        chosen("CPU (Render) Time", settings.statRender, how);
        chosen("GPU Render Time", settings.statGpu, how);
        chosen("Used Physical Memory", settings.statMemory, how);
        chosen("Speed", settings.statSpeed, how);
        chosen("Shooting Error", settings.statError, how, "Movement (blue) and firing (yellow) error for each shot.");
        kit.enabled(true);
        return kit.endList();
    }
    resolutionRow();
    const bool changesShape = std::abs(renderer.screenWidth() * renderer.windowHeight() - renderer.windowWidth() * renderer.screenHeight())
        > .01f * renderer.windowWidth() * renderer.screenHeight();
    kit.inside(true);
    customResolution();
    kit.enabled(changesShape);
    kit.pair("Aspect Ratio Method", settings.letterbox, "Fill", "Letterbox", changesShape ? "Fill: stretched to the whole monitor. Letterbox: as it is, between two black bands."
        : "Choose a resolution with another shape, such as 4:3, to use it.");
    kit.enabled(changesShape && settings.letterbox <= 0);
    kit.onOff("True Stretched Resolution", settings.trueStretch, "On: the world and the bots are stretched too, wider and easier to hit, and less is seen at the sides. Off: only the interface is.");
    kit.enabled(true);
    kit.inside(false);
    fps("Max FPS Always", settings.gameFps);
    fps("Max FPS in Menus", settings.menuFps);
    fps("Max FPS in Background", settings.awayFps, "With another window in front.", "Same");
    fps("Max FPS on Battery", settings.batteryFps, nullptr, "Same");
    kit.endList();
}

void App::audioPage() {
    kit.narrow(true);
    kit.subtabs({"SOUNDS", "VOICE-OVER", "RHYTHM"}, subpage[AudioPage]);
    kit.beginList("audio", MenuKit::kUnderSubtabs + 40);
    if (subpage[AudioPage] == 0) {
        kit.volume("Main Volume", settings.volume);
        kit.volume("Sound Effects Volume", settings.effectsVolume);
        kit.volume("Voice-Over Volume", settings.voicesVolume);
        kit.pair("Speaker Configuration", settings.mono, "Stereo", "Mono");
        kit.onOff("Simulate Surround Sound", settings.surround, "For headphones: steps, shots and the rest come from around you, also from behind and above.");
        kit.volume("Menu And Lobby Music", settings.menuMusic);
        kit.onOff("Mute Music When Game Window Out Of Focus", settings.muteAway);
        if (!hasSound) kit.note(soundError);
        return kit.endList();
    }
    if (subpage[AudioPage] == 1) {
        kit.onOff("Announcer and Agent Voices", settings.narration);
        return kit.endList();
    }
    kit.volume("Music Volume", settings.musicVolume);
    kit.volume("Hit Volume", settings.hitVolume);
    if (kit.settled()) hitSound(Judgement::Perfect);
    std::vector<std::string> sounds;
    for (int k = 0; k < HitSounds::count(); k++) sounds.push_back(HitSounds::name(k));
    int which = int(settings.hitSound);
    if (kit.dropdown("Hit Sound", which, sounds)) {
        settings.hitSound = float(which);
        hitSound(Judgement::Perfect);
    }
    kit.slider("Timing Offset", settings.musicOffset, -300, 300, 0, "Raise it if your perfect shots count as late.", nullptr, " ms");
    kit.endList();
}
