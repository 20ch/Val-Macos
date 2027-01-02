// What goes on when the player leaves one place for another: the window, the video card, the interface the reading of all the skins and the updates.
// Everything else belongs to App, which is born and ends with each place.
#pragma once
#include "app/game_hud/hud_art.h"
#include "app/menu/client/client.h"
#include "app/menu/client/menu_music.h"
#include "app/refresher.h"
#include "engine/audio/sound.h"
#include "engine/render/renderer.h"
#include "game/weapons/skins.h"
#include "update/updater.h"
#include <filesystem>
#include <future>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

// What can hang from a weapon, as the Collection shows it. Names are the ones of the files.
struct BuddyList {
    std::map<std::string, HudImage> pictures;
    std::vector<std::pair<std::string, std::string>> titles;  // name and title, in the order of the titles
    const HudImage* picture(const std::string& name) const;
    const std::string& title(const std::string& name) const;
};

// in the place of a drill, in Next and in VAL_DRILL
inline constexpr const char *kDeathmatch = "deathmatch", *kSpikeMatch = "spike", *kSkirmish = "skirmish";

struct Program {
    HWND window = nullptr;
    Renderer renderer;
    std::shared_ptr<const HudPack> hud;  // the drawings of the interface
    std::unique_ptr<GameReader> extractor;
    std::unique_ptr<Refresher> refresher;
    std::unique_ptr<update::Updater> updater;  // null: not installed, as in the folder of the project
    std::string notOpened;  // a new version that the launcher had to take back
    bool restarted = false, pressed = false, begun = false;  // for the update; pressed: by a test; begun: on the Mac, it downloads by itself
    Progress extraction;
    int extracting = -1;  // -1 nothing, 0 reading, 1 finished, 2 failed

    struct Next {
        std::wstring map;  // the name of its file, without the extension
        std::filesystem::path drill;  // one made in the editor, to play as soon as the map opens; or kDeathmatch
    };
    std::wstring map;  // the one chosen in the main menu
    bool defense = false;  // and the side of its drills
    // The sounds of the menus: the click that opens a place is heard to its end while the place opens.
    std::vector<SoundEvent> menuSounds;
    Sound menuSound;
    std::unique_ptr<MenuMusic> music;
    BuddyList buddies;
    std::future<BuddyList> buddyPictures;
    std::unique_ptr<Client> client;  // the main menu: who plays, the party and the match being looked for
    std::optional<Next> next;  // where to go after this place; none: the program ends
};
