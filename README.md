<p align="center"><img src="docs/banner.jpg" alt="Fight Night Champion Recompiled - native PC port" width="100%"></p>

# Fight Night Champion Recompiled

A work-in-progress native Windows port of **Fight Night Champion** (Xbox 360, 2011) made by **static
recompilation**: the game's PowerPC code is translated to C++ and compiled for x64, then
run on a small runtime that plays the part of the console. Graphics and audio use
[Xenia](https://github.com/xenia-project/xenia)'s GPU and audio emulation; the
recompiler is [XenonRecomp](https://github.com/hedge-dev/XenonRecomp).

It is built on the runtime, launcher and tools of
[WET Recompiled](https://github.com/zonehammer/wet-recomp) and
[Conan Recompiled](https://github.com/zonehammer/conan-recomp).

**This repository contains no game data.** You need your own copy of Fight Night Champion (title ID
`45410915`). The build extracts your disc and generates the C++ on your machine;
nothing derived from the game is ever committed.

## Status

**Playable.** Menus, Champion mode, fights and saving work. Still early: please report
anything that goes wrong with `fightnight.log` (next to the game's exe).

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

## Features

- Native x64 Windows build of the game's own code, no emulator.
- Higher resolutions (`resolution_scale` 1-3: 720p, 1440p, 4K) with SMAA / FXAA, AMD FSR
  / CAS or NVIDIA Image Scaling, and 16x anisotropic filtering.
- **Frame rate unlock** from 30 up to 360 FPS (F6 cycles in game): only the render loop
  speeds up, the fight simulation keeps the game's fixed 60 Hz.
- Controllers through SDL 2.30 (Xbox, PlayStation including the DualSense Edge, and others), rumble.
- Saves in `game\hdd` with automatic backups; achievements with pop-ups.
- Settings overlay (F1), screenshots (F12), brightness / contrast / gamma / colour.
  Hold **Back + Start** on a controller to open the F1 menu: d-pad or left stick moves, A picks, B goes back or closes, LB / RB change tab.
- **Bare Knuckle mode** with your own Title Update #2 and DLC, **Fighter Lab** (bodies and stats past
  the game's limits) and a **gore** setting.
- Button prompts for Xbox and PlayStation controllers, or keyboard and mouse.
- Cheats in the launcher and the F1 menu; both show the same settings and save to `fightnight.ini`.
- Hold **Back** on the pause menu to quit to desktop.
- Launcher with settings and one-click updates.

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
- [Xenia](https://github.com/xenia-project/xenia): GPU and audio emulation, and the
  reference for the console's behaviour.
- [SDL2](https://www.libsdl.org/), [Dear ImGui](https://github.com/ocornut/imgui),
  [FFmpeg](https://ffmpeg.org/), [NVIDIA Image Scaling](https://github.com/NVIDIAGameWorks/NVIDIAImageScaling).

- [Anton](https://fonts.google.com/specimen/Anton) and
  [Barlow Condensed](https://fonts.google.com/specimen/Barlow+Condensed), the menus' fonts (SIL Open
  Font License, [docs/fonts-licence.txt](docs/fonts-licence.txt)).

## Legal

Fight Night Champion Recompiled's own code is released under the [MIT licence](LICENSE); the third-party
projects keep their own licences. This project contains no game code or assets and is
intended for people who own a legitimate copy of Fight Night Champion. It is not affiliated
with or endorsed by Electronic Arts or EA Canada. Fight Night Champion is a trademark of its
respective owner.
