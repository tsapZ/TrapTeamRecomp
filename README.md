<div align="center">

<img src=".github/images/banner.png" alt="Skylanders: Trap Team, recompiled" width="100%">

<p>
<a href="https://github.com/tsapZ/TrapTeamRecomp/releases"><img src=".github/images/download.png" alt="Download for Windows" width="300" height="56"></a>
</p>

<p>
<a href="https://github.com/tsapZ/TrapTeamRecomp/releases"><img src="https://img.shields.io/github/downloads/tsapZ/TrapTeamRecomp/total?label=downloads&labelColor=22315e&color=f2c14e" alt="Downloads"></a>
<a href="https://github.com/tsapZ/TrapTeamRecomp/releases"><img src="https://img.shields.io/github/v/release/tsapZ/TrapTeamRecomp?include_prereleases&label=version&labelColor=22315e&color=f2c14e" alt="Latest version"></a>
<a href="https://github.com/tsapZ/TrapTeamRecomp/issues"><img src="https://img.shields.io/github/issues-raw/tsapZ/TrapTeamRecomp?label=open%20issues&labelColor=22315e&color=f2c14e" alt="Open issues"></a>
<a href="https://github.com/tsapZ/TrapTeamRecomp/issues?q=is%3Aissue%20state%3Aclosed"><img src="https://img.shields.io/github/issues-closed-raw/tsapZ/TrapTeamRecomp?label=closed%20issues&labelColor=22315e&color=f2c14e" alt="Closed issues"></a>
<a href="https://github.com/tsapZ/TrapTeamRecomp/commits/main"><img src="https://img.shields.io/github/commit-activity/m/tsapZ/TrapTeamRecomp?label=commits&labelColor=22315e&color=f2c14e" alt="Commits per month"></a>
</p>

<p>
<sub><a href="https://github.com/tsapZ/SkylandersCoreOfLight">Core of Light</a> (the launcher for all six) · <a href="#questions-people-ask">Questions</a> · <a href="#getting-started">Getting started</a> · <a href="#which-disc">Which disc</a> · <a href="#help">Help</a> · <a href="https://github.com/tsapZ/TrapTeamRecomp/issues/new/choose">Report a problem</a></sub>
</p>

</div>

<br>

> [!IMPORTANT]
> **Made for myself, with AI.** This is a personal project: I wanted to play my own Skylanders on PC, and I share it
> in case someone else wants that too. **Almost all of the code was written by Claude, an AI**; I decided what to
> build, tested it and played. More in [How it was made](#how-it-was-made).

**Skylanders: Trap Team** (Xbox 360, 2014) as a native Windows game: your real portal and figures or none at all, a controller, up to 3x the
console's resolution, 60 FPS, traps and villains, no emulator. You bring your own copy of the game;
nothing of it comes with this project.

> Unofficial fan project. Not affiliated with or endorsed by Activision or Toys for Bob.

## Questions people ask

**Can I use my real portal and figures?** Yes. Plug it in: the game finds it by itself (F4 > Portal is *Automatic*), reads your figures and saves their progress on them, as on the console, and the portal menu still has the figures you don't own. Every figure you put on gets a backup file. *Real portal only* leaves the menu out. The PS3, Wii and PC portals work as they are, the wireless Spyro's Adventure portal too (plug in its USB receiver), also with the WinUSB driver a Dolphin or Cemu setup gives them; an Xbox 360 portal needs another driver first: open [Zadig](https://zadig.akeo.ie), *Options* > *List All Devices*, pick *Spyro Portal* (check the name, another device would stop working), choose WinUSB and press *Install Driver*. For traps you need a Traptanium portal (the Xbox 360 one was tested by a player). Xbox One portals don't work yet. If yours doesn't work, F4 > Game > *Report a problem*: its log says what the game saw.

**Can I play without figures?** Yes: without a real portal, a menu with every figure opens when the game asks for a Skylander. Their progress is kept in files in `Documents\Skylanders\Figures`, and one button swaps back to the Skylander you played before.

**Can I play with a friend?** Yes, two players on one PC, as on the console: the second player opens the portal menu on their controller (Guide, or Back + Start) and puts their Skylander on. L3 + R3 sorts out which controller plays which player. Over the internet it works with [Core of Light](https://github.com/tsapZ/SkylandersCoreOfLight), as a beta.

**How do traps and villains work without the toys?** Through the portal menu too: when the game wants a trap, the menu opens on the right element, and the villain vault and swapping villains in work as on the console.

**Which game do I need? Does my Wii or PS3 copy work?** Your own copy of Trap Team on Xbox 360: the European, USA or Latin American Xbox 360 disc ([which ones exactly](#which-disc)), as an ISO or an extracted folder. The setup takes the game's data from it; nothing of the game comes with this. Wii, PS3 and other versions are different programs and don't work.

**Is this an emulator?** No. The game's code is recompiled into a Windows program, so it runs natively: higher resolutions, 60 FPS and more, a settings menu, the portal menu. Emulators like Dolphin or Xenia run the original game instead; both are fine ways to play.

**Does it run on Linux, Steam Deck, Mac or Android handhelds?** It's made for Windows (64-bit) and tested there most. Linux x86-64 gets its own tarball with each release (unpack it and run `./linux-setup.sh <your ISO>`); ARM64 Linux (a Steam Frame, for example) builds from source and is less tested. Wine / Proton may work but isn't tested much; Mac and Android aren't supported.

**Is it safe?** All of the source is here on GitHub. The setup isn't signed, so Windows may warn before it runs ([what to click](#getting-started)).

**Was AI used?** Yes, almost all of the code was written with Claude; see [How it was made](#how-it-was-made).

## Getting started

**Before you start:** the game has to get from your disc onto the PC. A PC drive can't read it, an Xbox 360 can:
[how it works](https://github.com/tsapZ/SkylandersCoreOfLight#help). An ISO is one file with everything on the disc in it.

**The easy way:** install [Core of Light](https://github.com/tsapZ/SkylandersCoreOfLight/releases)
and show it your disc. It downloads this game, sets it up and keeps it up to date, and does the same
for the other five games.

**On its own:**

1. Download `TrapTeamRecompSetup-<version>.exe` from the [Releases](https://github.com/tsapZ/TrapTeamRecomp/releases) page.
2. Run it and pick your disc, as an ISO file or an extracted folder. It checks the version and takes
   what it needs.
3. Start the game from the desktop or the Start menu.

What you need:

- Windows 10 or 11 (64-bit) and a graphics card with DirectX 12
- your own Xbox 360 disc of the game ([which one](#which-disc))
- about 8 GB of free space. The game runs from its own copy, you don't need the ISO for playing afterwards
- a controller (Xbox or compatible); keyboard and mouse work too. A real Portal of Power is optional.

Tested on a Ryzen 5 5600 with a Radeon RX 6800 XT (32 GB RAM, Windows 11): a steady 60 FPS at 2x (1440p). Without the frame cap the hub runs at about 133 FPS at 2x, with *Base resolution* on *Full*.

The setup isn't signed, so Windows may say "Windows protected your PC": click **More info**, then
**Run anyway**. No admin rights needed.

No **Run anyway** there? Then it is Windows 11's Smart App Control. It blocks every program without a paid
signature, this one too. The game only runs with it turned off (Windows Security > App & browser control), and Windows
may only let you turn it on again after a reset, so that is your call.

Windows took a file away? New programs without a signature get such false alarms now and then. Windows Security >
*Protection history* > the entry > *Actions* > *Restore*.

<br>

## What you get

- **A sharper picture:** 1x, 2x or 3x the console's 720p, the 3D scene drawn at the full 720p instead
  of the console's smaller size, sharpening (AMD CAS, or FSR 1 when the window is bigger) and 16x
  texture filtering, with the presets *Fastest*, *Performance*, *Full HD*, *Quality*, *Best* and *As on the console*.
  Glow (bloom) can be turned down, and motion blur starts off.
- **60 FPS**, or 30 as on the console, or 144 and more. The game keeps its normal speed.
- **Ultrawide:** a wider window shows more to the sides, and the HUD moves out to the edges.
- **No portal needed:** when the game asks for a Skylander, a menu with every figure opens by itself,
  in the game's own look. A real USB portal works too, or both at once.
- **Traps without the trap slot:** when the game wants a trap, the menu opens on the right element.
  A caught villain talks from your PC's speakers, as from the Traptanium portal.
- **Your figures keep their progress** (level, gold, hats, upgrades) in files you can back up, and
  each one is backed up before the game first saves over it: the portal menu puts an older version back.
- **Quick swap:** Back + X (F2) puts the Skylander you played before back on the portal.
- **Game modes:** in a *Soul Gem run* you start with the starters and unlock the others, in *Nuzlocke* a Skylander
  that falls is gone for the whole run, and in a *Challenge* you set your own rules. Portal menu > Start > *Game mode*.
- **A shorter Skylander intro** when a figure comes in, if you like (in the settings).
- **Skip any movie:** Start ends the movie that is playing (F4 > Game: off, or A instead).
- **A settings menu** in the game ([every setting explained](docs/settings.md)): graphics, frame rate, language, portal, controls, and *Extras*
  (no health loss, full gold, always crit, elemental power everywhere, gold and XP multipliers; off by
  default, and *Show cheats* hides the lot).
- **Achievements.**
- **A Discord status:** the game, your Skylander and the level, while the Discord app runs. F4 > Game turns it off.
- **HD texture packs** work too ([how](https://github.com/tsapZ/SwapForceRecomp/blob/main/docs/texture-packs.md)).
- **Languages:** the game in the ones on your disc ([which disc](#which-disc)).
  My menus (settings, portal menu, launcher) come in twelve: English, German, French, Italian, Spanish, Dutch, Portuguese (Brazil), Polish, Swedish, Danish, Norwegian and Finnish.

<img src=".github/images/settings.png" alt="The game's settings in Core of Light">

<sub>Its settings in Core of Light, the same pages as in the game's own menu (F4). The game's own pictures aren't shown here: they're Activision's.</sub>

<br>

## Controls

The game plays as it always did. On top of that:

| | Controller | Keyboard |
|---|---|---|
| Portal menu (put figures and traps on) | Guide, or Back + Start | F6 |
| Take figures off | Back + Y | F5 |
| Back to the Skylander before | Back + X | F2 |
| Settings | Back + RB | F4 |
| Achievements | in the settings, under Game | F7 |
| Which controller plays which player | L3 + R3 | F9 |

Without a controller: WASD walks, Space is A, Backspace is B, Enter is Start. All keys are on the settings menu's
*Keyboard* page (F4), where you can change them.
[What every setting does](docs/settings.md).

<br>

## How far it is

Players have come as far as Chapter 17 of 18, with traps and villains. In automated test runs all 23
story levels load without a crash, and so does the Academy. If something breaks, please [tell
me](https://github.com/tsapZ/TrapTeamRecomp/issues/new/choose).

**What's tested** (as of 2026-12-27):

| | |
|---|---|
| Every story level loads | all 23, by script, last on 2026-12-15 |
| Played by hand | by players up to Chapter 17 of 18 |
| Real USB portal | works for players: Traptanium portals (PlayStation and Xbox 360), older ones for figures without traps |
| Traps | by players, in the portal menu and on a real Traptanium portal |
| Two players | player 2 joins, by script |
| Graphics | D3D12 and Vulkan, by script |

**Played further than that?** Your save helps: my test runs start from real saves, and a late one lets me test the later chapters. [How to share it](https://github.com/tsapZ/SkylandersCoreOfLight/discussions/179).

What's being worked on, for all six games and the launcher: the [roadmap
board](https://github.com/users/tsapZ/projects/1). Questions and ideas:
[Discord](https://discord.gg/H86sdTmWG7) or [Discussions](https://github.com/tsapZ/SkylandersCoreOfLight/discussions). Known bugs and the details:
[docs/STATUS.md](docs/STATUS.md).

<br>

## Help

**The setup says it's the wrong disc.** This port is made for one version of the game (see
[Which disc](#which-disc)). If you have another one, open an issue with the message (it names the disc's title, region and hash).

**It runs slowly.** Press F4, go to Graphics and pick the preset *Performance*, or *Fastest* on a laptop without its own graphics card.

**Voices are missing with headphones.** Set F4 > Game > *Sound output* to *Stereo*. That's how the game starts; *Automatic* sends surround sound when Windows is set up for 5.1 or 7.1, and headphones don't play the center channel with the voices.

**Where are my saves and figures?** Saves in `Documents\Skylanders\Trap Team`, figures in
`Documents\Skylanders\Figures` (shared by all six games). Core of Light can export all of it for a
new PC.

**Why are there no screenshots of the game?** They'd show its artwork, which belongs to Activision. The picture above is its settings page in Core of Light, the banner our own drawing.

## Which disc

| Disc | Languages | |
|---|---|---|
| Skylanders - Trap Team (Europe) (En,De) | English, German | the disc this port is made for |
| Skylanders - Trap Team (Europe) (Es,It) | Spanish, Italian | same code: works |
| Skylanders - Trap Team (Europe) (Fr,Nl) | French, Dutch | same code: works |
| Skylanders - Trap Team (USA) (En,Fr) | English, French | same code: works |
| Skylanders - Trap Team (Latin America) (En,Es,Pt) | English, Spanish, Portuguese | same code: works |

The port is made for the European English / German disc (PAL, title `41560911`). Its SHA-256 is in
[docs/game/default.xex.sha256](docs/game/default.xex.sha256); the setup, the game and the launcher
check it. Another pressing with the same code works as well: they also compare the code part of the file ([docs/game/default.xex.code](docs/game/default.xex.code)). The discs marked "same code" above were checked that way (their `default.xex`); a disc that isn't in the table and is refused is worth an issue.

### The title update

The Xbox 360 title update changes the game's code and some of its data, so it comes with its own exe,
`trapteamrecompiled_update`, next to the normal one. It works with the USA disc only: that is the
update the port is made for.

1. Get the update's files from your own console (the title update package for the USA disc).
2. Put them, extracted, into a folder `update` next to `rom`: `update\default.xexp` and
   `update\patch.iga`. Not into `rom`.
3. Start the game as always. It sees the update and starts the update's exe by itself.

With the update the game keeps its saves in its own folder, `Trap Team Update` next to `Trap Team`
(with a data folder of your own, such as a Core of Light profile, the same name plus ` Update` next to
it). The first start copies your saves over once, so your saves without the update stay as they are.
Take the `update` folder away to play without the update again.

## Reporting a problem

Open an [issue](https://github.com/tsapZ/TrapTeamRecomp/issues/new/choose) with the **Problem** form:
what you did and what happened. It helps a lot to attach a report: press **F12** right where it
happens, then F4 > Game > **Report a problem**. That's one ZIP on your desktop with the latest logs,
your settings and pictures of the last 20 seconds; your Windows user name is taken out of the texts. Drag it in as it is.
If the game doesn't start any more, Core of Light makes a report without pictures, a text file: its
settings (**LB**) > **Updates and help** > **Report a problem**.

<br>

## Why this exists

I wanted to play the Xbox 360 Skylanders games on my PC with just a controller, no emulator, and
with a nicer picture. That's really all it is: a private fan project. It's public in case someone
else wants the same.

## How it was made

To be upfront about it: almost all of the code here was written by [Claude](https://claude.ai) in
Claude Code, the recompile setup, the fixes, the portal menu, the launcher and the installer, and
most of the docs too. I decided what to build, said what was broken and played the games a lot. If
AI-made projects aren't your thing, that's fair.

<br>

## For developers

The game's Xbox 360 code is recompiled to C++ with [ReXGlue](https://github.com/rexglue/rexglue-sdk) and
built for the host (x86-64 or ARM64; no CPU emulation); on Windows the graphics go through Xenia's
D3D12 path, on Linux through Vulkan. This repository holds only our own code: the recompiled game
code is made on your PC from your disc's `default.xex` when you build.

Building needs Windows, Visual Studio 2022 (C++ workload and C++ Clang tools), CMake, Ninja, just,
Git and Python 3, and the extracted disc in `rom/` ([rom/README.md](rom/README.md)). Steps:
[docs/development.md](docs/development.md), then `just play-release`. `just package-installer` builds
the setup. All docs: [docs/README.md](docs/README.md).

The banner and the button at the top are drawn by Core of Light's [`tools/make_banner.ps1`](https://github.com/tsapZ/SkylandersCoreOfLight/blob/main/tools/make_banner.ps1).

## Credits

- **The players** who report bugs and bring ideas: many of them are in the games now. Who brought
  what: [Made with the players](https://tsapz.github.io/#community).
- **[GiantsRecomp](https://github.com/tsapZ/GiantsRecomp)**, **[SSARecomp](https://github.com/tsapZ/SSARecomp)**
  and **[SwapForceRecomp](https://github.com/tsapZ/SwapForceRecomp)**: this project is scaffolded
  from them; app, portal, menus and tooling come from there.
- **[GiantsRecomp by TheBiemGamer](https://github.com/TheBiemGamer/GiantsRecomp)** brought
  Skylanders Giants to PC first and is the template these ports started from.
- **[ReXGlue](https://github.com/rexglue/rexglue-sdk)**, the static recompilation SDK, here in a
  fork with our fixes on top.
- **[skylanders-portal](https://github.com/TheBiemGamer/skylanders-portal)** by TheBiemGamer:
  the portal (software and USB), its overlay and the figure catalog, here in a fork with the
  shared portal and settings menus on top.
- **[mitch030504](https://github.com/mitch030504)**: the native Vulkan renderer (*New Vulkan* in the settings),
  added to the SDK in [this pull request](https://github.com/tsapZ/rexglue-sdk/pull/4), with our later changes on
  top; also the Linux port.
- **[morpheus284](https://github.com/morpheus284)**: the stone frame around the menus, cut from his Core of
  Light artwork, and the banner at the top, made from it (CC BY 4.0).
- **[Laytonator2](https://github.com/Laytonator2)**: the PlayStation button prompts, drawn in the PS3's
  style (CC BY 4.0).
- **[CassetteMan897](https://github.com/CassetteMan897)**: help with the title updates.
- Figure save-data decoding builds on public reverse-engineering of the Skylanders NFC format,
  among others **[SkyReader](https://github.com/reedstrm/SkyReader)**.
- **[extract-xiso](https://github.com/XboxDev/extract-xiso)** is included (prebuilt, unmodified)
  for the installer (`installer/extract-xiso.LICENSE.txt`).

Skylanders is a trademark of Activision. This project is not affiliated with or endorsed by
Activision.

## License

The code and documentation in this repository are released under the [MIT license](LICENSE). That
doesn't cover the game or its data, which you need to own and supply yourself, or the third-party
components in `thirdparty/`, which keep their own licenses.
