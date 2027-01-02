#include "game/settings/settings.h"
#include "engine/core/safe_file.h"
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <sstream>

// start of the key lines: key.jump=32 0
static const std::string kKeyPrefix = "key.";

template <class F> static void fields(Settings& a, F f) {
    // The values of the game (movement, view, weapons, bots) are not listed here: neither the menu nor the file can change them.
    f("sens", a.sens, 0.001f, 10.f);
    f("ads_sens", a.adsSens, 0.01f, 10.f);
    f("scope_sens", a.scopeSens, 0.01f, 10.f);
    f("toggle_crouch", a.toggleCrouch, 0.f, 1.f);
    f("toggle_walk", a.toggleWalk, 0.f, 1.f);
    f("show_crosshair", a.showCrosshair, 0.f, 1.f);
    f("current_crosshair", a.currentCrosshair, 0.f, 99.f);
    f("game_fps", a.gameFps, 0.f, 500.f);
    f("menu_fps", a.menuFps, 0.f, 500.f);
    f("resolution_width", a.resolutionWidth, 0.f, 16384.f);
    f("resolution_height", a.resolutionHeight, 0.f, 16384.f);
    f("true_stretch", a.trueStretch, 0.f, 1.f);
    f("letterbox", a.letterbox, 0.f, 1.f);
    f("render_scale", a.renderScale, 50.f, 200.f);
    f("away_fps", a.awayFps, 0.f, 500.f);
    f("battery_fps", a.batteryFps, 0.f, 500.f);
    f("vsync", a.vsync, 0.f, 1.f);
    f("antialias", a.antialias, 0.f, 1.f);
    f("anisotropic", a.anisotropic, 1.f, 16.f);
    f("textures", a.textures, 0.f, 2.f);
    f("detail", a.detail, 0.f, 2.f);
    f("clarity", a.clarity, 0.f, 1.f);
    f("sharpening", a.sharpening, 0.f, 1.f);
    f("vignette", a.vignette, 0.f, 1.f);
    f("bloom", a.bloom, 0.f, 1.f);
    f("corpses", a.corpses, 0.f, 1.f);
    f("stat_fps", a.statFps, 0.f, 3.f);
    f("stat_low", a.statLow, 0.f, 3.f);
    f("stat_game", a.statGame, 0.f, 3.f);
    f("stat_render", a.statRender, 0.f, 3.f);
    f("stat_gpu", a.statGpu, 0.f, 3.f);
    f("stat_memory", a.statMemory, 0.f, 3.f);
    f("stat_speed", a.statSpeed, 0.f, 3.f);
    f("stat_error", a.statError, 0.f, 3.f);
    f("minimap_fixed", a.minimapFixed, 0.f, 1.f);
    f("minimap_centered", a.minimapCentered, 0.f, 1.f);
    f("minimap_zoom", a.minimapZoom, .8f, 2.f);
    f("minimap_sight", a.minimapSight, 0.f, 1.f);
    f("toggle_aim", a.toggleAim, 0.f, 1.f);
    f("toggle_scope", a.toggleScope, 0.f, 1.f);
    f("loop_kills", a.loopKills, 0.f, 1.f);
    f("endless_abilities", a.endlessAbilities, 0.f, 1.f);
    f("left_handed", a.leftHanded, 0.f, 1.f);
    f("auto_equip", a.autoEquip, 0.f, 1.f);
    f("volume", a.volume, 0.f, 1.f);
    f("effects_volume", a.effectsVolume, 0.f, 1.f);
    f("voices_volume", a.voicesVolume, 0.f, 1.f);
    f("mono", a.mono, 0.f, 1.f);
    f("surround", a.surround, 0.f, 1.f);
    f("menu_music", a.menuMusic, 0.f, 1.f);
    f("mute_music_away", a.muteAway, 0.f, 1.f);
    f("narration", a.narration, 0.f, 1.f);
    f("music_volume", a.musicVolume, 0.f, 1.f);
    f("music_offset_ms", a.musicOffset, -300.f, 300.f);
    f("hit_volume", a.hitVolume, 0.f, 1.f);
    f("hit_sound", a.hitSound, 0.f, 99.f);
    f("music_video", a.musicVideo, 0.f, 1.f);
    f("editor_video", a.editorVideo, 0.f, 1.f);
    f("editor_snap", a.editorSnap, 0.f, 1.f);
    f("music_banner", a.musicBanner, 0.f, 1.f);
    f("blood", a.blood, 0.f, 1.f);
    f("tracers", a.tracers, 0.f, 1.f);
    f("language", a.language, 0.f, 1.f);
    f("show_hud", a.showHud, 0.f, 1.f);
    f("show_chat", a.showChat, 0.f, 1.f);
    f("show_info", a.showInfo, 0.f, 1.f);
    f("finishers", a.finishers, 0.f, 1.f);
    f("lobby_video", a.lobbyVideo, 0.f, 1.f);
    f("minimap", a.minimap, 0.f, 1.f);
    f("minimap_size", a.minimapSize, .5f, 1.5f);
    f("bots_weapon", a.botsGun, -1.f, 19.f);
    f("bots_rank", a.botsRank, 0.f, 8.f);
    f("deathmatch_bots", a.deathmatchBots, 1.f, 13.f);
    f("drill_ammo", a.drillAmmo, 0.f, 2.f);
    f("drill_still", a.drillStill, 0.f, 1.f);
    f("drill_heads", a.drillHeads, 0.f, 1.f);
    f("drill_heals", a.drillHeals, 0.f, 2.f);
    f("bots_armor", a.botsArmor, 0.f, 1.f);
    f("bots_hitboxes", a.botsHitboxes, 0.f, 1.f);
    f("kill_banner", a.killBanner, 0.f, 1.f);
    f("skull", a.skull, 0.f, 1.f);
    f("outline", a.outline, 0.f, 1.f);
    f("outline_color", a.outlineColor, 0.f, 2.f);
    f("bots_shoot", a.botsShoot, 0.f, 1.f);
}

bool loadSettings(Settings& a, const std::string& file) {
    std::error_code e;
    std::ifstream in(file);
    if (!in || !std::filesystem::is_regular_file(file, e)) return false;
    std::string line;
    std::vector<Crosshair> crosshairs;
    std::array<bool, kActionCount> read{};
    while (std::getline(in, line)) {
        const auto p = line.find('=');
        if (p == std::string::npos) continue;
        const std::string name = line.substr(0, p);
        if (name == "crosshair") {
            std::string v = line.substr(p + 1);
            const auto t = v.find('\t');
            Crosshair c;
            std::string e;
            if (t != v.npos && crosshairs.size() < kMaxCrosshairs && parseCode(v.substr(t + 1), c, e)) {
                c.name = v.substr(0, t);
                crosshairs.push_back(std::move(c));
            }
            continue;
        }
        if (name.starts_with(kKeyPrefix)) {
            std::istringstream ts(line.substr(p + 1));
            int k0 = 0, k1 = 0;
            if (ts >> k0 >> k1)
                for (size_t i = 0; i < kActionCount; i++)
                    if (name.substr(kKeyPrefix.size()) == kActionInfos[i].lookupKey) {
                        read[i] = true;
                        a.keys.t[i] = {k0 > 0 && k0 < kKeyCount ? k0 : 0, k1 > 0 && k1 < kKeyCount ? k1 : 0};
                    }
            continue;
        }
        std::istringstream ss(line.substr(p + 1));
        float v;
        if (!(ss >> v) || !std::isfinite(v)) continue;
        fields(a, [&](const char* n, float& target, float lo, float hi) { if (name == n) target = std::clamp(v, lo, hi); });
    }
    // an action newer than the file does not take a key that already does something
    for (size_t i = 0; i < kActionCount; i++)
        for (size_t o = 0; o < kActionCount && !read[i]; o++)
            for (int k : a.keys.t[o])
                if (read[o] && k && k == a.keys.t[i][0]) a.keys.t[i][0] = 0;
    if (in.bad()) return false;
    if (!crosshairs.empty()) a.crosshairs = std::move(crosshairs);
    a.currentCrosshair = std::floor(std::min(a.currentCrosshair, float(a.crosshairs.size() - 1)));
    return true;
}

std::string textOf(const Settings& a) {
    std::ostringstream out;
    Settings copy = a;
    fields(copy, [&](const char* n, float& v, float, float) { out << n << '=' << v << '\n'; });
    for (size_t i = 0; i < kActionCount; i++)
        out << kKeyPrefix << kActionInfos[i].lookupKey << '=' << a.keys.t[i][0] << ' ' << a.keys.t[i][1] << '\n';
    for (const Crosshair& c : a.crosshairs) out << "crosshair=" << c.name << '\t' << writeCode(c) << '\n';
    return out.str();
}

void SettingsFile::open(Settings& a, std::string file) {
    file_ = std::move(file);
    std::error_code e;
    // one that is there and does not open is of somebody who set it up: another program has it, or it has no permission
    ours_ = loadSettings(a, file_) || !std::filesystem::exists(file_, e);
    written_ = textOf(a);
}

bool SettingsFile::keep(const Settings& a) {
    if (file_.empty() || !ours_) return ours_;
    std::string now = textOf(a);
    std::error_code e;
    if (now == written_ && std::filesystem::exists(file_, e)) return true;
    const std::string fresh = file_ + ".tmp";
    {
        std::ofstream out(fresh, std::ios::trunc);
        out << now;
        out.close();
        if (!out) return false;
    }
    if (!settleFile(fresh, file_)) return false;
    written_ = std::move(now);
    return true;
}
