<div align="center">

<img src="assets/logo.png" width="140" alt="Val-Macos">

# Val-Macos

**An aim and skins trainer with the feel, the weapons and the look of VALORANT, on your Mac.**<br>
No Windows, no Vanguard, and VALORANT does not have to be installed.

<p>
<img alt="macOS 14 or newer" src="https://img.shields.io/badge/macOS-14%2B-0f1923?style=flat-square&logo=apple&logoColor=white">
<img alt="Apple silicon" src="https://img.shields.io/badge/Apple%20silicon-only-0f1923?style=flat-square">
<img alt="C++20 and Direct3D 11" src="https://img.shields.io/badge/C%2B%2B20-Direct3D%2011%20on%20Metal-0f1923?style=flat-square">
<img alt="GPL 3.0" src="https://img.shields.io/badge/License-GPL%203.0-ff4655?style=flat-square">
</p>

[Install](#install) · [Play](#play) · [Update](#update) · [How it works](#how-it-works) · [Problems](#problems) · [Credits](#credits)

<img src="assets/screenshot.jpg" width="900" alt="Jett with the gold Prime Vandal on Ascent, thirteen kills in, in front of Raze">

</div>

## What is in it

- **The 13 maps**, with their light, their doors, their glass, their ropes and ziplines and the teleporters of Bind, to walk, to train or to fight in
- **Every weapon and skin**, at any of its levels, with its animations, sounds, effects, kill banners and finishers
- **More than 200 drills** on the 13 maps, ready to play: takes, executes, retakes, post plants, operators, pistol rounds and sites to hold. And an editor to make your own: attack or defense, with or without the spike, and a code to share them
- **Deathmatch** on any of the maps, to 40 kills or for 9 minutes: up to 13 bots that fight each other as much as you, with their own sight, hearing and memory
- **Bots** that peek, sidestep, listen and trade
- **Minimap**, with the names of the places, what you see and the enemies in sight. It can be turned off
- **Jett**, with her four abilities
- **A main menu** as the one of the game, with its music: lobby, queue, the choice of the agent in 3D, both teams, missions, career, collection and store. It stays on your Mac
- **Ranks**, from Iron to Radiant: five placement matches, and then every match you find from the lobby moves your rating. Better bots give more
- **Every gun buddy**, which swings from your weapons
- **Rhythm mode**: orbs to shoot, to the music of a video.

## Install

You need a Mac with Apple silicon, macOS 14 or newer and **50 GB free**.

```sh
softwareupdate --install-rosetta        # once, if you never did
xcode-select --install                  # the same
brew install zstd                       # needs Homebrew: https://brew.sh

git clone https://github.com/20ch/Val-Macos.git ~/Games/Val-Macos
cd ~/Games/Val-Macos
mac/install.sh
```

Keep it out of iCloud Drive. The script stops once to ask for the key: write it in `.env` and run it again.

| In `.env` | |
| --- | --- |
| `VAL_AES_KEY` | The key of the packages of VALORANT, for its current version: `0x` and 64 hexadecimal digits. This project does not provide it |
| `VAL_MAPPINGS` | Leave it as it is: the script downloads the right ones |

Then open **Val-Macos** in Applications. The first time, it reads the map, the weapons and the sounds, which takes about a minute.

The script can be stopped and run again at any time, and goes on from where it was. Everything stays in this folder, except
`/Applications/Val-Macos.app`; to uninstall, delete both.

## Play

| Key | | Key | |
| --- | --- | --- | --- |
| `B` | Buy menu | `C` | Smoke, hold to bend it |
| `Esc` | Match, Collection and settings | `Q` | Updraft |
| `F5` | Start the drill again | `E` | Tailwind, and again to dash |
| `F` | Use a door | `X` | Blade Storm |
| `Y` | Inspect the weapon | `Space` | Jump, hold to glide |
| `Tab` | Scoreboard | `4` | Hold to defuse |
| `Enter` | Chat, with everything that was said | `G` | Plant the spike, in the editor |

They can be changed in the Controls page.

- **Skins:** Collection, in the main menu or with `Esc`. A new skin takes a few seconds the first time. All of them at once take about
  20 GB: what the variants of a skin have in common is kept only once, compressed.
- **Maps:** Ascent opens first, and the other twelve are read from your VALORANT while the menu is open, in a minute or two: 5 GB. After them comes how each agent is chosen, another gigabyte. `F` takes a rope
  or a zipline, looking up or down chooses the way, and `F` or a jump lets go.
- **Sprays:** `T` paints the last one, and holding it opens the wheel. They are chosen in the Collection.
- **Ready drills:** `PLAY`, `CHANGE DRILL`, by site, and then `START`. `CHANGE MODE` has the deathmatch. In a match, `Esc`. Rhythm and the skins range are in the same page. *Main take*, *Site execute*, *Through Tree*, *Post plant*, *Operators*, *Pistol round*... The bots hold real
  angles, and each round draws some of them: they peek, walk out, jump or crouch, hear your steps, fall back and, after the plant, come to defuse.
- **Your own drill:** choose *Walk the map*, press `Esc` and open the editor in the Match page. Place the bots, say where they look and where they
  come out, and mark where you start.
- **Your own song:** in the Rhythm mode, press *New song from a video* and choose an MP4 with music, such as a music video. The orbs are placed by
  themselves, from what it hears: shoot the taps on time and keep firing on the holds. Move them in the editor, or just play. *Show the Video* puts the video behind them.
- **If it stutters:** lower the resolution in the Video page.

Your settings, drills and songs are in `play/settings.ini`, `drills/` and `beatmaps/`.

## Update

```sh
cd ~/Games/Val-Macos && git pull && mac/install.sh
```

Do the same after a patch of VALORANT. Only what changed is downloaded, with the new mappings. Some patches change the key: the script
says so, and then it goes in `.env`.

## How it works

```
Val-Macos.app ─▶ Wine + Game Porting Toolkit ─▶ the game, in C++ and Direct3D 11
                                                  │  asks for a map, a weapon, a skin
                                                  ▼
  valorant/  ─▶ the extractor, native on Apple silicon ─▶ data/
```

The game is a Windows program, and the Game Porting Toolkit of Apple turns its Direct3D 11 into Metal. What reads the files of VALORANT runs
directly on the Mac. The files come from the same public servers as the ones of the Riot Client, and are only read.

| Folder | |
| --- | --- |
| `src/engine`, `src/game`, `src/app` | Video, sound and collision; weapons, bots and modes; menus and main loop |
| `tools/extractor` | Reads the files of VALORANT |
| `mac` | Everything that is only for the Mac: installer, launcher, bridge and downloads |
| `tests` | Automatic tests, run by GitHub on every change |

More in [Architecture](docs/ARCHITECTURE.md), [Testing](docs/TESTING.md), [Adding an agent](docs/NEW_AGENT.md),
[Adding a mode](docs/NEW_MODE.md) and [Beatmaps](docs/BEATMAPS.md).

## Problems

| | |
| --- | --- |
| *SOMETHING IS MISSING* when it opens | `Enter` tries again. The reason is in the last lines of `data/setup*.log` |
| The key does not open the files | It is from another version of VALORANT |
| It does not open at all | Look at `build/last-run.log`. Some antivirus programs put files of Wine in quarantine |
| *macOS cannot read this video* | Songs play what QuickTime plays: MP4, M4V and MOV. Convert MKV, WebM or AVI first |
| The view stops turning at the edge of the screen | Fixed in 1.02.00: the cursor stays in the middle while you play |
| The orbs are late or early | *Timing Offset*, in the settings of the `Esc` menu: a few milliseconds, or more with Bluetooth headphones |

## What never goes here

The key, the mappings and everything read from VALORANT stay on your computer: git ignores them, and a check stops a push that has any of them.
Do not send them to anyone, not even in an issue.

## Credits

Val-Macos is built on **[ValEngine](https://github.com/koalabrezo/ValEngine)** 1.14.02, by **[koalabrezo](https://github.com/koalabrezo)**.
The engine, the game, its modes and the extractor are that work. Thank you.

Changed here, since January 2027: the native extractor and the bridge to it, the installer, the launcher and the downloads for macOS, the build, the name, the
logo and this documentation. The updater of Windows is off.

It also stands on [CUE4Parse](https://github.com/FabianFG/CUE4Parse), [Dear ImGui](https://github.com/ocornut/imgui), [Wine](https://www.winehq.org) and
the [builds of Gcenx](https://github.com/Gcenx/game-porting-toolkit). The whole list is in [THIRD_PARTY.md](THIRD_PARTY.md).

## License

[GNU GPL 3.0](LICENSE), the same as the original.

A free project made by fans, not affiliated with Riot Games nor endorsed by it. VALORANT and everything read from it belong to Riot Games,
whose terms do not allow extracting its files: use it at your own discretion.
