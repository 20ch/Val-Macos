// The menu over the match, which is also the main menu: the bar with its pages, and the page of the match itself. Each other page has
// a file of its own.
#include "app/app.h"
#include <algorithm>
#include <cctype>
#include <iterator>

void App::say(MenuKit::Cue cue) {
    if (test.on) cuesSaid += std::to_string(int(cue)) + ' ';
    if (const size_t k = size_t(cue - HudArt::MenuHover); cue >= HudArt::MenuHover && k < program.menuSounds.size()) program.menuSound.play(program.menuSounds[k]);
}

void App::menuSounds() {
    if (!program.menuSounds.empty()) program.menuSound.update({test.on ? test.volume : settings.volume, settings.effectsVolume, settings.voicesVolume, settings.mono > 0});
    if (!level.isMenu && ui.menuOpen != menuWasOpen) say(ui.menuOpen ? HudArt::PanelOpen : HudArt::PanelClose);
    const bool shops = ui.shopOpen && !ui.menuOpen;
    if (shops != shopWasOpen) say(shops ? HudArt::ShopOpen : HudArt::ShopClose);
    menuWasOpen = ui.menuOpen;
    shopWasOpen = shops;
}

// The one of the page; nothing in a match, with the end of one on the screen, or with another window over this one.
void App::menuMusic() {
    if (!program.music) program.music = std::make_unique<MenuMusic>(dataFolder);
    MenuMusic::Page wanted = MenuMusic::None;
    bool searches = false;
    if (level.isMenu && !level.isSelect && !program.next) {
        wanted = page == CollectionPage ? MenuMusic::Collection : MenuMusic::Home;
        if (hasClient()) {
            const Client& c = *program.client;
            if (page == MatchPage && c.screen == Client::Career) wanted = MenuMusic::Career;
            if (page == MatchPage && c.screen == Client::Store) wanted = MenuMusic::Store;
            if (page == MatchPage && c.screen == Client::Agents) wanted = MenuMusic::Agents;
            if (c.result || c.found >= 0) wanted = MenuMusic::None;
            searches = c.searches();
        }
    }
    const float volume = test.on ? std::max(test.volume, 1e-4f) : settings.volume * settings.menuMusic;
    program.music->update(wanted, searches, test.on || ui.focused || settings.muteAway <= 0 ? volume : 0);
}

void App::drawMenu() {
    struct Entry {
        const char* name;
        int page;
        void (App::*draw)();
    };
    static constexpr Entry kEntries[]{{"MATCH", MatchPage, &App::matchPage}, {"COLLECTION", CollectionPage, &App::collectionPage},
        {"GENERAL", GeneralPage, &App::generalPage}, {"CONTROLS", ControlsPage, &App::controlsPage}, {"CROSSHAIR", CrosshairPage, &App::crosshairPage},
        {"VIDEO", VideoPage, &App::videoPage}, {"AUDIO", AudioPage, &App::audioPage}};
    const bool playing = level.isMenu && page == MatchPage, client = level.isMenu && hasClient();
    kit.begin("menu", 0, 1920);  // the room is behind it; over a match, some of the match is still seen
    showcase.coverWanted = kMenuCover;
    showcase.room.aside = showcase.room.panels = showcase.room.platform = 0;
    std::vector<const char*> names;
    for (const Entry& e : kEntries) names.push_back(e.page == MatchPage && level.isMenu ? "PLAY" : e.name);
    if (client && playing) {
        kit.body("client");
        level.isSelect ? clientSelect() : drawClient();
        return kit.end();
    }
    if (client && page >= GeneralPage) {
        kit.art.cover(program.client->art.find("menu"), {0, 0}, {kit.width(), kit.height()}, {1.6f, 1.6f, 1.6f});
    }
    const bool over = page == CollectionPage && program.client && program.client->picks();
    if (over) ImGui::BeginDisabled();
    if (client && page != CollectionPage) {
        // the settings, by themselves
        names.erase(names.begin(), names.begin() + GeneralPage);
        int tab = page - GeneralPage;
        if (kit.tabs(names, tab)) ui.captureAction = -1;
        page = tab + GeneralPage;
    } else if (!client && kit.tabs(names, page)) ui.captureAction = -1;
    std::string where = "BACK";  // in the Collection, it says what is open
    if (page == CollectionPage) where = shelf.agents ? "AGENT" : shelf.weapon.empty() ? "COLLECTION" : shelf.weapon == kKnife ? "MELEE" : shelf.weapon;
    for (char& c : where) c = char(std::toupper(static_cast<unsigned char>(c)));
    const bool inside = page == CollectionPage && (!shelf.weapon.empty() || shelf.agents);
    if (!playing && !(client && page == CollectionPage && !inside) && kit.back(client && page >= GeneralPage ? "SETTINGS" : where.c_str(), client && page == CollectionPage ? 68.f : 17.5f)) {
        if (inside) {
            shelf.weapon.clear();
            shelf.agents = false;
        } else if (level.isMenu) page = MatchPage;
        else ui.menuOpen = false;
    }
    const auto closes = [&] {
        if (level.isMenu) page = MatchPage;
        else ui.menuOpen = false;
    };
    // apart from the page: it stays where it is when the page changes
    if (!playing && !inside && !(client && page == CollectionPage)
        && kit.bottom(client ? "CLOSE SETTINGS" : level.isMenu ? "BACK TO PLAY" : page == MatchPage ? "RESUME" : page == CollectionPage ? "CLOSE COLLECTION" : "CLOSE SETTINGS", 0, MenuKit::Look::Main)) closes();

    if (over) ImGui::EndDisabled();

    if (client && page >= GeneralPage) {
        if (kit.bottom("EXIT TO DESKTOP", 1)) kit.ask("exit");
        if (kit.confirm("exit", "EXIT TO DESKTOP", "Close Val-Macos? Your settings and your weapons are saved.", "EXIT")) ui.quit = true;
    }

    // what was seen goes away before what was chosen comes
    constexpr double kLeaves = .07;
    const View wanted{page, subpage, shelf};
    if (time - seenAt > .1 || wanted.key() == seen.key() || (leftAt >= 0 && time - leftAt >= kLeaves)) {
        if (wanted.key() == seen.key() && leftAt >= 0) keepsSubtabs = false;
        seen = wanted;
        leftAt = -1;
    } else if (leftAt < 0) {
        leftAt = time;
        keepsSubtabs = wanted.whole() == seen.whole();
    }
    seenAt = time;
    const bool leaves = leftAt >= 0;
    if (leaves) {
        page = seen.page;
        subpage = seen.subpage;
        shelf = seen.shelf;
    }
    const int current = page;
    if (page != CollectionPage || (shelf.weapon.empty() && !shelf.agents)) showcase.behindWanted.clear();
    kit.body(seen.key(), false, leaves ? float((time - leftAt) / kLeaves) : 0, keepsSubtabs);
    if (leaves) ImGui::BeginDisabled();
    (this->*(level.isMenu && page == MatchPage ? &App::playPage : kEntries[current].draw))();
    if (client && current == CollectionPage) {
        if (!inside) clientCrumbs("COLLECTION", {}, 0);
        clientFrame(4);
        clientTold();
    }
    if (leaves) {
        ImGui::EndDisabled();
        page = wanted.page;
        subpage = wanted.subpage;
        shelf = wanted.shelf;
    } else if (kit.picked() >= 0) subpage[size_t(current)] = kit.picked();
    if (const std::string now = readingLine(); !now.empty())
        kit.art.text(HudArt::Regular, 9, {24, 1050}, now, MenuKit::cream(.5f));
    kit.end();
}

void App::go(const std::wstring& map, const std::filesystem::path& toPlay) {
    if (editor) editor->save();
    if (map == L"Menu") endMatch();
    if (map != L"Menu") say(HudArt::MapEntered);  // it goes on while the place opens
    program.next = Program::Next{map, toPlay};
    ui.quit = true;
}

void App::restartMatch() {
    backToStart();
    stepTime = 0;
    ui.menuOpen = false;
    if (weapon.ready()) weapon.reset();
    if (rhythm) rhythm->restart();
    weapon.clearKills();
    restartBots();
}

// The column on the left: what is being played and the ways out of it.
void App::matchSide() {
    std::string title = drill || editor ? drillTitle : rhythm ? "Rhythm" : level.isSkinsRange ? "Skins range" : level.hasMap ? mapTitle(level.name) : textOf(level.name);
    for (char& c : title) c = char(std::toupper(static_cast<unsigned char>(c)));
    kit.sideTitle(editor ? "EDITING" : "PLAYING", title);
    if (!editor && kit.side("RESTART")) restartMatch();
    if (kit.side(program.client && program.client->going ? "LEAVE MATCH" : "BACK TO LOBBY")) go(L"Menu");
    if (kit.side("QUIT GAME")) kit.ask("quit");
    updateButton(true);
    kit.sideGap(18);
    if (kit.confirm("quit", "QUIT GAME", "Close Val-Macos? Your settings and your weapons are saved.", "QUIT")) ui.quit = true;
}

void App::matchPage() {
    matchSide();
    if (!hasWeapons) return;
    const char* own = deathmatch ? "DEATHMATCH" : spikeMatch ? "SPIKE 5V5" : skirmish ? "SKIRMISH" : rhythm ? "SONGS" : editor ? "DRILL" : takesDrills() ? "ATTACK" : level.isSkinsRange ? "BOTS" : nullptr;
    std::vector<const char*> names;
    if (own) names.push_back(own);
    const bool hasOptions = takesDrills() && !editor;
    if (hasOptions) names.insert(names.end(), {"DEFENSE", "OPTIONS"});
    names.push_back("SKIN TEST");
    int& sub = subpage[MatchPage];
    sub = std::clamp(sub, 0, int(names.size()) - 1);
    kit.subtabs(names, sub);
    if (sub == int(names.size()) - 1) return skinTestRows();
    if (sub == 2) {
        kit.beginList("options", MenuKit::kUnderSubtabs);
        kit.section("DRILLS");
        drillRows();
        return kit.endList();
    }
    if (brawl) {
        kit.beginList("deathmatch", MenuKit::kUnderSubtabs);
        deathmatch ? deathmatchRows() : roundsRows();
        return kit.endList();
    }
    if (rhythm) {
        if (rhythm->drawSongs(kit, settings)) ui.menuOpen = false;
        return;
    }
    if (takesDrills()) return drillsPage();
    kit.beginList("match", MenuKit::kUnderSubtabs);
    rangeRows();
    kit.endList();
}

void App::abilityRow() {
    kit.onOff("Infinite Abilities", settings.endlessAbilities,
        "Off, abilities are spent and recharge as they do in a match. On, they never run out.");
}

void App::rangeRows() {
    kit.section("BOTS");
    std::vector<std::string> guns{"Random"};
    for (int g = 0; g < kBotGuns; g++) guns.push_back(gunName(BotGun(g)));
    int gun = int(settings.botsGun) + 1;
    if (kit.dropdown("Weapon", gun, guns)) {
        settings.botsGun = float(gun - 1);
        restartBots();
    }
    kit.onOff("Armor", settings.botsArmor);
    kit.onOff("Show Hitboxes", settings.botsHitboxes);
    abilityRow();
}

// What some skins react to, without playing a whole match.
void App::skinTestRows() {
    auto& q = Weapon::match;
    Weapon& inHand = hand == 2 ? knife : weapon;
    kit.beginList("skin test", MenuKit::kUnderSubtabs);
    kit.section("KILLS");
    kit.onOff("Loop Kills From 1 to 5", settings.loopKills, "After the ace, the next kill is the first again. Off: the kills keep counting up.");
    if (inHand.ready())
        if (const int which = kit.actions("Simulate a kill with what is in the hand", "", {"KILL", "HEADSHOT", "RESET"}); which == 2) weapon.clearKills();
        else if (which >= 0) {
            ui.menuOpen = false;
            q.victim = botRenderer.agents.anyPortrait();
            celebrateKill(inHand, which == 1);
        }
    kit.section("MATCH STATE THAT SOME SKINS REACT TO");
    kit.onOff("MVP: Leading in Kills", q.mvp);
    kit.onOff("Round Has Started", q.started);
    kit.onOff("Next Kill Is the Last of the Round", q.last);
    kit.slider("Kills in the Match", q.total, 0, 40);
    kit.slider("Kills This Round", q.inRound, 0, 10);
    kit.endList();
}
