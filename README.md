<p align="center"><img src="docs/banner.jpg" alt="Fight Night Champion Recompiled, native PC port" width="100%"></p>

<h1 align="center">Fight Night Champion Recompiled</h1>

<p align="center">A native Windows port of <b>Fight Night Champion</b> (Xbox 360, 2011), built from your own disc.</p>

<p align="center">
  <a href="https://github.com/zonehammer/fightnight-recomp/releases/latest"><img src="https://img.shields.io/github/v/release/zonehammer/fightnight-recomp?label=release&color=c8102e" alt="Latest release"></a>
  <a href="https://github.com/zonehammer/fightnight-recomp/actions/workflows/windows.yml"><img src="https://img.shields.io/github/actions/workflow/status/zonehammer/fightnight-recomp/windows.yml?branch=main&label=build" alt="Build status"></a>
  <img src="https://img.shields.io/badge/Windows-10%20%7C%2011-1d4fb8" alt="Windows 10 and 11">
  <a href="LICENSE"><img src="https://img.shields.io/badge/licence-MIT-d9b44a" alt="MIT licence"></a>
</p>

<p align="center">
  <a href="https://github.com/zonehammer/fightnight-recomp/releases/latest"><b>Download</b></a> ·
  <a href="#screenshots">Screenshots</a> ·
  <a href="#features">Features</a> ·
  <a href="#installing-windows-1011-64-bit">Installing</a> ·
  <a href="https://github.com/zonehammer/fightnight-recomp/issues">Report a problem</a>
</p>

<p align="center">
  <a href="https://ko-fi.com/zonehammer"><img src="docs/ko-fi.svg" alt="Brought back a favourite? These ports are free. If you're having fun, buy me a coffee and help fuel the next one: ko-fi.com/zonehammer" width="100%"></a>
</p>

> [!IMPORTANT]
> **This repository contains no game data.** You need your own copy of Fight Night Champion for
> Xbox 360 (title ID `45410915`). Setup extracts your disc and builds the game on your PC.

## Screenshots

**In the ring**

| | |
|:---:|:---:|
| <img src="docs/screenshots/prison.jpg" alt="The prison fight in Champion Mode"> | <img src="docs/screenshots/amateur.jpg" alt="An amateur fight"> |
| <img src="docs/screenshots/body-shot.jpg" alt="A professional fight"> | <img src="docs/screenshots/title-fight.jpg" alt="Squaring up in a championship arena"> |

**Fighter Lab: giant heads, in a real fight**

| | |
|:---:|:---:|
| <img src="docs/screenshots/fighter-lab-1.jpg" alt="A fighter with a giant head takes a punch"> | <img src="docs/screenshots/fighter-lab-2.jpg" alt="Another giant head, up close"> |

**Launcher**

| | |
|:---:|:---:|
| <img src="docs/screenshots/launcher-general.jpg" alt="Launcher, General page"> | <img src="docs/screenshots/launcher-graphics.jpg" alt="Launcher, Graphics page"> |
| <img src="docs/screenshots/launcher-performance.jpg" alt="Launcher, Performance page"> | <img src="docs/screenshots/launcher-lab.jpg" alt="Launcher, Fighter Lab"> |

**The F1 menu, over a fight**

| | |
|:---:|:---:|
| <img src="docs/screenshots/f1-lab.jpg" alt="F1 menu, Fighter Lab"> | <img src="docs/screenshots/f1-cheats.jpg" alt="F1 menu, Cheats page"> |
| <img src="docs/screenshots/f1-graphics.jpg" alt="F1 menu, Graphics page"> | <img src="docs/screenshots/f1-display.jpg" alt="F1 menu, Display page"> |

## Features

| | |
|---|---|
| **Bare Knuckle mode** | With your own Title Update #2 and the DLC it comes in |
| **Fighter Lab** | Change either fighter's body and stats far past the game's limits, during the fight. Ready-made fighters, and places to save your own |
| **Gore** | More cuts, bruises and blood, up to 16x. Off by default, with a warning first |
| **Frame rate** | 30 (the game's own) up to 360 FPS; the fights keep their right speed. 40 FPS for handhelds |
| **Resolution** | 720p, 1440p or 4K |
| **Picture** | SMAA and FXAA, AMD FSR and CAS, NVIDIA Image Scaling, 16x texture filtering, brightness, contrast, gamma and colour |
| **Controls** | Xbox, PlayStation (DualSense Edge too) and other controllers with rumble, or keyboard and mouse with your own key bindings |
| **Button prompts** | Xbox, PlayStation or keyboard / mouse, picked automatically or by you |
| **Launcher and F1 menu** | In the game's own style; both work with a controller (Back + Start opens the F1 menu) |
| **Cheats** | Infinite stamina and health, super punch, one-hit KO, weak opponent, no recovery, no blood stoppages and a faster round clock; off by default |
| **Handheld preset** | One press for ROG Ally-class PCs: 720p with FSR, 40 FPS, shaders built before play |
| **DLC** | Add your own packages from Setup or the launcher |
| **Saves** | Backed up when you start the game; import them from Xenia or another PC |
| **Achievements** | All of the game's own, with pop-ups |
| **Languages** | English, German and French |

F12 takes a screenshot, F6 steps through the frame rates, and holding **Back** on the pause menu quits to
the desktop.

## Status

**Playable.** Menus, Champion Mode, Legacy Mode, fights, saving and DLC work. It's still early, so please
[report](https://github.com/zonehammer/fightnight-recomp/issues) what you find, with `fightnight.log` (next to the game's exe).

The Linux / Steam Deck installer builds the disc's version only: it can't add the Title Update yet. EA's
online servers are gone, so there is no online play.

### What's new in 0.2.0

- **Bare Knuckle mode**, in Game Modes. It needs your own copies of Title Update #2 and the DLC
  that brings the mode (the Fight Night Legends Pack). Setup and the launcher now take a Title
  Update and build the game with it; without one you get the disc's version, as before.
- **Fighter Lab** (F1 and launcher): change either fighter's body and stats far past the game's
  limits. Size, head, neck, torso, arms, hands, legs and feet; power, toughness, stamina and
  recovery. Ready-made fighters, and places to save your own. It applies during the fight.
- **Gore**: more cuts, bruises and blood on the fighters, the canvas and in the air, up to 16x.
  Off unless you turn it on, and it asks first: it is far bloodier than the game.
- **No blood stoppages** (cheat): the referee doesn't stop the fight because of cuts.
- **Button prompts match your controller**: PlayStation symbols with a PlayStation controller,
  keys and mouse buttons with no controller, or pick one yourself.
- **New launcher and F1 menu**, in the style of the game's own menus. Both work with a controller.
- **The game's messages fit a PC**: "Online" for Xbox LIVE, and "device" for the console and its
  storage, in English, French and German.
- **Fixed a rare crash** a few seconds after starting.

<details>
<summary><b>Earlier versions</b></summary>

### What's new in 0.1.14

- **The F1 menu works with a controller:** hold **Back + Start** to open or close it. D-pad or left stick moves, A picks, B goes back or closes, LB / RB change tab.
- **DualSense Edge works:** controllers now go through SDL 2.30.
- **Cheats in the launcher:** a Cheats section with the same cheats and round clock as the F1 Cheats tab. Both save to `fightnight.ini`, as does the ROV option, now in the launcher too.
- The diagnostic keys (F3, F7-F10) only work with `FNC_DEBUG_KEYS=1` set.

### What's new in 0.1.13

- **No more automatic screenshots:** the game no longer saves a picture of the screen every 5 seconds next to the exe (several GB on some PCs, and a short hitch each time). You can delete the `frames` folder next to the game's exe.

### What's new in 0.1.12

- **Handheld preset** (launcher and F1) for ROG Ally-class PCs: 720p upscaled with AMD
  FSR, FXAA, 40 FPS, V-Sync on, shaders built before play. 40 FPS added to both frame
  rate lists.
- **Smooth 40 FPS on handhelds and TVs (frame pacing).** With V-Sync on and a frame rate that divides
  the screen's refresh rate (40 at 120 Hz, 30 or 60 at 60 Hz), every frame now stays on screen for the
  same time. Before, frames were shown for 2, 3 or 4 refreshes in turn, which looked choppy on
  fixed-refresh screens such as the ROG Ally X even at a steady 40 FPS.

### What's new in 0.1.11

- **Setup works on PCs that have LLVM installed** but not Visual Studio's C++ tools.

### What's new in 0.1.10

- **Much faster loading into fights**, most of all on Linux / Steam Deck / ROG Ally
  (Proton). The game's simulation thread could wait seconds at a time for a lock the
  render thread kept taking back; a waiting thread now gets its turn.
- **Fixed slow or stuck loading in 0.1.9**, caused by its network-wait change. The
  wait now wakes up when the game asks it to, so the CPU saving stays.

### What's new in 0.1.9

- **Models no longer break or turn see-through** until a restart: the GPU could keep
  drawing from out-of-date game memory.
- **Much lower CPU use.** A network wait returned at once instead of waiting and kept a
  whole core busy; idle game threads no longer spin either. Menus at 120 FPS: about 3.8
  cores down to about 2.4.

### What's new in 0.1.8

- **Round clock cheat** (F1 menu, Cheats tab, or `cheat_clock_speed` in
  `fightnight.ini`): the round clock runs 2x, 4x, 8x or 16x as fast. A 3-minute round
  takes about 2 minutes normally, 30 seconds at 4x and 8 seconds at 16x. Handy when a
  fight you lost has to be fought again.

### What's new in 0.1.7

- **A Fight Night Champion look.** The launcher, Setup and the F1 menu now match the
  game's own menus: dark panels, gold headings and the EA SPORTS red bar and buttons.
- **More cheats** in the F1 menu's Cheats tab (and `fightnight.ini`): infinite health,
  super punch (your punches do 4x damage), weak opponent (their stamina stays low) and
  no recovery (the opponent gets no health back, even between rounds), alongside
  infinite stamina and one-hit KO.

### What's new in 0.1.5

- **DLC now loads.** Added DLC was listed by the game but none of it opened: the
  runtime cut the packages' 42-character names to 41, so the game looked for folders
  that don't exist. Custom Legacy fighters using DLC items showed up black with no
  textures.
- **Custom fighters save and load again, with their skin.** The game checks the
  signature of its custom-boxer save ("Fight Night Champion Boxers") and the check
  always failed, so saving said "Unable to save", loading said "damaged" or "failed to
  load", and custom fighters were black in fights. Saving one also no longer crashes.

### What's new in 0.1.4

- **DLC.** The launcher's **Add DLC...** button takes your own Fight Night Champion DLC
  package files (copied from your Xbox 360's `Content` folder, or from a USB stick
  formatted on the console). Each one is checked and unpacked into
  `game\hdd\content\45410915\00000002`, and the game finds it the next time it starts.
  (Since 0.2.0, Title Update #2 can be used too: see Installing.)

### What's new in 0.1.3

- **Last Champion Mode fight fixed** (Isaac Frost): it started with an empty ring, no
  fighters and no ropes, only the referee, and the camera stuck on him. This has been
  there since 0.1.0 (the PS3 emulator RPCS3 had the same bug). The fighters' first
  update ran a moment before they were placed in their corners, and that broke their
  physics for the whole fight. The update now waits until they're placed.
- **Replay cache no longer grows forever.** The game clears its instant-replay cache at
  the start of each fight, and those deletes were ignored, so `game\hdd\cache` could reach
  many GB. They now go through. Only the cache is affected, never saves. You can delete
  the old `game\hdd\cache` folder to free the space; the game recreates it.
- **Script errors in the log**: errors from the game's Lua scripts, which a retail build
  never shows, are now written to `fightnight.log` ("Lua error").

### What's new in 0.1.2

- **Flicker on the fighters' neckline, chest and waist fixed.** The "Fast memory tracking"
  option let the graphics card draw the fighters from out-of-date copies of the game's
  data now and then. It's now always off in Fight Night and has been removed from the menu
  and `fightnight.ini`.
- **Dark rectangle on the ring floor fixed**, and the fighters' shadows are drawn again:
  the shadow pass was being skipped every frame since 0.1.1.
- **Shadow map read exactly as on the Xbox** (no smoothing of depth values), for slightly
  cleaner shadow edges.
- **Fixes from FNC Reborn**: vector multiply-add rounded like the Xbox, graphics memory
  ranges that no longer wrap round, and the game's 2x anti-aliasing set up the same way.

### What's new in 0.1.1

- **Camera turning to the crowd fixed** (the prison fight every time, other fights near the
  ropes now and then). The camera decides where to go from the game's visibility checks,
  which are now measured on your graphics card instead of given a fixed answer.
- **Depth kept at the Xbox's exact precision.** This costs some graphics card time; on
  lower-end PCs lower the resolution if the frame rate drops.
- **Fighter moving on their own after tabbing out fixed**: the mouse and keyboard only
  count while the game window is in front.
- **On-screen keyboard skipping letters fixed** for controllers that show up twice in
  Windows (an 8BitDo on its dongle, for one).

</details>

## Installing (Windows 10/11, 64-bit)

You need your own Fight Night Champion disc image (tested with *Fight Night Champion (USA, Europe)
(En,Fr,De)*), or the folder of an already extracted disc, and about 15 GB of free space.

1. Download **FightNightSetup.exe** from the
   [latest release](https://github.com/zonehammer/fightnight-recomp/releases/latest).
2. Run it, choose your disc image (or extracted folder) and a folder to install to, and press
   **Install**. It downloads the build tools it needs (Git, CMake, Ninja, Clang, Python),
   gets this source code, extracts your disc and builds the game on your PC. The first build
   takes a while (10-30 minutes).
   **Title Update and DLC (optional):** add your own Title Update #2 and DLC package files (from
   your Xbox 360's `Content` folder) and Setup builds the game with them. Bare Knuckle mode needs
   the Title Update and the DLC it comes in. Without them you get the disc's version of the game.
3. Start **Fight Night Champion Recompiled** from the desktop shortcut: the launcher has the settings,
   then press **Play**. In game, F1 opens the settings overlay.

The launcher's **Check for updates** / **Update now** gets and builds new releases; your
saves and settings stay. To add the Title Update or DLC later, press **Add** next to *DLC and Title
Update* in the launcher; your saves are copied over to the updated game.

## Building by hand

1. Install [Python 3](https://www.python.org/downloads/) (tick "Add python.exe to PATH"),
   [Git for Windows](https://git-scm.com), CMake and Ninja (`pip install cmake ninja`) and
   the latest **llvm-mingw** release (`llvm-mingw-<date>-ucrt-x86_64.zip` from
   [github.com/mstorsjo/llvm-mingw/releases](https://github.com/mstorsjo/llvm-mingw/releases)),
   unzipped with its `bin` folder on your `PATH`.
2. Build:

   ```bat
   git clone --recursive https://github.com/zonehammer/fightnight-recomp.git
   cd fightnight-recomp
   python tools\build.py --iso "D:\path\to\FightNight.iso"
   ```

   This extracts the disc into `game\extracted`, recompiles `default.xex` into
   `generated\ppc` and builds everything.
   With your own Title Update #2 (the package, or a zip of it), also run
   `python tools\build.py --title-update "D:\path\to\title update"`. It builds the updated game into
   `build-tu2`, next to the disc's version; later rebuilds are just `python tools\build.py --title-update`.
3. Run `build\runtime\FightNightLauncher.exe` (settings, then Play) or
   `build\runtime\FightNightRecomp.exe`. Problems: include `fightnight.log` (next to the exe).

## How it works

The game is made native by **static recompilation**: its PowerPC code is translated to C++ and compiled
for x64, then run on a small runtime that plays the part of the console.

1. `tools/prepare_game.py` extracts the disc into `game/extracted/`.
2. A patched XenonRecomp translates `default.xex` into C++ files in `generated/ppc/`,
   guided by `config/FightNight_config.toml` and `config/FightNight_switch_tables.toml`
   (`tools/fix_switch_bounds.py` sizes functions whose jump tables run past the
   analyser's estimate).
3. `runtime/` provides what the console did: guest memory, threads and synchronisation,
   files, input, achievements and the kernel/XAM functions.
4. The GPU commands the game submits run through Xenia's command processor and shader
   translator; XMA audio is decoded by Xenia's decoder and played with XAudio2.

## Credits

- [XenonRecomp](https://github.com/hedge-dev/XenonRecomp) (hedge-dev): the recompiler.
- [Xenia Canary](https://github.com/xenia-canary/xenia-canary): the resolve readback /
  downscale (fighters' kit colours) and the "Unlock FPS" game patch idea by illusion
  ([game-patches](https://github.com/xenia-canary/game-patches)).
- [FNC Reborn](https://github.com/whompay/FNCReborn): the reference for three graphics and rounding fixes.
- [Xenia](https://github.com/xenia-project/xenia): GPU and audio emulation, and the
  reference for the console's behaviour.
- [SDL2](https://www.libsdl.org/), [Dear ImGui](https://github.com/ocornut/imgui),
  [FFmpeg](https://ffmpeg.org/), [NVIDIA Image Scaling](https://github.com/NVIDIAGameWorks/NVIDIAImageScaling).

- [Anton](https://fonts.google.com/specimen/Anton) and
  [Barlow Condensed](https://fonts.google.com/specimen/Barlow+Condensed), the menus' fonts (SIL Open
  Font License, [docs/fonts-licence.txt](docs/fonts-licence.txt)).

It is built on the runtime, launcher and tools of [WET](https://github.com/zonehammer/wet-recomp) and
[Conan](https://github.com/zonehammer/conan-recomp), and shares its newer parts with
[Dynasty Warriors Gundam 3](https://github.com/zonehammer/DWGundam3-Recomp).

## Legal

Fight Night Champion Recompiled's own code is released under the [MIT licence](LICENSE); the third-party
projects keep their own licences. This project contains no game code or assets (the
screenshots show the game running) and is intended for people who own a legitimate copy of Fight
Night Champion. It is not affiliated with or endorsed by Electronic Arts or EA Canada. Fight Night Champion is a trademark of its
respective owner.
