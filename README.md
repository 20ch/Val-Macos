<div align="center">

<img src="assets/readme/banner.png" alt="Val-Macos, the aim and skins trainer, native on your Mac">

<br>

[![Build](https://img.shields.io/github/actions/workflow/status/20ch/Val-Macos/build.yml?branch=main&style=for-the-badge&label=build&labelColor=0f1923&color=24c8a0)](https://github.com/20ch/Val-Macos/actions/workflows/build.yml)
[![Version](https://img.shields.io/github/v/release/20ch/Val-Macos?style=for-the-badge&label=version&labelColor=0f1923&color=ff4655)](https://github.com/20ch/Val-Macos/releases/latest)
![macOS 14 or newer](https://img.shields.io/badge/macOS-14%2B-ece8e1?style=for-the-badge&logo=apple&logoColor=ece8e1&labelColor=0f1923)
![Apple silicon](https://img.shields.io/badge/Apple-silicon-ece8e1?style=for-the-badge&labelColor=0f1923)

**[Install](#install)** · **[What is in it](#what-is-in-it)** · **[Play](#play)** · **[Updates](#updates)** · **[Problems](#problems)** · **[For developers](#for-developers)**

</div>

## Install

Paste this in Terminal:

```sh
curl -fsSL https://raw.githubusercontent.com/20ch/Val-Macos/main/mac/install.sh | zsh
```

<table>
<tr>
<td width="52%">

**1.** Paste your **AES key**, the one of the current version of VALORANT: `0x` and 64 hexadecimal digits. This project does not provide it.

**2.** Press **START**. The key is tried first, and then the files of the game come from the servers of Riot: 32 GB, once. Pause it or close it whenever you want.

**3.** Press **PLAY**. The first time, the game gets ready in about a minute.

</td>
<td width="48%">

<img src="assets/readme/launcher.png" alt="The window of Val-Macos, asking for the key">

</td>
</tr>
</table>

You need a Mac with **Apple silicon**, **macOS 14** or newer and **50 GB free**. Nothing else has to be installed.

<details>
<summary><b>I prefer to download it</b></summary>
<br>

Take `Val-Macos-mac.zip` from the [last release](https://github.com/20ch/Val-Macos/releases/latest), open it and move Val-Macos to Applications.

The application is not signed with an account of Apple, so the first time macOS says that it cannot be opened: go to **System Settings → Privacy & Security** and press
**Open Anyway**. With the line of Terminal this does not happen.

</details>

<details>
<summary><b>I had Val-Macos before 2.00, with Wine</b></summary>
<br>

Use the same line, or `git pull && mac/install.sh` in its folder. Your files, settings, rank and drills are used where they are, and nothing is downloaded again.

</details>

<details>
<summary><b>I want to remove it</b></summary>
<br>

Delete Val-Macos from Applications, and the folder `~/Library/Application Support/Val-Macos`, where everything else is.

</details>

## What is in it

<table>
<tr>
<td width="50%"><img src="assets/readme/fight.jpg" alt="A headshot with the Elderflame Vandal on Ascent"></td>
<td width="50%"><img src="assets/readme/collection.jpg" alt="The Elderflame Vandal in the Collection, with its variants and levels"></td>
</tr>
<tr>
<td><b>Fights</b><br>Up to 13 bots that peek, listen, remember and trade. Deathmatch on any map, Spike 5v5 with four bots at your side, and one against one in the Skirmish. Once out, you watch through the eyes of your squad.</td>
<td><b>Every weapon and skin</b><br>With all their variants and levels: animations, sounds, effects, kill banners, finishers and gun buddies.</td>
</tr>
<tr>
<td><img src="assets/readme/agents.jpg" alt="Jett in the choice of the agent"></td>
<td><img src="assets/readme/lobby.jpg" alt="The lobby"></td>
</tr>
<tr>
<td><b>All the agents</b><br>Chosen in 3D, with their animations and what they carry. Jett and Neon can be played with their four abilities.</td>
<td><b>The whole client</b><br>Lobby, queue, missions, career, store and ranks from Iron to Radiant. All of it stays on your Mac.</td>
</tr>
</table>

| | |
| --- | --- |
| **13 maps** | With their light, doors, glass, ropes, ziplines and the teleporters of Bind |
| **Spike 5v5** | Four bots with you against five: plant, defuse, sides that change after 12 rounds, first to 13. Your squad covers you and goes to the site you choose, and you watch it once you are out |
| **Skirmish** | One against one in five arenas that are never quite the same, first to 10, against bots of the rank you choose |
| **200+ drills** | Takes, executes, retakes, post plants, operators, pistol rounds and sites to hold |
| **Drill editor** | Make your own, attack or defense, with or without the spike, and share them with a code |
| **Rhythm mode** | Orbs to shoot, placed by themselves on the music of any video |
| **Minimap** | Names of the places, what you see and the enemies in sight. It can be turned off |
| **Sprays** | On any wall, with their wheel |

## Play

<table>
<tr><th>Match</th><th>Abilities</th><th>Screens</th></tr>
<tr>
<td valign="top">

`F` door, rope or zipline<br>
`Y` inspect the weapon<br>
`T` spray, hold for the wheel<br>
`4` hold to plant or defuse; elsewhere, drop the spike<br>
`F5` start the drill again

</td>
<td valign="top">

**Jett**<br>
`C` smoke, hold to bend it<br>
`Q` updraft<br>
`E` tailwind, and again to dash<br>
`X` blade storm<br>
`Space` jump, hold to glide

**Neon**<br>
`C` fast lane<br>
`Q` relay bolt<br>
`E` high gear, and alt fire to slide<br>
`X` overdrive

</td>
<td valign="top">

`B` buy menu<br>
`Esc` match, collection, settings<br>
`Tab` scoreboard<br>
`Enter` chat<br>
`G` plant the spike, in the editor

</td>
</tr>
</table>

All of them can be changed in **Settings → Controls**.

<details>
<summary><b>Drills, and how to make yours</b></summary>
<br>

**Ready ones:** `PLAY`, `CHANGE DRILL`, choose the site and `START`. The bots hold real angles, and each round draws some of them: they walk out, jump, crouch, hear your steps, fall
back and, after the plant, come to defuse.

**Yours:** choose *Walk the map*, press `Esc` and open the editor in the Match page. Place the bots, say where they look and where they come out, and mark where you start.

</details>

<details>
<summary><b>Songs of the rhythm mode</b></summary>
<br>

Press *New song from a video* and choose an MP4 with music. The orbs are placed from what it hears: shoot the taps on time and keep firing on the holds. Move them in the editor, or
just play. *Show the Video* puts the video behind them.

Orbs late or early? *Timing Offset*, in the settings of the `Esc` menu: a few milliseconds, or more with Bluetooth headphones.

</details>

<details>
<summary><b>What it takes on the disk</b></summary>
<br>

| | |
| --- | --- |
| Files of VALORANT | 32 GB |
| Maps and agents, read while the menu is open the first time | 6 GB |
| Each skin, when you first use it | A few MB and a few seconds. All of them: about 20 GB |

</details>

## Updates

**Val-Macos** updates by itself. A new version is downloaded while you play and opens the next time, or right away with *Update and restart* in the lobby.

**VALORANT** has a new version? Hold <kbd>⌥ Option</kbd> while Val-Macos opens, and press *Check for new files*. Only what changed is downloaded. If the key changed too, the window asks for
the new one.

## Problems

| What you see | What to do |
| --- | --- |
| *This key does not open VALORANT* | It is from another version: you need the one of the version written there |
| *It stopped*, or *Not enough space* | Press *Try again*: it goes on from where it was |
| *Something is missing* | `Enter` tries again. The reason is at the end of `data/setup*.log`, in the folder of Val-Macos |
| *Val-Macos cannot be opened* | **System Settings → Privacy & Security → Open Anyway** |
| *macOS cannot read this video* | Songs take MP4, M4V and MOV. Convert MKV, WebM or AVI first |
| It is not smooth | Lower the resolution in **Settings → Video** |

> [!IMPORTANT]
> Your key and everything read from VALORANT stay on your Mac. Do not send them to anyone, not even in an issue.

## For developers

```
Val-Macos.app ── the game, C++20 and Direct3D 11 ── DXMT ── Metal
                   │ asks for a map, a weapon, a skin
                   ▼
   valorant/ ── the extractor, C# ── data/
```

| Folder | |
| --- | --- |
| `src/engine` `src/game` `src/app` | Video, sound and collision · weapons, bots and modes · menus and main loop |
| `src/platform/mac` | Window, sound, launcher and updates of macOS |
| `tools/extractor` | Downloads the files of VALORANT, and reads them |
| `mac/build.sh` | Builds the application. GitHub runs it on every change, and publishes each version |
| `tests` | Automatic tests, also run by GitHub |

Read next: [Architecture](docs/ARCHITECTURE.md) · [Testing](docs/TESTING.md) · [Adding an agent](docs/NEW_AGENT.md) · [Adding a mode](docs/NEW_MODE.md) ·
[Beatmaps](docs/BEATMAPS.md)

## Credits

Val-Macos is built on **[ValEngine](https://github.com/koalabrezo/ValEngine)** 1.14.02, by **[koalabrezo](https://github.com/koalabrezo)**. The engine, the game, its modes and the
extractor are that work. Thank you.

Changed here, since January 2027: the native version for macOS, with its window, sound, launcher, downloads and updates, the native extractor, the build, the name, the logo and this
documentation.

It also stands on [CUE4Parse](https://github.com/FabianFG/CUE4Parse), [Dear ImGui](https://github.com/ocornut/imgui) and [DXMT](https://github.com/3Shain/dxmt). The whole list is in
[THIRD_PARTY.md](THIRD_PARTY.md).

<div align="center">
<br>

**[GNU GPL 3.0](LICENSE)**, the same as the original.

<sub>A free project made by fans, not affiliated with Riot Games nor endorsed by it. VALORANT and everything read from it belong to Riot Games,<br>whose terms do not allow extracting its
files: use it at your own discretion.</sub>

</div>
