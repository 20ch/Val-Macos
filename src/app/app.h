// The running application: owns every system and calls them in order, once per frame. Each group of methods lives in its own
// file (loadout.cpp, combat.cpp, simulation.cpp, drawing.cpp, hud.cpp, the ones in menu/ and test_run.cpp).
#pragma once
#include "app/drills/drill_editor.h"
#include "app/frame_clock.h"
#include "app/game_hud/game_hud.h"
#include "app/menu/client/client.h"
#include "app/menu/menu_kit.h"
#include "app/menu/skin_pictures.h"
#include "app/options.h"
#include "app/program.h"
#include "app/rhythm/hit_sounds.h"
#include "app/rhythm/rhythm_stage.h"
#include "app/window.h"
#include "engine/audio/sound.h"
#include "engine/render/glass.h"
#include "engine/render/gpu_timer.h"
#include "engine/render/renderer.h"
#include "engine/render/scene.h"
#include "engine/render/sign.h"
#include "engine/video/video_player.h"
#include "game/audio/narrator.h"
#include "game/audio/surface_sounds.h"
#include "game/bots/bot_renderer.h"
#include "game/skirmish/skirmish.h"
#include "game/spike_match/spike_match.h"
#include "game/drills/drill.h"
#include "game/modes/scoreboard.h"
#include "game/player/rope.h"
#include "game/select/agent_stage.h"
#include "game/maps/level.h"
#include "game/maps/map_parts.h"
#include "game/maps/ways.h"
#include "game/modes/game_mode.h"
#include "game/settings/settings.h"
#include "game/abilities/ability_view.h"
#include "game/finisher/finisher_view.h"
#include "game/finisher/finisher_view.h"
#include "game/spike/spike_view.h"
#include "game/ui/chat_log.h"
#include "game/ui/countdown.h"
#include "game/ui/kill_banner.h"
#include "game/weapons/impacts.h"
#include "game/weapons/skins.h"
#include "game/weapons/weapon.h"
#include <atomic>
#include <array>
#include <filesystem>
#include <fstream>
#include <future>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>
#include <imgui.h>

inline constexpr int kMapCount = 13;
std::string mapTitle(const std::wstring& map);  // the name people know it by, and not the one of its file

class App {
public:
    static bool isCurrent(const std::filesystem::path& file, const char* version = "TRAm");  // false for a file of another version
    App(Options options, Program& program);
    int run(HINSTANCE instance);

private:
    // app.cpp
    bool openWindow(HINSTANCE instance);
    bool loadLevel();
    void startGear();
    bool startRhythm();
    void findWays();
    void openBackdrop();
    void dropDrawnMap();
    void startClock();
    void whileLoading(const std::vector<std::function<void()>>& jobs);
    void drawLoading(float gap);  // gap: seconds since the one before
    void loadingPicture(float done, float alpha);
    void leaveLoading();
    std::atomic<float> loadingDone = 0;  // from 0 to 1, as each thing gets ready
    float loadingShown = 0, loadingLeft = 0;  // the bar, and how much of the picture is still over the place
    bool frame();  // false: the video failed
    float frameLimit();
    void showScreen();  // between two frames: the resolution chosen in the menu
    void beginInterface();  // of a frame: the mouse and the size are the ones of the screen, not of the window
    void advanceClock();
    void close();
    void message(const std::string& text, const char* title, UINT icon) const;
    bool playing() const { return !ui.menuOpen && (ui.focused || test.on); }
    const Camera& viewCamera() const { return test.hasCamera ? test.camera : camera; }
    double elapsed() const { return time - startTime; }  // seconds since the match opened

    // loadout.cpp: weapons, skins and everything read from the game in the background
    void startWeapons();
    void startKnife();
    void startReaders();
    void readSavedLoadout();
    void saveLoadout();
    // Weapon or skin change. Empty color: standard look. take: puts it in the hand, or else only the look changes
    void use(const std::string& name, const std::string& color, bool take = true);
    void pollReaders();
    void pollRefresher();  // what an update changed in the files read from the game
    bool refreshes() const { return !test.on || test.refresh; }
    std::string skinName(const Skin& skin) const { return "skins/" + textOf(skinFile(dataFolder, skin).filename()); }
    void pollWeapons();
    void changeHand();
    static constexpr const char* kKnife = "Knife";  // its data file and its line in the loadout
    void requestKnife();
    void startHands();
    void useHands(const std::string& agent);  // by the name of its file
    void pollHands();
    const char* agentName() const;
    void connectImpacts();
    void connectSurfaces();
    void readStatsFile();
    std::vector<Skin>& skinsOf(const std::string& name);
    const Skin* findSkin(const std::string& name, const std::string& color);
    const std::vector<SkinLevel>& levelsOf(const std::string& color);  // from the first to the last; empty: it has only one
    bool isReadLevels() const;
    bool brings(const Weapon& w, std::initializer_list<const char*> what);
    std::filesystem::path weaponFile(const std::string& name) const { return dataFolder / (name + ".weapon"); }
    friend class Setup;
    bool setup();  // setup.cpp
    std::string reading() const;  // what is still being read; empty: nothing
    std::string readingLine() const;  // the two things that may be going on, as the screen says them
    void drawReading();
    static int slotOf(const std::string& name);

    // combat.cpp: who hits whom
    void readBots();
    void startBots();
    void connectCombat();
    bool botsActive() const;
    void restartBots();
    void restartDrill();
    void drillKills();
    void gainFromKill();
    void backToStart();
    void respawn();
    void suffer(const Vec3& eye);
    void die(int region, const Vec3& dir);  // dir: where the blow goes
    BotGun gunInHand() const;
    void leaveBody();
    float darkness() const;  // of the end of the player, from 0 to 1
    void hearSteps(const Vec3& ear);
    void hearShields(const Vec3& ear);
    float detourTo(const Vec3& at, const Vec3& ear) const;
    Whence sideOf(const Vec3& from, const Vec3& ear) const;  // for who looks ahead
    int surfaceUnder(const Vec3& feet, int otherwise) const;
    void playerShot(std::vector<Bullet>& bullets, const Damage& damage, bool isNew);
    void rhythmShot(std::vector<Bullet>& bullets);
    void rhythmKills();
    bool showsBanner() const;
    void celebrateKill(Weapon& by, bool head = false);
    void hitSound(Judgement judgement);
    void knifeSwing(const KnifeSwing& swing, int which);
    void feedKill(const Hit& hit, const std::string& weaponName, bool wall);

    // simulation.cpp: keys, movement and weapon
    void keepCursorInside() const;
    void readKeys();
    void captureKey();
    Command handsCommand();
    Command testCommand();
    void simulate();
    void leaveFallZones();
    void playSteps(const MovementSettings& mov);  // after each step of the movement
    void placeCamera();
    static float zoomedFov(float zoom);
    void updateWeapons();
    WeaponButtons handsButtons(bool fire) const;

    // spike_play.cpp
    Spike* spikeHere();  // null without one
    SpikeView::Ear spikeEar() const;
    void pollSpike();
    bool canDefuse();
    void holdDefuse(Command& c);
    void lookAhead(Command c, const MovementSettings& mov);
    void letDefuse();
    void dropDefuse(bool instant = true);  // the weapon comes back at once
    void pickStrongest();
    void feelExplosion();
    void seeSpike(bool runs);
    void hudSpike();

    // rounds.cpp: the matches in rounds
    void playSpikeMatch();
    void playSkirmish();
    void standAtStart();
    void nextRound();
    const Bot* watched();
    void watchSquad();
    void squadKeys();
    void hudSquad();
    void hudWatched();
    Vec3 endOfBeam() const;
    void hudTeams();
    std::string roundSays() const;
    void roundsRows();
    struct Squad {
        int who = -1;  // the ally being watched
        bool smooth = false, seen = false;
        bool inside = false;  // the camera is in its eyes, in this frame
        float yaw = 0, tilt = 0;
        double since = -9;  // when it came to this one
        Camera camera;  // the last one
    } squad;
    // The weapon and the hands of the ally being watched: another copy, as the player keeps its own.
    struct TheirHands {
        Weapon weapon;
        std::string gun, error, agent, loading;
        bool opened = false, asked = false, ready = false;
        std::future<std::shared_ptr<const Hands>> load;
        std::map<std::string, std::shared_ptr<const Hands>> hands;  // null: they could not be read
        bool reloads = false;
    } theirs;
    void holdTheirs(const Bot& b);
    const Weapon& weaponSeen() const { return squad.inside && theirs.ready ? theirs.weapon : weapon; }  // the one in front of the camera
    // What the player did to each enemy in this round, and the other way around.
    struct Dealt {
        float damage = 0;
        std::array<int, 3> hits{};  // as in Region
    };
    struct Duel {
        int who = -1, agent = -1;
        Dealt out, in;
        bool killed = false, killedMe = false;
        std::string gun;
    };
    std::vector<Duel> duels;
    Duel* duelWith(int who);
    void noteHit(const Hit& hit);
    void hudReport();
    bool wantsSpikeMatch = false;  // it starts as soon as the spike is read

    // abilities.cpp
    bool usesAbilities() const;
    bool abilityInHand() const;  // the weapon is away
    void pollAbilities();
    void refillAbilities();
    void abilityKeys();
    void pushAbilities(Command& c, float step) const;
    void stepAbilities(const Command& c);
    void playAbilities();
    void throwKnives(const AbilityShot& shot);
    void strikeLightning(const AbilityShot& shot);
    void stepLanes(float dt);
    void abilityKills(const std::vector<std::pair<Hit, bool>>& dead, const std::string& with);
    std::string kitKill(const char* key) const;
    float dazed = 0;  // seconds that the player still sees double
    void hudAbilities();

    // sprays.cpp
    std::shared_ptr<const Impacts::Spray> sprayArtOf(const std::string& name);
    void paintSpray(size_t which);  // which: place of the wheel
    void sprayKeys();
    void hudSprays();

    // buddies.cpp: what hangs from the weapons
    std::string buddyOn(const std::string& weaponName) const;  // its name; empty: nothing
    std::shared_ptr<const Buddy> buddyOf(const std::string& name);
    void pollBuddies();
    const BuddyList* buddyList();
    void hangBuddy(const std::string& weaponName, const std::string& name);

    // map_parts.cpp: doors, glass and plates
    void resetParts();
    void placeParts();
    void stepParts();
    void showLasting();
    void partSound(const std::string& name, const Vec3& at, bool stops);
    void hitParts(const std::vector<Bullet>& bullets, const Damage& damage);
    void hudUse();
    void hangWords(const float (&m)[16], const std::string& words, bool works);  // on a panel next to what the key works on
    void goThroughPortals(float dt);

    // drawing.cpp
    void renderWorld(bool advance);  // advance: effects only move while playing

    // hud.cpp: what is over the image while playing
    void drawHud();
    float squeeze() const;
    void hudCrosshair();
    void hudHitboxes();
    void loadHud();
    void roundSounds();
    void stopRoundSounds();
    void narrate();  // narration.cpp: once per frame, while playing
    void narrateKill(const Hit& hit, bool knifed, int later = 0);
    bool narrates() const { return hasSound && settings.narration > 0 && !rhythm && !editor; }
    void pollVoices();
    void hudTop();
    void hudBoard();
    static std::pair<float, float> lifeAndArmor(float life);
    void hudGame();  // the panels of the game
    std::string nameOf(const std::string& agentFile) const;
    void seeWounds(const Vec3& eye);  // what the bots do to each other
    void hitEffect(const Hit& hit, const Vec3& at, const Vec3& dir, float falloff);  // blood or sparks, which follow the body
    GameHud::Fighter fighter(int agent, int who = -1) const;  // of a bot, and its place in the list; -1: the player
    void hudInfo();
    bool weaponInHand() const { return weapon.ready() && hand != 2 && defuse.since < 0 && !abilityInHand(); }

    // chat.cpp: what the program tells whoever plays, in the chat of the game
    void startChat();
    void updateChat();  // once per frame
    void chatReaders();
    void chatErrors();
    void chatRounds();
    void chatMatch();
    void chatDrill();
    void chatDeath(const BotShot& shot);
    std::string chatNumbers(double seconds) const;
    bool chatShows() const;
    bool chatPopups() const;
    void hudChat();

    // menu/buy_menu.cpp: only changes the weapon
    void drawShop();
    void shopStats(const std::string& viewed, ImVec2 at);
    void shopDamage(const Shot& shot, ImVec2 at, const std::string& title);
    bool shopTile(const WeaponInfo& weapon, ImVec2 at, ImVec2 size, bool& over);
    void buy(const std::string& weaponName);

    // menu/pause_menu.cpp: the menu over the match, which is also the main menu
    enum Page { MatchPage, CollectionPage, GeneralPage, ControlsPage, CrosshairPage, VideoPage, AudioPage, kPages };
    void drawMenu();
    void say(MenuKit::Cue cue);
    void menuSounds();  // once per frame: the volume, and what opens and closes
    void menuMusic();   // the same, also while a place opens
    void matchPage();
    void matchSide();
    void abilityRow();
    void rangeRows();
    void skinTestRows();
    void restartMatch();
    void go(const std::wstring& map, const std::filesystem::path& drill = {});  // closes this place and opens another

    // menu/client: the main menu with the face of the one of the game
    bool hasClient() const;  // false: what it shows was not read yet, and the plain one takes its place
    void startClient();
    void saveProfile();
    void endMatch();
    void watchMatch();
    void sayClient(int sound);
    std::optional<Client::Going> findMatch();
    void startSearch();
    void pollSearch();
    void drawClient();
    bool closePicker();
    std::string chosenDrill();
    void chooseDrill(const std::filesystem::path& file);
    bool clientBack();  // false: there was nothing open
    void testClient();
    void clientBar(int tab);
    void clientSocial();
    void clientChat();
    void clientTold();
    void clientNews();
    void clientFrame(int tab);
    int clientCrumbs(const char* name, const std::vector<const char*>& tabs, int current);
    void clientCheckpoint(ImVec2 at, float r, int number, int lit, bool whole, bool current, float points);
    void clientMastery(ImVec2 middle, float r, int level, const HudColor& color, float points);
    void clientLobby();
    void clientProgression();
    void clientCards();
    void clientModes();
    void clientSprays();
    void clientLoadout(float x, float wide);
    void clientFound();
    bool choosesAgent() const;  // there is a place to choose it in, before the match
    bool isReadSelect() const;
    void clientPlace(float done, float alpha);
    void openSelect();
    void stepSelect();
    void lockAgent();
    Camera selectCamera() const;
    void clientSelect();
    std::unique_ptr<AgentStage> stage;
    struct Choice {
        std::string agent;  // the one being looked at
        double since = 0, at = 0, lockedAt = -1;
        int ticked = 99;
    } chosen;
    void clientVersus(float done, float alpha);
    void clientBoot(float done, float alpha);
    void lobbyBackdrop();
    std::unique_ptr<VideoPlayer> lobbyVideo;
    float lobbySeen = 0;  // how much of it is seen, from 0 to 1

    // minimap.cpp
    struct Radar {
        struct Place { std::string name; float box[12]{}; };
        std::wstring map;
        const HudImage* picture = nullptr;  // none: this map has nothing for the corner
        float xBy = 0, xPlus = 0, yBy = 0, yPlus = 0;  // from the world to the picture
        std::vector<Place> places;
        std::vector<std::pair<std::string, Vec3>> sites;  // their letters
        bool planted = false;  // they are where the spike goes
        Vec3 attack, defense;  // where each side starts
        std::string here;
        std::vector<double> seen;  // when each bot was seen last
    } radar;
    void readRadar();
    void hudMinimap();
    static constexpr size_t kStats = 7;
    std::array<std::vector<float>, kStats> statsPast;  // of their graphs
    std::vector<GameHud::ShotError> shotErrors;  // of the last seconds
    double statsAt = 0;
    void hudBuyPhase();
    void drawDot(const Brush& b, ImVec2 at, ImVec2 ahead, const std::string& agent, const HudColor& color, float r);
    void clientResult();
    void clientSummary();
    void clientRating(ImVec2 at, const Profile::Match& match, float shown);  // what it did to the rank; at: the left of it and its middle
    void clientAgents();
    void clientCareer();
    void careerHistory();
    void careerRank();
    void careerLegacy();
    void careerMaps();
    void careerMedals();
    void clientStore();
    void clientCustom();

    // menu/main_menu.cpp
    void playPage();
    void readMaps();
    bool placeCard(const std::wstring& map, ImVec2 at, ImVec2 size, const std::string& title, const std::string& about, bool isChosen = false);
    void mapsPage();
    void mapDrills(const std::wstring& map, const std::string& title);
    enum class CardPress { None, Play, Share };
    CardPress drillCard(ImVec2 at, ImVec2 size, const SavedDrill& drill);

    // menu/settings_tabs.cpp and menu/crosshair_tab.cpp
    void generalPage();
    void controlsPage();
    void videoPage();
    void customResolution();
    void resolutionRow();
    void audioPage();
    void keyRow(Action action);
    void crosshairPage();
    void crosshairPreview(const Crosshair& profile);
    void crosshairProfiles();

    // menu/collection.cpp: the only place where a skin is chosen
    void collectionPage();
    void collectionGrid();
    void collectionSlot(const std::string& weaponName, ImVec2 at, ImVec2 size);
    void collectionSkins();
    void collectionBuddies();
    void collectionTurn();
    void collectionAgents();
    void collectionReading();
    void collectionCard(ImVec2 at, ImVec2 size, const std::string& name);
    void collectionSquare(ImVec2 at, const std::string& weaponName, const Skin* look, bool isOpen, bool isWorn);
    void deleteAllSkins();

    // menu/showcase.cpp: the skin being looked at
    void showSkin(const std::string& weaponName, const std::string& color, ImVec2 at, ImVec2 size);
    void renderShowcase(float exposure);
    void swingShowcase();
    static constexpr float kMenuCover = .95f;

    // drills/drills_tab.cpp: the drills made in the editor
    bool takesDrills() const;
    std::filesystem::path drillsFolder() const;
    void changeMatch(const DrillPlan* plan);
    void enterMatch(std::optional<DrillPlace> place, const std::string& title);
    void playDeathmatch();
    bool playMatch(const std::filesystem::path& what);  // false: it is none of the matches, but a drill
    void deathmatchRows();
    void playDrill(const std::filesystem::path& file);
    void editDrill(const std::filesystem::path& file);
    void newDrill(bool defense);
    void leaveDrill();
    void drillKeys();
    void editorFrame();
    void drillRows();  // what whoever plays chooses, in any drill
    void drillsPage();
    void planRows();
    const std::vector<SavedDrill>& drillsOf(const std::string& map);
    void drillList(bool defense);
    void shareDrill(const std::filesystem::path& file);  // its code goes to the clipboard
    const DrillPlan* importDrill();  // the one of the code in the clipboard, already saved; null: there is none, and the notice says why
    void tellOfDrills(const std::string& text) { drillNotice = text, drillNoticeAt = time; }
    bool drillNoticeShows() const { return !drillNotice.empty() && time - drillNoticeAt < 10; }
    void loadoutCard(ImVec2 at);
    bool updateReady();  // a new version is in play/next: downloaded, or left there by tools/dev.ps1 publish
    void startUpdater();
    void pollUpdater();
    void updateButton(bool isSide);  // in the main menu, or in the column of the Esc menu
    void openUpdate(const std::wstring& map);  // closes this one, puts the new version in and opens it

    // test_run.cpp: only with --test
    void testSettings();
    void testHunt();
    void testClicks();
    void testRhythm();
    bool testFires() const;
    WeaponButtons testButtons(bool fire);
    void testSequence();
    void testSound();
    void testMatch();
    void testStrip();
    void testFinish();

    const Options options;
    TestOptions test;

    Program& program;
    Renderer& renderer;
    Settings settings;
    SettingsFile settingsFile;
    double settingsKept = 0;  // when they were last looked at
    HWND window = nullptr;
    float dpi = 1;
    Level level;
    std::shared_future<std::shared_ptr<const Ways>> ways;
    std::unique_ptr<GameMode> mode;
    Scene scene;
    MapParts parts;
    Sign sign;
    Glass glass;
    std::unique_ptr<RhythmStage> rhythm;  // only in the rhythm room
    std::unique_ptr<Drill> drill;  // only in a drill of a map
    // The same, when that is what is played. brawl: any of the other three
    Deathmatch *brawl = nullptr, *deathmatch = nullptr;
    SpikeMatch* spikeMatch = nullptr;
    Skirmish* skirmish = nullptr;
    std::string drillTitle, drillNotice;
    double drillNoticeAt = 0, drillSharedAt = -9;
    DrillPlan importedDrill;
    std::unique_ptr<DrillEditor> editor;  // instead of the drill, while it is being made
    std::filesystem::path drillShared;
    std::filesystem::path drillFile, drillToDelete;  // drillFile: the one open, made in the editor
    struct DrillList {
        std::vector<SavedDrill> drills;
        double read = 0;
    };
    std::map<std::string, DrillList> drillLists;  // of each map, read again every second
    std::vector<std::pair<std::wstring, std::string>> mapNames;  // the maps in the data folder and what they are called
    double mapsRead = 0;
    bool drillKeyDown = false;
    std::optional<std::pair<Player, float>> drillHome;  // where one starts in the map without a drill
    int drillStreak = 0;  // the last one seen
    int roundKills = 0;   // for the accolades, as the next one
    bool firstKilled = false;
    Weapon weapon;
    std::string weaponError;
    HitSounds hitSounds;
    Sound sound;
    std::string soundError;
    bool hasSound = false;
    float sunVisible = 1, sunTarget = 1;
    Vec3 sunFrom{1e9f, 0, 0};  // where the player was when the sun was last looked for

    // Weapons and skins live next to the map. Whatever was not read from the game yet is read once, when requested, and kept in
    // this PC's data folder.
    const std::filesystem::path dataFolder;
    GameReader reader;
    GameReader& extractor;
    Progress& extraction;
    int& extracting;
    Refresher& refresher;
    int refreshFailures = 0;  // already told in the chat
    double extractionChecked = 0, readChecked = 0;
    std::map<std::string, std::vector<Skin>> skins;
    std::map<std::string, std::string> skinInUse;  // weapon -> path of the skin in use

    SkinLevels skinLevels;
    std::map<std::string, Skin> lowerSkins;  // the ones that are not at their last level
    GameReader levelsReader;
    bool readingLevels = false;

    struct Request {
        std::string weapon, color, skinName;
        bool reading = false, take = true;
    } request;

    std::string wantedWeapon = "Vandal", weaponNotice;
    std::array<std::string, 2> loadout{"Vandal", "Classic"};  // primary and secondary
    int hand = 0;  // 0 primary, 1 secondary, 2 knife
    int previousHand = 0, lastHand = 2;  // lastHand: the one before the one in use
    double turnedAt = 0;  // the wheel
    bool hasWeapons = false;
    char filter[64]{};
    std::ofstream traceFile;

    // The skin on display in the Collection. It is another copy of the weapon: the one in the hand goes on as it is.
    struct Showcase {
        Weapon weapon;
        Weapon::Display view;
        std::string key, error;  // key: what is on display
        bool opened = false, asked = false, ready = false;
        bool onStage = false;  // a skin is being looked at
        ImVec2 turned, speed, pull;  // how far from its pose, in radians, and how much the mouse has pulled
        float zoom = 1, zoomWanted = 1;
        float open = 0;  // while it is being turned the menu goes away, and it takes the middle of the screen
        bool held = false;
        double since = 0, checked = 0;
        std::string behind, behindWanted;  // the color whose wallpaper is seen
        float panels = 0, platform = 0;  // of the room, on their way to what it asks for
        Renderer::Room room;  // behind every page of the menu
        float coverWanted = 1;
    } showcase;

    // Knife: a weapon of its own, always loaded, to draw instantly. The file is read from the game once, in the background.
    Weapon knife;
    std::string knifeError;
    GameReader knifeReader;
    bool readingKnife = false;
    Vec3 knifeEye, knifeDir;

    // Bots: the file also lives next to the map. They spawn at points where one can stand, reached from the player's spawn.
    Bots bots;
    BotRenderer botRenderer;
    BotSkeleton botSkeleton;  // read and not in use yet
    std::string botsError;
    float drawAlpha = 1;  // fraction of the step between the last two states

    Impacts impacts;
    bool impactsRead = false;
    std::map<std::string, std::shared_ptr<const Impacts::Spray>> sprayArt;  // null: it could not be read
    std::map<std::string, std::shared_ptr<const Buddy>> buddies;  // the same
    std::future<std::shared_ptr<const Buddy>> buddyLoad;
    std::string buddyLoading;  // from the disk or from the game; empty: the list with all of them
    std::set<std::string> buddyFailed;
    GameReader buddyReader;
    bool readingBuddies = false, buddyListFailed = false;
    struct { double since = -1; ImVec2 pull; } sprayWheel;  // since: the key is held; pull: of the mouse, from the middle
    size_t sprayLast = 0;
    double sprayedAt = -9;
    std::string bulletLog;  // what each bullet of a test went through
    std::string impactsError;
    const std::filesystem::path impactsFile;
    GameReader impactsReader;
    bool readingImpacts = false;
    GameReader skyReader;  // of the skins map
    bool readingSky = false, skyRead = false;
    GameReader musicReader;  // of the menus
    GameReader mapsReader;  // all but Ascent, which the setup reads
    bool readingMaps = false;
    bool mapsMissing() const;
    bool selectMissing() const;
    bool readingMusic = false;

    // The spike of the drills that have one, and the player defusing it.
    SpikeView spikeView;

    // finishers.cpp
    FinisherView finisher;
    GameReader finisherReader;
    bool readingFinisher = false;
    std::string finisherAsked;  // the last one that was asked to the game: one that fails is not asked again
    void pollFinisher();
    void finish(const Weapon& by, int who);  // the last kill of a round
    std::string colorName(const Weapon& w) const;
    void drawFinisher(const SpikeView::Frame& f);
    std::string spikeError;
    const std::filesystem::path spikeFile;
    GameReader spikeReader;
    bool readingSpike = false;
    struct Defuse {
        float since = -1, leaves = -1;  // seconds since it began and since it was let go; below 0: no
        bool plants = false;
    } defuse;
    int planter = Spike::kNobody;  // of the last frame

    // The abilities of the agent in use; null: it has none yet.
    std::unique_ptr<AbilityKit> abilities;
    AbilityView abilityView;
    AbilityInput abilityClicks;  // since the last step
    std::string abilitiesOf, abilitiesError;
    GameReader abilitiesReader;
    bool readingAbilities = false, abilityTook = false, abilityKill = false;  // took: the hands; kill: the one being celebrated

    // Steps of the agent in use and bullets on walls, by the material.
    SurfaceSounds surfaceSounds;
    Footsteps footsteps;
    int groundSurface = 1;  // of the last ground stepped on
    const std::filesystem::path surfacesFolder;
    GameReader surfacesReader;
    bool readingSurfaces = false;

    // The announcer and the voices of the agents.
    Narration narration;
    Narrator narrator;
    GameReader voicesReader;
    bool plantTold = false;  // the spike of this round was already announced
    bool narrated = false, toldWin = false;  // narrated: in the last frame
    bool readingVoices = false, voicesAsked = false, waitsToStart = true;  // waitsToStart: the round that is about to begin has no line yet

    // Stats of the 20 weapons, for the shop's price and damage table: read from the game once.
    const std::filesystem::path statsFile;
    std::map<std::string, WeaponStats> statsOf;
    GameReader statsReader;
    bool readingStats = false;

    // Kill banners: those of all collections are read once, in the background. For a skin not in the list yet (weapon read
    // later), only the list is rebuilt.
    KillBanner banner;
    std::string bannerError;
    const std::filesystem::path bannersFolder;
    GameReader bannerReader;
    bool readingBanners = false, readingSkull = false, listRebuilt = false;

    // The HUD of the game: its drawings and fonts are read once.
    GameHud gameHud;
    Countdown countdown;
    bool roundEnded = false;  // the end of this round was already heard
    std::string hudError;
    const std::filesystem::path hudFile;
    GameReader hudReader;
    bool readingHud = false;

    // The chat. What was already told is kept, to tell only what changes.
    ChatLog chat;
    bool chatOpen = false, chatUpdate = false;
    struct ChatJob {
        int line = 0;  // of the chat; 0: nothing being read
        double since = 0;
        std::string name;
        double told = 0;
    };
    std::map<std::string, ChatJob> chatJobs;
    std::map<std::string, std::string> chatTold;
    int chatSkins = 0, chatHeard = 0;  // the line of the reading of all skins; the last line that was heard
    struct {
        Scoreboard board;  // when the round began
        double at = 0;
        bool waits = false, songEnded = false;
        std::string news;
    } chatFrom;
    double chatTick = -99, chatCalm = 0, chatStopped = -99, chatSkinFailed = -99;
    double frameGap = 0;  // seconds of the last frame, however long

    // First person hands of the agents: a look of its own, the same for every weapon and knife.
    const std::filesystem::path handsFolder;
    GameReader handsReader;
    GameReader agentsReader;  // whole bodies, for the bots
    bool readingAgents = false;
    void pollAgents();
    Scoreboard scoreboard;
    long abilitiesUsed = 0, damageDealt = 0;  // of this match, for the missions
    bool readingHands = false;
    std::vector<Agent> agents;
    std::string agentInUse = "Wushu", agentLoading;  // Wushu: the name Jett has in the files
    std::future<std::shared_ptr<const Hands>> handsLoad;

    // Player
    Player player, previousPlayer;
    Player shown;  // the player now, between two steps: what the camera follows
    float yaw = 0, pitch = 0;
    Camera camera;
    float life = kFullLife;
    bool alive = true;  // decided once per frame, before the bots shoot
    int deaths = 0;
    double diedAt = 0;
    double matchTime = 0;  // seconds played since the match began
    bool triggerReleased = true, jumpRequested = false, useRequested = false;
    float portalWait = 0;  // seconds until a door of light takes the player again

    // Keys: the current state, with the wheel valid for one frame.
    std::vector<char> shieldsHeard;  // of each bot and, at the end, of the player
    std::array<bool, kKeyCount> pressed{}, alreadyDown{};  // alreadyDown: see captureKey
    // held: without the wheel, which the game presses and releases at once. It jumps, but it does not hold the jump.
    std::array<bool, kActionCount> valid{}, held{}, clicked{}, wasValid{};
    long mouseX = 0, mouseY = 0;  // counts of this frame
    bool hands = true;  // false: a test without keys or mouse walks by itself
    bool windowWasOpen = false;
    Toggle crouches, walks;
    bool slowly = false;  // walking, not running
    float handsPace = 0;  // with an ability in them: the share of the speed of how the player moves

    // Menus
    MenuKit kit{gameHud.art};
    SkinPictures pictures;
    int page = MatchPage;
    std::array<int, kPages> subpage{};
    struct Shelf {
        std::string weapon, color;  // open in the Collection, and the skin being looked at
        bool agents = false, buddies = false;  // buddies: in the place of its skins
        std::string agent;
    } shelf;
    // What the menu shows. When something else is chosen, this one goes away before the other comes.
    struct View {
        int page = 0;
        std::array<int, kPages> subpage{};
        Shelf shelf;
        std::string whole() const { return std::to_string(page) + '/' + shelf.weapon + (shelf.agents ? "/agents" : shelf.buddies ? "/buddies" : ""); }
        std::string key() const { return whole() + '/' + std::to_string(subpage[size_t(page)]); }
    } seen;
    double seenAt = -9, leftAt = -1;  // the last frame of the menu; since when it goes away, -1: it does not
    bool keepsSubtabs = false;  // the last change was between two pages of the same tab
    bool menuWasOpen = false, shopWasOpen = false;
    std::string cuesSaid;  // measured by the test, as the next one
    float menuPeak = 0;
    std::string bought;  // being read from the game: the buy menu waits for it
    std::string crosshairNotice;

    // Clock
    Limiter limiter;
    double time = 0, startTime = 0, previousTime = 0, stepTime = 0;  // stepTime: time still to simulate
    float dt = 0;
    std::vector<float> durations;
    float averageFps = 0, worstFps = 0;
    double infoAt = 0;

    // Milliseconds of each part of the frame, and the memory of the program. The screen shows the average of the last half second.
    struct FrameCost { double game = 0, render = 0, gpu = 0; } costSum, cost;
    double frameStart = 0;
    float memoryMb = 0;
    GpuTimer gpuTimer;

    // Measured by the test
    struct Measures {
        long frames = 0;
        int maxVoices = 0, swaps = 0, shotsAgainst = 0;
        float soundPeak = 0, peakSpeed = 0, longestFrame = 0, damageTaken = 0;
        double drawMs = 0, stepMs = 0, pointsMs = 0, openingMs = 0;  // opening: from the call until the place can be played
        Vec3 handMin{1e9f, 1e9f, 1e9f}, handMax{-1e9f, -1e9f, -1e9f};
    } measures;

    bool testReloaded = false, testMatchSet = false;
    size_t testStep = 0;
};
