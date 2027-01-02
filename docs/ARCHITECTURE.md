# Architecture

```
app  ->  game  ->  engine
```

Each layer only uses the ones to its right. The rules that need neither video nor sound are in a separate library, `val_rules`, so
the tests run without a window.

`src/launcher` is `Val-Macos.exe`, which puts an update in its place, opens the game, and goes back to the previous version if the new one does not open. `src/update` is
how a new version is found, downloaded and installed.

`App::frame()` in `src/app/app.cpp` is the place to start reading: it goes through input, simulation, weapons and drawing in order.

## On the Mac

The same code makes a program of the Mac and one of Windows. What macOS does in another way is in `src/platform/mac`, and in the rest of the code there
are few `#ifdef __APPLE__`:

- **The words of Windows** the code uses (`HWND`, `MSG`, `XAudio2`...) are in `src/platform/mac/include`: small headers with only what is needed.
- **Direct3D 11** is [DXMT](../third_party/dxmt/README.md), which turns it into Metal. `window.mm` gives it the layer to draw on.
- **Window, mouse and keyboard:** `window.mm` is the part of Cocoa, and `events.cpp` does what `src/app/window.cpp` does on Windows. While one plays, the
  mouse gives its own counts (`GCMouse`), without the acceleration of macOS.
- **Sound:** `mixer.cpp` mixes what the game asks of XAudio2 and gives it to Core Audio.
- **Shaders** cannot be compiled on a Mac. `tools/shaders` compiles all of them on Windows, each one in a file whose name is a hash of its text, and they go in
  the application. **A new shader, or a new function of one, has to be added to the list in `tools/shaders/main.cpp`.** Without it, the game says *shader
  that did not come ready*.
- **The launcher** (`launcher.mm`) asks for the key and shows the download, which is a command of the extractor (`tools/extractor/Download.cs`): only
  the packages of VALORANT, from the servers the Riot Client uses. After a new version, only what changed.
- **New versions** (`updater.mm`): the last release of GitHub is downloaded while one plays, checked, and takes the place of the application when it closes.
- **The folder of the player** (`mac::home`) is `~/Library/Application Support/Val-Macos`, or the one written in its `folder.txt`. In it: `.env` (the
  key), `valorant`, `data`, `play/settings.ini`, `drills` and `beatmaps`.
- **Songs** are decoded by `mac/media.swift`, which sends the whole sound and then the images, one by one, through a local connection
  (`src/engine/video/mac_media.cpp`). `VideoPlayer` plays them: the sound says what time it is. It also opens the window that chooses a file.
- **The chunks of the skins are LZ4**, opened by `src/engine/core/lz4.h`.

`mac/build.sh` builds the application. GitHub does it for every change (`.github/workflows/build.yml`): first Windows, for the tests and the shaders, and then a Mac.
A tag publishes both.

Before 2.00 the game ran under Wine. That version is still built (`Val-Macos.zip`) for the installations of then, and `launch.sh`, `bridge.cpp`, `bridge.sh`,
`media.sh`, `env.sh` and `manifest.py`, in `mac/`, are only for it.

- **Ready drills** are in `assets/drills`, and the application copies them to `drills/`. Their places were searched on the collision of the map: out of sight
  until the player gets there, beside a cover, with a clear way to come out, and each one tried by walking the route of the drill. The ones of Ascent
  have short names, and the others start with the file name of their map.

## Adding things

- **Map:** write a function that fills a `Level` and add it to `kBuiltIns`, in `src/game/maps/level.cpp`. Maps from files go through
  `loadLevelFile`, in the same place.
- **Game mode:** follow [Adding a game mode](NEW_MODE.md).
- **Agent with abilities:** follow [Adding an agent](NEW_AGENT.md).
- **Object:** `Model` draws and `World` collides; the list of objects belongs in `Level`, which does not have one yet.
- **Rhythm mode:** the rules and the beatmap file are in `src/game/rhythm`; the songs and the editor, in
  `src/app/rhythm`. The editor (`rhythm_editor.cpp`) is a screen of `MenuKit` with a layout of its own. The place and the 3D orbs are formulas in `space_shader.h`; the flat orbs of the editor are in `rhythm_view.cpp`. A new kind of orb starts in `OrbType`; a new hit sound is a line in `hit_sounds.cpp`.
- **Doors, glass and plates of a map:** `Map.Parts.cs` reads them, with their life, times, switches, sounds and particles; a new kind is a
  line in `PartOf`, and its particles one in `Weapon.Impacts.cs`. They move or turn around a hinge; what starts them is a switch, a box that
  feels who is there (`ZoneAt`), or another part that breaks (`Starter`). `MapParts` has the rules, `World::movePart` moves or removes their
  triangles (`World::reach` says before how far they go, for the grid of the collision), `Scene::changePiece` what is drawn (place, turn, glow), and `app/map_parts.cpp`
  ties them. What glows red as it is hit and the lamp of the switch use the `Emissive Mult` the game writes; the words next to a switch hang in
  the world (`App::hudUse`, `GameHud::drawUse`).
- **Drill:** every drill is made in the editor and saved as a `DrillPlan` (a text file in `drills`, next to `data`: the side, the start,
  the time, how much of it is filled each round and every place). `Drill` is what the application knows of one, and there is a class for
  each side. `AttackDrill` draws the places of each round (the same share in every part of the map: `spread`), opens who hides and ends
  the round; `Rehearsal` shows all of it in the editor. A new way of coming out is a value of `OpenWay`, its steps in `Opener::move` and
  its name in `DrillEditor::drawCard`. The editor is `src/app/drills/drill_editor.cpp` (keys) and `drill_editor_view.cpp`
  (marks and panels); going in and out of a drill, without reading the map again, is `App::changeMatch`, in `drills_tab.cpp`.
  `regionsOf` says which regions a map has, and a new map goes there. `drill_code.cpp` writes a drill as the text that friends send each
  other: what is added to `DrillPlan` has to go there too, with a new `kVersion` that still reads the previous ones.
- **Abilities:** `src/game/abilities/ability_kit.h` is what the application knows of the abilities of any agent, and `kitOf` gives
  the one of the agent in use (`jett.{h,cpp}`, with the numbers of the game; no video or sound). Before each step of the movement
  `push` puts its forces in the `Command`, and `step` runs after it. It says what happened by the names of its events, and
  `ability_view` plays them from the file of the agent (`Jett.abilities`, `Weapon.Abilities.cs`): clips, effects, sounds and what the agent says,
  which goes through the `Narrator` with its priorities and only with the narration on. Another
  agent is another kit and another `AbilitySet`. `src/app/abilities.cpp` is the player: keys, hands, hits. Smokes are the `veils` of
  `World`: `World::sees` is the sight of the bots, `raycast` still lets bullets through. What is spent comes back
  with the round (`refill`) and with kills, as in the game, unless the player asks for endless ones (`endless_abilities`).
- **Spike:** `src/game/spike/spike.{h,cpp}` has only the rules (fuse, beeps, defuse, half, explosion) and any drill can have one:
  `Drill::spike_`, stepped in its `tick`. Whoever defuses calls `Spike::hold` on every step. `spike_view` draws and plays it from
  `Spike.spike` (`Weapon.Spike.cs`), and `src/app/spike_play.cpp` is the player: the key, the explosion and the prompt. In the drills of
  the editor it is a line of the file: of the player in attack (`AttackDrill::goDefuse`), of the bots in defense (only defusing wins).
  `SpikeRoutes` finds the way to it from anywhere, for the bots who leave their places, and the `posts` to hold it from: something to
  stand by, the spike in sight, and the place where one of the ways to it comes into view. Only one bot goes to the spike; the others
  that move each take a post, of different ways first, and one of them takes over if it falls.
  Planting it is the animation of the game: `SpikeView::drawPlanting` for the player, and the clips `Planting_LB` and `Planting_UB` of `Bot.bot` with the
  spike in the left hand for the bots (`Bot::plants`).
  After the spike the weapon comes back with the instant equip of the game (`Weapon::Draw::Instant`), and after an ability with the
  quick one, which is the same animation at a slower pace. `App::pickStrongest` says which weapon, by the setting "Auto-Equip
  Prioritizes".
  The editor only plants it inside a `BombSite`, read from the game mode of the map. What its explosion paints on the scene is `BallPaint`,
  for the emitters with `ballEdge`.
- **How the bots of the drills aim and fight:** `Instincts`: the aim waits at the height of a head, what they learn of the player moves it to
  the corner they would come out of, and between bursts they sidestep or crouch. `BotRules::lifelike` is what that is worth in `Bots::aim`: whoever was
  already aiming there shoots sooner and closer.
  `Awareness` is what they know together: who one of them sees, the steps and shots they hear, and from where an ally was killed. From
  there on the player may be as far as they could walk since, less every place that a bot looks at and finds empty; nothing else tells
  where the player is, and `Awareness` must never give that away. `Reaction` is what each one does about it, after a moment and even
  halfway through its path: goes for the player, waits for them there, or goes on with the aim on that side.
  Through walls they only shoot at who they saw go behind one, for a moment and at where it was going (`Bots::suspect`), and only the
  shots that their weapon takes through that wall (`Bots::reaches`, with the same `crossWalls` of the player).
- **Ways of a map:** `Ways` (`src/game/maps/ways.h`) is its whole floor, walked once behind the loading (`App::findWays`). The bots find
  their way with it, and `Ways::detour` says how much longer than straight a sound comes, which is how much the walls muffle it
  (`SurfaceSounds::muffle`, with the curves and the equalizer read from the game).
- **Matches in rounds:** `src/game/spike_match` (five against five) and `src/game/skirmish` (one against one) derive from `Deathmatch`, which gives each
  bot its eyes, ears and memory, and change what it says is virtual: who is a foe (`areFoes`), where one goes with nobody around (`roam`) and the rounds
  (`hasRounds`, `start`, `nextRound`). `src/app/rounds.cpp` is the player in them: planting and watching the squad. `SpikeMatch::together`
  is how the squad plays with the player: one of them stays close, and the attackers go to the site the player chooses. In the application
  `brawl` is any of the three, and `deathmatch`, `spikeMatch` and `skirmish` only its own. The arenas are blocks made by `src/game/skirmish/arenas.cpp`
  (`Arena1` to `Arena5`), drawn by `psArena` over the sky of the skins map.
- **Watching the squad:** out of the round, `App::watchSquad` puts the camera in the eyes of an ally and `App::holdTheirs` moves a second `Weapon` with what
  that bot does; `BotRenderer::unseen` leaves its body out. `App::hudReport` shows `duels`, what each one did to the other in the round.
- **Languages:** the code says everything in English, and `said()` (`src/game/ui/language.h`) changes it where it is drawn. The French is in `french.h`; what is
  missing there is shown in English.
- **Deathmatch:** `src/game/deathmatch`, a `Drill` that is not made in the editor (`App::playDeathmatch`). With `BotRules::everyone` each bot has somebody
  in front (`Bot::foe`), which may be another bot, and its pellets stop at the first one in their way (`Bots::hitOthers`). `Deathmatch::Mind` is what one of
  them knows by itself: who it saw, what it heard and how long ago. `think` decides, one bot per step at most: fights, hides to reload, hunts from a place
  with the other in sight, holds an angle or goes around. `watchWay` keeps the aim where its path goes out of sight.
- **Sprays:** `src/app/sprays.cpp` has the key and the wheel, and `Impacts::spray` projects the drawing on the wall, like a mark of a bullet. Each one is a
  file in `data/sprays`, written with `Client.hud`.
- **Defense drill:** in the file of the drill, `defense`: each place has a path. `DefenseDrill` sends the bots, `Walker` takes one
  along its path (jumps what is low, gives up on what is not), `watched` says what it aims at on the way,
  and `blockedAt` walks it for the editor, which marks where there is no way.
- **Difficulty:** `kRanks`, in `src/game/modes/ranks.h`. A mode writes its rules for Gold and calls `applyRank`.
- **Weapon for a bot:** `BotGun` has every weapon of the catalog, and `BotRules::guns` what each bot may appear with (a Vandal, when
  nobody says); a `BotPilot` may give another. `Weapon.BotGuns.cs` reads from the game how each one is held, reloaded and fired, and
  `Bots::arm` takes the numbers of the weapons of the player.
- **Skins map:** `skinsRange`, in `level.cpp`. One walks on blocks; the sky around them is `Sky.map`, only what is far away in Ascent
  (`Level::isBackdrop`), read from the game when missing. `Glass` draws the floor and the walls over it, in the order of `Level::glass`.
- **HUD of the game:** `src/app/game_hud` draws life, ammo, weapons, kills and danger, `round_hud.cpp` the end of a round,
  `key_icon.cpp` the icons of keys and of the mouse, and `match_hud.cpp` the top of
  the screen and the scoreboard (Tab); `HudArt` holds the images, sizes and curves of
  `Game.hud`, which `Hud.cs` reads from the widgets of the game. `App` only tells it what happened. Each mode fills the
  scores, the clock and the columns in `hudTop` and `hudBoard` (`hud.cpp`).
- **Something to tell the player:** `chat.say(channel, text, time)`, from anywhere in `App`, in any mode; `chat.change` rewrites the
  line of something that goes on. `ChatLog` has the rules and the file (`data/chat.log`), `chat_hud.cpp` the look of the chat of the
  game, and `src/app/chat.cpp` what is told everywhere: readings, errors, rounds, deaths, and stops of the image. A new background
  reading is a `follow` in `chatReaders`, and a new error text a line in `chatErrors`.
- **What must be read before the game opens:** a job in `Setup` (`src/app/setup.cpp`). What can wait goes in `App::startReaders`, with its
  name in `App::reading`.
- **Menus:** `src/app/menu`. `MenuKit` draws every control of every screen, with the measures of the settings of the game: a page is a
  list of calls such as `kit.onOff("Name", value)`, and `beginPanel` gives the same rows to a narrow column. Never use the windows,
  buttons or sliders of Dear ImGui: it only says where the mouse is, takes what is typed and sends the triangles to the video card. `pause_menu.cpp` has the bar of pages (`kEntries`) and the page of the match, `main_menu.cpp` the modes to
  choose from, `collection.cpp` the skins and the agent, and `buy_menu.cpp` the weapons. The main menu is the map `Menu`, a sky where
  nobody plays. `SkinPictures` reads `icons/<weapon>.icons` and `icons/Wallpapers.icons`, from `Icons.cs`.
- **Answer of a control:** `MenuKit::zone` is under every one of them: it plays the sound of the mouse arriving and of the click, and keeps
  how much it is lit (`warm`) and pressed (`held`), which the drawing uses. A new sound is a line in `HudArt::Sounds` and in `Hud.cs`, in
  the same order. `MenuKit::body` makes a page arrive.
- **Skin on display:** `showcase.cpp`. A skin already read is drawn by `Weapon::display`, which finds its side by itself and frames it
  (`weapon_display.cpp`); until then, there is its picture. `App::swingShowcase` is the magnet that brings it back to its pose.
- **Main menu:** `src/app/menu/client`. `Client` keeps what goes from one place to the next: the profile (`data/profile.txt`), the match
  being looked for and how the last one ended. Its drawings and texts come from `Client.hud`, which `tools/extractor/Hud/Client.cs` writes. Without that
  file, the plain menu of `main_menu.cpp` shows. `client_frame.cpp` has what is around every page (the bar, the friends, the path with its
  tabs) and the pieces they share (`client_parts.h`); then there is a file for the lobby, one for the career, one for the other pages.
  Places are the ones of the game at 1920 x 1080: on a taller screen `MenuKit::begin` gives more lines and not less width. `App::findMatch`
  says which drill is played. A deathmatch ends in `client_summary.cpp`, with the lines it keeps in `Profile::Match::rows`.
- **From the queue to the match:** `clientFound` (MATCH FOUND), `clientPlace` (the picture of the map, while the map `Select` opens), `clientSelect`
  and `clientVersus` (both teams, while the match opens). `Select` is the runway where the agents arrive: `Map.cs` reads it as any other map.
  `AgentStage` (`src/game/select`) plays `select/<agent>.select`, which `Weapon.Select.cs` writes: the model made for it, its clips, the way of the
  camera and its sounds. `App::stepSelect` goes on to the match once it is locked. Without those files the match opens at once.
  The seconds and the places of these screens are measured on a recording of the game.
- **Minimap:** `src/app/minimap.cpp`. `Radar.cs` puts in `Client.hud` the numbers that take a place of the world to the picture of each map, and the
  boxes with the names of the places. The side one plays for is at the bottom.
- **Finishers:** the last kill of a round, `App::finish` (`src/app/finishers.cpp`), which each weapon reads from the game the first time it is in hand.
  `Script.Finisher.cs` runs the blueprint of the finisher as the game would and writes down what it does with its pieces, its materials, its effects and
  its sounds; `Weapon.Finisher.cs` adds what the animations call, and `FinisherView` plays the file. The victim moves with a clip of its own, added
  to the skeleton of the bots. What is not drawn: the fog and the filters over the screen, the marks on the ground and the material of the victim.
  What an agent holds while it is chosen, `select/<agent>.props`, is written and played by the same code.
- **Levels of a skin:** `Levels.txt` (`Weapon.Levels`) says what each one brings. A lower level than the last is `<color>#<level>` everywhere, and a file
  of its own.
- **Rank:** `Ranked` (`src/game/modes/ranked.cpp`), which knows nothing of the menus: `settle` takes how a match went and says how much the
  rating moved. `Profile::remember` calls it for what was looked for from the lobby (`Client::going`); whoever leaves a match loses it. A new
  mode with a rank only has to fill in `Ranked::Played`.
- **Music of the menus:** `MenuMusic`, with a `Sound` of its own that goes on from one place to the next. `App::menuMusic` says which page is
  open. The files, `data/music`, come from `Sounds.Music.cs`: one piece for each page and the layer of the search.
- **Buddies:** `Buddy` and `BuddySwing` (`src/game/weapons/buddy.cpp`): the mount goes at the `Gun_Buddy` point of the weapon and the charm
  hangs from its ring, a pendulum that feels how the weapon moves. `src/app/buddies.cpp` reads each one from the game the first time it is
  chosen. `Buddies.hud` has the pictures and the names of all of them.
- **Room of the menus:** `Renderer::room` (`psRoom`), drawn over the world and under the skin and the menu. Over a match, a little of it is
  seen through (`kMenuCover`), but not in the Collection. It has the backdrop of the lobby, the picture the game keeps for the line of the skin and, for the ones that have none, the platform.
- **Loading:** `App::whileLoading` (`loading.cpp`) does the jobs in other threads while the window draws the picture and the bar, which goes
  after `loadingDone`. `loadLevel` reads the place and `startGear` the weapons, the hands and the bots: neither may draw or use the
  interface. What needs it (`startRhythm`) comes after. `compileShader` (`engine/render/shader.h`) keeps the compiled shaders in
  `data/shaders`, and `readWhole` reads the big files. A test writes how long it took, `opening_ms`, in `measurement.txt`.
- **Going to another mode:** `App::go`. `main.cpp` ends that `App` and starts another; `Program` has what both share (window, video, the
  drawings of the interface and the reading of all the skins).
- **New map:** its `.map` in the data folder is enough for the main menu to show it, by the name and with the picture the game gives it
  (`mapsIn`, in `main_menu.cpp`, and `Maps`, in `Hud.cs`). `Setup` reads it when it is missing.
- **Every map:** `Setup` reads only Ascent before the game opens; the `maps` command of the extractor reads the others behind the main menu
  (`readingMaps`). What a sublevel is called changes from map to map: `AcceptedDynamics`, in `Map.cs`. A color that is only in the math of a
  shader goes in `Flat`, in `Materials.cs`.
- **Ropes and doors of light:** `ReadWays`, in `Map.Parts.cs`, and then `src/game/player/rope.{h,cpp}` (no video or sound; `stepRope` comes before
  `stepMovement`) and `App::goThroughPortals`.
- **Setting:** a field in `Settings`, a line in `fields()` and a row in its page, in `menu/settings_tabs.cpp`.

## Data

The extractor writes `data/` and the application reads it. Each file starts with a tag that says its type and version; when the
format changes, change the tag on both sides. The names stored in the files are in `data_names.h` and `Names.cs`.

Every collision triangle has a surface, the material types of the game (`EAresSurfaceType`), and a `Block` of a built-in map too: it
gives the sound of the steps (`surfaces/`, read by `SurfaceSounds`), the marks of the bullets and how much of them goes through
(`penetration.cpp`, with the numbers of `Impacts.fx`). The corners of the triangles go clockwise seen from outside: `World::through`
needs it to measure how thick a wall is.

The narration (`voices/`) is in two parts: `Narration` decides what the announcer and the agent say, by the rules of the voice components
of the game, and `Narrator` plays it. `App::narrate` tells the rules what happened, in any mode with bots. A mode with rounds only needs
`Drill::remaining`, `clock` and `score`. As in the game, one hears of an enemy only the cry of its death.

The spark that replaces the blood is the only effect outside the tone curve and the bloom: `Renderer::beginScreenColors` draws it in the
colors of the screen, cut at white, as the game shows it. Blood and everything else go through both.

A tracer is a place of the weapon's effects (`tracer`, `tracer2` for the alternate fire), written by `Tracers.cs`. A skin has one only
when it replaces the common one; otherwise the weapon's applies. `Particles::trace` flies it in the world, from the muzzle to where the
bullet stopped.

What a skin adds where its bullets hit (the BlastX dart, the glowing hole of the RGX, the energy of the Phaseguard) is a table of
`Impacts.fx`, by the color file of the skin: `SkinImpacts` writes it and `Impacts::addOfSkin` puts it over the common hole.

The water one walks on is apart, in `Level::puddles` (`puddles.cpp`), and only the steps ask for it: nothing touches it in the game. It
is only where the image of a puddle shows water; painted wet ground sounds like the ground it is.

`Scene` draws only what the camera can see: `Occlusion` paints the big walls on a small depth image, with the camera of the same frame,
and leaves out every piece that is behind them.

Bots wear the agents of `agents/`, one file for each. The movements are in `Bot.bot`: every agent of the game copies one of two hidden
bodies, bone by bone, so the clips are shared. Next to each `.map` there is an `.air` file, with the light the game stored in the air of
the map: it lights weapons and agents. The light is the game's and has no settings.

Everything looks like the low graphics of the game, with no setting for it. The extractor takes the Low version of each material
(`Paints.ForLow`), leaves out of the map what the game hides on low detail (`DetailMode`: grass, papers, flowers, smoke) and keeps the
particles of that level. `scene_shader.h` has the formula of the scenery on Low: color, baked light and contact shadow, without relief or
reflection. Textures are read with anisotropy, which the game sets apart from the Low graphics (`texture_filter.h`), and keep
their full size: on Low the game only shrinks them when they do not fit in its memory limit. There is no bloom outside the rhythm mode. On the screen the light comes in a straight line and is cut at white (`tone` in
`renderer_shader.h`), except in the rhythm mode.
Weapons, hands and agents use the game's own Low programs; `PaintFrame::air` gives them the stored light of the place.

The key and the type mappings of the game come from `.env` (see `.env.example`), which stays out of the repository like everything
read from the game. A game update may require new ones. A feature that needs game data reads it from the installed game when it is
missing.

When a skin is wrong, fix the general rule in the extractor instead of that skin.

`data_versions.txt` has the number of each file read from the game, and next to each file in `data/` a `.version` says the number it was read with;
without one, it is 1. A file with a lower number stays in use while `Refresher` reads it again in the background, and is only replaced by a whole
one; a skin nobody has equipped is read again when it is equipped. So every change in the extractor says what it affects, and GitHub refuses one
that does not:

```powershell
tools/affected.ps1 nothing              # what it reads comes out the same
tools/affected.ps1 Ascent.map           # only this file
tools/affected.ps1 "skins/*.weapon"     # every file of a kind
```

## Updates

On the Mac a new version comes with `git pull` and `mac/install.sh`, and the game does not look for one by itself. What `src/update` does, the button
that downloads a version and the launcher that goes back if it does not open, is for Windows, and only the tests use it here (`App::startUpdater`).
