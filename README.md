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

You need a Mac with Apple silicon, macOS 14 or newer and **50 GB free**. Paste this in Terminal:

```sh
curl -fsSL https://raw.githubusercontent.com/20ch/Val-Macos/main/mac/install.sh | zsh
```

**Val-Macos** opens, and its window does the rest:

1. Paste the **AES key** of the current version of VALORANT: `0x` and 64 hexadecimal digits. This project does not provide it.
2. Press **START**. The key is tried first, and then the files of VALORANT are downloaded: 32 GB, once. It can be paused or closed, and goes on from
   where it was.
3. Press **PLAY**. The first time, it reads the maps, the weapons and the sounds, which takes about a minute.

There is nothing else to install: no Wine, no Rosetta, no Homebrew.

<details>
<summary>Without Terminal</summary>

Download `Val-Macos-mac.zip` from the [last release](https://github.com/20ch/Val-Macos/releases/latest), open it and move the application to Applications. macOS
does not know who made it, so the first time it says it cannot be opened: go to System Settings, Privacy & Security, and press *Open Anyway*.

</details>

**Coming from a version before 2.00?** The same line, or `git pull && mac/install.sh`. Your files, settings, rank and drills are used where they are, and nothing is
downloaded again.

To uninstall, delete `Val-Macos` from Applications and `~/Library/Application Support/Val-Macos`.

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

Your settings, drills and songs are in `~/Library/Application Support/Val-Macos`, or in the folder of before if you come from an older version.

## Update

Val-Macos updates by itself: a new version is downloaded while you play, and opens the next time, or right away with *Update and restart* in the lobby.

After a patch of VALORANT, hold **Option** (⌥) while Val-Macos opens, and press *Check for new files*. Only what changed is downloaded. Some patches change the
key: the window says so and asks for the new one.

## How it works

```
Val-Macos.app ─▶ the game, in C++ and Direct3D 11 ─▶ DXMT ─▶ Metal
                   │  asks for a map, a weapon, a skin
                   ▼
  valorant/ ─▶ the extractor ─▶ data/
```

Everything in it runs on Apple silicon. The game draws with Direct3D 11, which [DXMT](https://github.com/3Shain/dxmt) turns into Metal, with the window, the sound, the
mouse and the keyboard of macOS. The files of VALORANT come from the same public servers as the ones of the Riot Client, and are only read.

| Folder | |
| --- | --- |
| `src/engine`, `src/game`, `src/app` | Video, sound and collision; weapons, bots and modes; menus and main loop |
| `tools/extractor` | Reads the files of VALORANT |
| `src/platform/mac` | What macOS does in the place of Windows: window, sound, launcher and updates |
| `mac` | The installer, and `mac/build.sh`, which builds the application |
| `tests` | Automatic tests, run by GitHub on every change |

More in [Architecture](docs/ARCHITECTURE.md), [Testing](docs/TESTING.md), [Adding an agent](docs/NEW_AGENT.md),
[Adding a mode](docs/NEW_MODE.md) and [Beatmaps](docs/BEATMAPS.md).

## Problems

| | |
| --- | --- |
| *SOMETHING IS MISSING* when it opens | `Enter` tries again. The reason is in the last lines of `data/setup*.log` |
| *This key does not open VALORANT* | It is from another version of VALORANT |
| *Val-Macos cannot be opened* | It was downloaded with a browser: System Settings, Privacy & Security, *Open Anyway*. With the line of [Install](#install) this does not happen |
| *macOS cannot read this video* | Songs play what QuickTime plays: MP4, M4V and MOV. Convert MKV, WebM or AVI first |
| The orbs are late or early | *Timing Offset*, in the settings of the `Esc` menu: a few milliseconds, or more with Bluetooth headphones |

## What never goes here

The key, the mappings and everything read from VALORANT stay on your computer: git ignores them, and a check stops a push that has any of them.
Do not send them to anyone, not even in an issue.

## Credits

Val-Macos is built on **[ValEngine](https://github.com/koalabrezo/ValEngine)** 1.14.02, by **[koalabrezo](https://github.com/koalabrezo)**.
The engine, the game, its modes and the extractor are that work. Thank you.

Changed here, since January 2027: the native version for macOS, with its window, sound, launcher, downloads and updates, the native
extractor, the build, the name, the logo and this documentation.

It also stands on [CUE4Parse](https://github.com/FabianFG/CUE4Parse), [Dear ImGui](https://github.com/ocornut/imgui) and [DXMT](https://github.com/3Shain/dxmt). The whole list is in [THIRD_PARTY.md](THIRD_PARTY.md).

## License

[GNU GPL 3.0](LICENSE), the same as the original.

A free project made by fans, not affiliated with Riot Games nor endorsed by it. VALORANT and everything read from it belong to Riot Games,
whose terms do not allow extracting its files: use it at your own discretion.
