<p align="center">
  <img src="docs/assets/brand/triunit-logo.webp" alt="TriUnit Recomp" width="640">
</p>

<p align="center">
  <strong>Static recompilation of 1990s TMS34010 arcade boards into native C++ for Windows, Linux and macOS.</strong><br>
  Y-Unit · T-Unit · Wolf Unit, with their sound hardware. No emulator. No game files.
</p>

<p align="center">
  <a href="LICENSE"><img alt="License: BSD-3-Clause" src="https://img.shields.io/badge/license-BSD--3--Clause-e53935?style=flat-square"></a>
  <img alt="Platform: Windows 10/11 x64, Linux x64, macOS" src="https://img.shields.io/badge/platform-Windows%20%7C%20Linux%20%7C%20macOS-e53935?style=flat-square">
  <img alt="Graphics: DirectX 12 on Windows, SDL_GPU on Linux and macOS" src="https://img.shields.io/badge/GPU-DirectX%2012%20%7C%20SDL__GPU-e53935?style=flat-square">
  <img alt="Language: C++ (g++ or clang)" src="https://img.shields.io/badge/C%2B%2B-g%2B%2B%20%7C%20clang-e53935?style=flat-square&logo=cplusplus&logoColor=white">
  <img alt="Python 3.12+" src="https://img.shields.io/badge/python-3.12%2B-e53935?style=flat-square&logo=python&logoColor=white">
</p>

<p align="center">
  <a href="https://recomplauncher.com"><picture><source media="(prefers-color-scheme: dark)" srcset="https://recomplauncher.com/assets/press/launcher/badge-light.svg"><img alt="Get it on RecompLauncher" src="https://recomplauncher.com/assets/press/launcher/badge-dark.svg" height="48"></picture></a>
</p>

<p align="center">
  <a href="#quick-start">Quick start</a> ·
  <a href="#features">Features</a> ·
  <a href="#compatibility">Compatibility</a> ·
  <a href="#the-app-triunitexe">The app</a> ·
  <a href="#build-a-game-from-the-command-line">Command line</a> ·
  <a href="#recomplauncher">RecompLauncher</a> ·
  <a href="#roadmap">Roadmap</a> ·
  <a href="#legal-notice">Legal</a>
</p>

<p align="center">
  <img src="docs/assets/brand/triunit-cabinets.webp" alt="Three arcade cabinets on a red neon grid" width="100%">
</p>

## Overview

TriUnit Recomp is a set of tools that turns the program of a 1990s arcade
board into native C++ for Windows, Linux and macOS. It covers three board families built on the
**TMS34010** graphics processor (Y-Unit, T-Unit and Wolf Unit), with their sound
hardware (**ADSP-2105 DCS**, **6809** sound board, **YM2151**, **OKI ADPCM**).

> [!IMPORTANT]
> The repository contains **only tools**: decoders, generators, hardware models
> and a launcher. It contains **no game files**. The game's C++ is generated on
> your machine, from ROM files you own, by a static recompilation done locally
> from your ROM.

| | |
|---|---|
| ⚙️ **Native, not emulated** | Each game's program becomes C++ compiled on your machine into an executable for your system (Windows, Linux or macOS). The board's hardware is modelled in the project's own C++. |
| 🕹️ **Two editions per game** | *Arcade Original* keeps the arcade's image and audio; *Remastered* adds presentation options. Rules, timing, voices and effects are the same in both. |
| 🖥️ **Modern display** | Widescreen 16:9 drawn by the game itself, CRT and scanline presets, ScaleFX, CAS, SMAA, VRR, high refresh and HDR10 (VRR on Windows; HDR on Windows and macOS). |
| 🔊 **Studio sound** | Remastered masters the board's own sound in stereo, in real time: rebuilt treble, equalizer, stereo width and a short room. Nothing is replaced. |
| 🎮 **Made to be played** | Save states, run-ahead (one frame less input lag), training mode with the game's own hit boxes, arcade sticks, your own music. |
| 🔒 **Local and verifiable** | Nothing is downloaded. Every ROM file is checked against a manifest, and the generated output is checked against pinned digests. |

## Quick start

<img src="docs/assets/brand/triunit-icon.webp" alt="TriUnit Recomp icon" width="120" align="right">

1. Double-click **`TriUnit Setup.cmd`**. It builds the app (`triunit.exe`) when
   it is missing or older than its sources, then opens it. A release already
   contains `triunit.exe`.
2. **Legal**: read the notice and confirm that you own the original board / ROM
   files and obtained them legally. Verify and Build stay disabled until then.
3. **ROM Setup**: choose the folder with the ROM files of each game (or one
   folder for all) and press **Verify**. Every file is checked against the
   manifest; the report lists each file with its result.
4. **Build**: press **Build** (or **Build all**). The page shows the current
   step, the compiled units, the elapsed time and the time of the last run, and
   ends with *Ready to play* or with the step that failed, what went wrong in
   plain words and what to do next. **Copy report** copies a short summary
   (versions, step, error and the end of the log, with your user folder hidden)
   to paste in an issue.
5. **Play**: choose a cabinet, switch between Arcade Original and Remastered,
   and press **PLAY**.

> [!NOTE]
> Nothing is downloaded. Everything the setup writes stays on your machine
> (`roms/`, `generated/`, `build/`, `logs/`, all ignored by Git).

On **Linux and macOS**, unpack the release and start the app with `./triunit`
from that folder (or install it with [RecompLauncher](#recomplauncher)). The
steps are the same. See [Linux and macOS](#linux-and-macos) first.

## Requirements

### Windows

| Component | Requirement |
|-----------|-------------|
| OS | Windows 10 or 11, 64-bit |
| GPU | DirectX 12 |
| Compiler | MinGW-w64 g++ for 64-bit Windows. Install [MSYS2](https://www.msys2.org/) and, in its terminal, run `pacman -S mingw-w64-x86_64-gcc` (MSYS2 alone has no compiler). Validated: **16.1.0** at `C:/msys64/mingw64/bin/g++.exe`; another version or location is reported as not validated, and the setup builds without `-Werror` so newer compiler warnings do not stop it. |
| Python | 3.12 or later on `PATH` (`python` or the `py` launcher; validated: **3.13.2**). The setup uses only the standard library. |
| Compiler cache (optional) | `pacman -S mingw-w64-x86_64-ccache` in MSYS2. With it, building again after an update recompiles only what changed (cache in `build/native/compiler-cache`, at most 2 GB). |

The toolchain and Python are not bundled; the setup uses the ones installed on
your machine. The app shows what it found on its Overview page.

The compiler is looked for in this order: the path in the `TRIUNIT_CXX`
environment variable, `C:/msys64/mingw64/bin`, `C:/msys64/ucrt64/bin` (what
`pacman -S mingw-w64-ucrt-x86_64-gcc` installs), then every folder on `PATH`.
Only a g++ that targets `x86_64-w64-mingw32` is used. Python is `python.exe`
on `PATH`, then the `py` launcher; the first one that is 3.12 or later is kept.
The app also reads the `PATH` saved in Windows, so a Python or MSYS2 installed
while it was open is found without restarting it. When something is missing,
the setup says which one and what it found.

Build time: the setup compiles on every core it has memory for, heaviest units
first, and a game whose inputs did not change is not compiled again (its last
build is reused).

### Linux and macOS

Release assets: `TriUnit-Recomp-<version>-Linux-x64.tar.gz` and
`TriUnit-Recomp-<version>-macOS-arm64.zip`. Each carries the app (`triunit`)
and the SDL3 library the games are compiled against, so SDL3 does not have to
be installed.

| Component | Linux x64 | macOS (Apple silicon) |
|-----------|-----------|-----------------------|
| OS | A 64-bit distribution with glibc 2.35 or later (Ubuntu 22.04 or later) | macOS 11 or later |
| Compiler | g++ 13 or later (`sudo apt install g++`, `sudo dnf install gcc-c++`, `sudo pacman -S gcc`) or clang 17 or later. Tested: g++ **13.3.0** (clang 18.1.3 gives the same results) | Apple clang from the Xcode command line tools: `xcode-select --install` |
| Python | `python3` 3.12 or later on `PATH` (`sudo apt install python3`, `sudo dnf install python3`, `sudo pacman -S python`) | 3.12 or later from python.org or Homebrew (`brew install python`); the `python3` that comes with macOS is too old |
| Compiler cache (optional) | `ccache` on `PATH` | `brew install ccache` |

The compiler is `TRIUNIT_CXX` when it is set, then `g++` and `clang++` on
`PATH` (on macOS also the Xcode `clang++`). A version other than the tested one
works and is reported as not tested.

The setup checks each compiled game as on Windows (the
[self-check](#build-a-game-from-the-command-line), step 7).

The Linux and macOS game window (SDL_GPU: Metal on macOS, Vulkan on Linux)
draws the picture from the same shaders as the Windows one: the filters (CRT,
ScaleFX, CAS, SMAA, the bilateral filter), the TV frame, the Remastered stage
at 4x, the HUD and text at 8x, Hi-Res Art (fighters at 8x) and your own TV frame
picture, and on macOS HDR (EDR) with the glowing light of emissive parts. What it
does not have yet: VRR, and HDR on Linux. A frame picture that cannot be used leaves the
frame drawn in code there, and the game's log says why.

The Remastered edition was checked on a Mac (Apple M4); widescreen and the
Linux game window with the Remastered pictures have not been checked on a
desktop yet.

> [!NOTE]
> **macOS was tested on a Mac** (Apple M4, macOS 27) from v0.38.0: the setup, the
> self-check and play of the three games, the filters, the Remastered pictures,
> Hi-Res Art and HDR. The Linux build was checked in WSL (Ubuntu): the same
> digests as Windows, the setup from the release asset and the self-check of the
> three games; its game window's new work since v0.38.0 only by the CI. Logs and
> **Copy report** from Linux desktops and other Macs are welcome in an issue.

**macOS Gatekeeper.** The app is not signed with an Apple Developer ID, so
macOS blocks it the first time. Either remove the quarantine from the unpacked
folder in Terminal:

```sh
xattr -dr com.apple.quarantine <the unpacked TriUnit-Recomp folder>
```

or open `triunit` once, then go to **System Settings → Privacy & Security** and
press **Open Anyway**. On macOS 15 or later, right-click → Open is not enough.
The games compiled on your Mac are not quarantined.

## Compatibility

| Game | Revision | Board | Setup | ROM manifest |
|------|----------|-------|:-----:|--------------|
| Mortal Kombat | 5.0 | T-Unit (ADPCM sound) | ✅ supported | [`tools/mk1/roms-l1.json`](tools/mk1/roms-l1.json) |
| Mortal Kombat II | L3.1 | T-Unit | ✅ supported | [`tools/mk2/roms-l31.json`](tools/mk2/roms-l31.json) |
| Mortal Kombat 3 | 2.1 | Wolf Unit | ✅ supported | [`tools/mk3/roms-21.json`](tools/mk3/roms-21.json) |

Each manifest lists the files of the revision with their size, CRC32, SHA-1
and SHA-256. A file is accepted by its content, whatever its name: the setup
takes the file under the manifest's name, or any file of the folder with the
same size and SHA-256 under another name (current MAME sets name the same
chips differently), or a member of `mk.zip`, `mk2.zip` or `mk3.zip` in that
folder (a split or merged set, as MAME uses it). Other revisions and files
that differ in a single byte are refused.
The digests that the generated output must reproduce are in
[`tools/acceptance/manifest.json`](tools/acceptance/manifest.json) and
[`tools/acceptance/generated.json`](tools/acceptance/generated.json).

## Features

### What each game has

| | Mortal Kombat | Mortal Kombat II | Mortal Kombat 3 |
|---|:---:|:---:|:---:|
| Arcade Original and Remastered editions | ✅ | ✅ | ✅ |
| Widescreen 16:9 (Remastered) | ✅ | ✅ | ✅ |
| Floor blood that stays (Remastered) | ✅ | ✅ | ✅ |
| Light behind the Dead Pool's air vents (Remastered) | — | ✅ | — |
| Stage looks (Remastered) | ✅ | ✅ | ✅ |
| HUD and text at 8x (Remastered) | ✅ | ✅ | ✅ |
| Glowing light in HDR (Windows, macOS) | ✅ | ✅ | ✅ |
| Hi-Res Art: fighters at 8x (Remastered, optional) | ✅ | ✅ | ✅ |
| Studio sound in stereo (Remastered) | ✅ | ✅ | ✅ |
| Video filters, CRT presets, TV frame | ✅ | ✅ | ✅ |
| HDR: HDR10 on Windows, EDR on macOS | ✅ | ✅ | ✅ |
| VRR (Windows) | ✅ | ✅ | ✅ |
| Save states, run-ahead, training mode | ✅ | ✅ | ✅ |
| Your own music (Remastered) | ✅ | ✅ | — |
| Arcade adjustments (difficulty, coinage, free play, reset high scores) | ✅ | ✅ | ✅ |

Rows marked *Windows* are not in the Linux and macOS release yet (see
[Linux and macOS](#linux-and-macos)).

### Native C++ games

Each game's program becomes C++ generated from your own ROM and compiled into an
executable for your system (Windows, Linux or macOS) on your machine. The board's hardware (TMS34010 video, DCS
ADSP-2105 / 6809 sound, CMOS, inputs) is modelled in the project's own C++.
No emulator runs the game.

### Less work per frame

The arcade shows a frame every 18.3 ms, and the game's thread has to finish
each one in that time, with the Remastered layers, the widescreen picture and
the studio master on top of the game itself. Since v0.12.0 that work takes
about 20 to 35% less time in the three Remastered editions with widescreen on
(measured without a window; Mortal Kombat II gains the most), which leaves
more room before a frame is late or the sound stutters.

- **The sound DSP's idle wait is skipped exactly (Mortal Kombat II, Mortal
  Kombat 3).** Its clocks and counts come out as if every instruction had run.
- **Interrupts leave the generated code by a plain return (Mortal Kombat).**
  They used to leave it through a C++ exception, hundreds of times a frame.
- **The sound CPU pauses without an exception (Mortal Kombat, since v0.19.0).**
  The 6809 used to stop at the end of each slice of time by throwing one,
  about 450 times a frame; fights now take about 13% less work per frame.
- **Colours come from tables**, and the page clear and the wide frame are
  handled in runs instead of pixel by pixel.
- **Nothing else changes.** Each of these was accepted only with the same
  frames and the same sound samples as before, compared frame by frame.

### Widescreen 16:9 (Remastered)

Mortal Kombat, Mortal Kombat II and Mortal Kombat 3 can fill a 16:9 screen
(**WIDE** under the cabinet on the Play page, or *GAME > Display & HDR > Screen:
Wide*, Remastered edition; off by default,
which keeps the arcade's 4:3).

On a screen that is not 16:9 the picture keeps its shape and is centred. A
television driven at 4096×2160 instead of its 3840×2160 shows a black strip on
each side: choose 3840×2160 in Windows, or pick *Screen: Stretch*, which
stretches the picture over the whole screen (the launcher has the same choice in
*Settings > General > Launcher window: Stretched*). The Phosphor preset
keeps its whole-line raster and is not stretched.

- **Drawn by the game itself.** The picture gains 67 columns on each side,
  filled with what the game draws there: scenery, fighters, projectiles and
  blood, each layer with its own parallax. Nothing is stretched, mirrored or
  repeated (the soft sides below apart), and the pixel's shape does not change.
- **The game does not change.** Frames, RAM, cycles and audio are identical
  with widescreen on and off, and the 400 centre columns are the arcade's
  picture away from an arena's ends.
- **Full to the edges.** At an arena's end the wide picture stops with the
  arena's art, so the sides stay full; far backdrops stop at their own ends.
  In Mortal Kombat 3 a far backdrop the size of the 4:3 screen (a skyline, a
  sky) goes on to the edges: its own picture mirrored about its end, shown
  sharp, pixel by pixel, and dimmed toward the screen's edge.
- **Narrow layers go on to the edges.** A far layer whose art is narrower than
  the wide picture (a sky, a wall) has each of its lines continued to the
  screen's edge in the line's own colours, under whatever passes in front of
  it. Bars on a plane that stands still (the subway's rails in Mortal Kombat 3)
  go on to the edge too.
- **Far planes move at an even pace.** Each far plane scrolls steadily from
  one wall of the arena to the other: at a wall the wide picture is the
  arcade's picture at that wall with more arena beside it, and no plane stops
  early or runs out of art on the way. Since v0.20.0 in Mortal Kombat 3 too:
  the wall behind the fighters no longer slows to a stop near an arena's end
  while the floor goes on, so the floor does not seem to slide against it.
- **Backdrops fixed to the screen keep their edge (Mortal Kombat).** A far
  picture the arcade never scrolls and that starts at one edge of its screen
  (the Courtyard's mountain, and since v0.19.1 the mountain under the bridge
  over the pit) starts at the same edge of the wide picture.
- **The floor stays under the fighters (Mortal Kombat II).** At an arena's end
  the floor, its stains and the fighters' shadows keep their place under the
  wide picture.
- **Flying objects cross the whole picture (Mortal Kombat II).** Objects that
  fly across a far plane (the dragons of the red-sky arena) go from one edge of
  the wide picture to the other, instead of appearing or stopping inside it.
- **The ring of clouds (Mortal Kombat).** The clouds over the pit go around in
  the sides too: none pops up or vanishes there.
- **The sky stays the sky.** Where an arena's sky is the page's own background,
  it goes on into the sides whatever happens on screen: diagonal jumps from
  wall to wall, the life bars, a roof.
- **Fast scrolling.** Scenery that enters the arcade's screen is shown at once,
  without the short gap the arcade leaves at the edge of its 4:3 picture.
- **Menus.** Screens without an arena (menus, story and biography pictures, the
  select screen, the power-on screen) get soft sides in the colour of the
  picture's own edge.
- **Scenery the game moves by hand (Mortal Kombat 3).** The passage from one
  arena to the next after an uppercut, and a stage finishing move that scrolls
  the arena away, are built by the game for its 4:3 screen only. Those moments
  get the same soft sides: no black block, no leftover piece of art.
- **The match's end.** The picture stays where the fight ended while the next
  screen is drawn over it, also at an arena's end. Mortal Kombat's continue
  screen keeps the fight's last picture; Mortal Kombat II's is centred.
- **A scene the game cuts short.** When the game ends a scene before its
  picture is complete (the end of a demonstration shot in Mortal Kombat II),
  the sides go with it: no leftover art beside the next picture.

How it works, its rules and its tests: [`docs/WIDESCREEN.md`](docs/WIDESCREEN.md).

### Floor blood that stays (Remastered)

In Mortal Kombat, Mortal Kombat II and Mortal Kombat 3, the blood splashes
stay on the arena floor for the whole fight and are cleared when a new fight
starts (in Mortal Kombat 3 also when the fight moves to another arena). The
stains dim with the arena when it fades or darkens. It is a presentation
layer: the game's state, rules and timing do not change.

### Light behind the Dead Pool's air vents (Remastered)

In Mortal Kombat II's Dead Pool, the Remastered edition shows a warm light
behind the grates of the two air vents of the back wall, where the arcade
shows a flat dark colour through their bars. Only the openings change: the
bars, the wall and everything drawn in front of them (fighters, blood, the
HUD) are the arcade's. The light follows the grates as the camera moves, in
4:3 and in widescreen, and dims with them when the arena darkens. It is a
presentation layer: the game's state, rules and timing do not change, and the
Arcade Original edition does not have it.

### Stage looks, HUD and text at 8x, glowing light (Windows)

- **Stage looks (Remastered).** Some arenas get a sky, a light or colours of
  their own, chosen pixel by pixel from the pen the game draws with: in Mortal
  Kombat a sunset over the Courtyard, rain over the Palace Gates, the Throne
  Room in the colours of old blood, a blood moon over the Pit and over the
  Warrior Shrine, and red eyes and blood in Goro's lair; in Mortal Kombat II
  the second pit under the portal's moon, the wasteland at dusk, a blood moon
  over the coliseum, the tower lit only by the moonlight from its window, the
  Armory in iron and blood with crimson lava, the portal in deep indigo, the
  forest as a blood-red wood and the tomb in half-light; in Mortal Kombat 3 the
  subway with its rails in embers and blood on its walls, the
  street under siege, a vortex and lightning over it and fire behind its windows, the
  bridge before a giant blood sun, its horizon in flames, the graveyard under drifting
  storm clouds with the moon's light behind its tombs, the bank in graphite marble under its golden sconces, the
  rooftop in slate over a city sunk in cold mist, the balcony in cold mossy
  stone lit only by its torches, the soul chamber with rising souls and green
  lightning over a horizon of lava, the belltower cut by beams of moonlight, the
  temple in cold moonlight whose stained glass colours the floor and the third
  pit lit from below by its fire, with smoke and rising sparks. The darker
  Mortal Kombat 3 stages can be switched off one by one: `darkstages`
  under `[Video.Remastered]` in MK3's `launcher.ini` holds one bit a stage in
  the game's order (2047: all, the default; 2043: all but the Bank, the third;
  0: the stages as they were).
  Mortal Kombat and Mortal Kombat II have the same key in their `launcher.ini`
  for their looks drawn by place, over the ones above: storm, rain and
  flooded floors in the first; in the second the tower in candlelight, the forest
  by hanging lanterns and seven more arenas lit by their own fires, moons and lava.
- **HUD and text at 8x (Remastered).** The fight's HUD and the text of the
  game's screens are drawn at 8x from the game's own letters and bars, in a
  refined style.
- **Glowing light (HDR: HDR10 or EDR, ARCADE colour, both editions).** Glowing parts of the
  scenery and the projectiles (fireballs, ice, rings, lasers, energy blades,
  explosions) rise above paper white.

All three are presentation: the game's state, rules and timing do not change,
and the Arcade Original picture is the arcade's.

### Hi-Res Art: fighters at 8x (Remastered, optional)

In the Remastered edition the fighters can be drawn from pictures eight times
the arcade's size, made on your machine from the poses the game shows
(**HI-RES** under the cabinet on the Play page, or *GAME > Hi-Res Art > Fighters
at 8x*; off by default). Two image networks
enlarge each pose and the result is then held to two rules against the
arcade's own pixels: the mean of each 8x8 block is the original pixel, and no
value leaves the range of that pixel's neighbourhood. The networks only choose
where an outline passes inside each original pixel; they cannot add a shape or
a colour. It is a presentation layer: the game's state, rules and timing do
not change. The networks run on the GPU through DirectML on Windows and Core ML
on macOS (Apple silicon); on Linux they run on the processor, far slower.

- **The game never runs a network.** A pose without a picture is drawn as
  before and left in `fighters_8x/<game>/pending`. While no game is running,
  the app draws the pending poses in the background (about 1 second a pose
  on the Windows GPU it was measured on, about 3.5 seconds on an Apple M4, far
  longer without a GPU); the game shows a
  pose at 8x from the next session on. The poses seen in the most frames of
  your sessions are drawn first, so what you play most turns 8x soonest, and
  the queue starts with the game selected in the app. A pose the game showed
  in fewer than 3 frames, over all your sessions, is not drawn until it is
  seen more.
- **The work is paused, never lost.** Starting a game or closing the app
  pauses it, and the app takes it up again when it opens. A panel on the
  **Play** page shows the share of what you played that is already 8x, the
  poses left and the time estimated; its **PAUSE** button stops the drawing
  until you press **RESUME**, even across app sessions, and the panel leaves
  shortly after the last pose is drawn. Closing the app while poses are being
  drawn asks whether to finish them first: the app then waits minimized and
  closes by itself.
- **Disk and memory are bounded.** The pictures (about 200 KB a pose) grow
  while the disk has more than 10 GB free; below that no more are drawn and
  nothing is deleted. A game keeps at most 512 MB of pictures in memory.
- **It needs files that are not part of this project.** **PREPARE HI-RES ART**
  on *GAME > Hi-Res Art* (or, in a terminal,
  `python tools/setup/setup.py --fighters-8x`) needs Python 3.12 or 3.13 (the
  tool's packages are fixed versions; with a newer Python installed, use
  `py -3.13` in the terminal): it lists what it will fetch
  and, only after you press **CONFIRM** (in the terminal, type `YES`), puts the Python packages of the tool (from
  PyPI) in an environment of its own, `fighters_8x/python`, and fetches the
  two Real-ESRGAN weight files from their author's release pages, kept only if
  their SHA-256 is the expected one. See
  [`THIRD_PARTY_NOTICES.md`](THIRD_PARTY_NOTICES.md). The folder
  `fighters_8x/` stays on your machine.

### Video filters and scaling

On every system:

| Area | Options |
|------|---------|
| Scaling | Fit 4:3 or integer scaling (auto, 2x, 3x, 4x, integer lines) |
| Upscaling | Sharp pixels, bilinear, sharp bilinear, bicubic |
| CRT presets | BVM 1080p, BVM 4K, BVM soft, CRT energy, PVM soft, CRT phosphor |
| Post-processing | ScaleFX edge reconstruction (adjustable strength), CAS adaptive sharpening, SMAA 1x, bilateral filter |
| Color | Arcade (the default: the arcade monitor's curve; wider colour in HDR), original, warm; brightness |
| Frame | A TV frame drawn in code (brushed-metal speaker panels with red neon trims), or your own PNG in `custom_bezel/<mk1\|mk2\|mk3>/bezel.png` (transparent where the screen is; the game fills the largest 4:3 area inside it) |

### Display

- **V-Sync**, **VRR** (G-Sync / FreeSync) or immediate presentation.
- High-refresh mode that shows the original frames at the desktop refresh rate
  (no frame interpolation).
- Fullscreen or window per edition.
- **HDR10** when Windows HDR is on (paper white and peak from Windows or set by
  hand; highlight expansion in Remastered only). On macOS, **EDR** when High
  Dynamic Range is on for the display (*System Settings > Displays*): paper
  white is the system's SDR white and the peak the display's headroom at the
  moment, so they follow the brightness; the highlights work as on Windows.
- The arcade runs at its own **54.7069** frames per second.
- **Screen** per game: the TV frame, plain 4:3 or
  [widescreen 16:9](#widescreen-169-remastered), also stretched over a screen
  of another shape.
- The game draws in the monitor's own pixels under Windows display scaling.
- On Linux and macOS the game window has V-Sync (mailbox when the system offers
  it), high refresh, and <kbd>Alt</kbd>+<kbd>Enter</kbd> between fullscreen and
  window; VRR is Windows only, and HDR is not on Linux yet. With V-Sync the
  display already holds the last frame, so high refresh shows the same picture
  there; it is kept for parity with Windows.

### Controls

- Per-player keyboard keys and controller buttons for every action
  (*Settings > Controls*, shared by all games).
- On Windows, XInput pads and DirectInput / HID arcade sticks (Raw Input); on
  Linux and macOS, the controllers SDL3 recognizes as gamepads.
- Opposite directions held together (SOCD) are neutral, as on an arcade lever,
  or last input wins.
- **Run-ahead (off by default, all three games).** *Settings > Controls >
  Run-ahead: 1 frame* shows the frame after the current one, run from an
  in-memory state with the same inputs and silenced, then undone: one frame
  less input lag than the arcade. The game itself, its audio and its CMOS are
  the same as without it. It needs about twice the CPU per frame; when a
  frame does not fit (the audio queue starts to drain), it turns itself off
  for that session (`"run_ahead":"stopped"` in the session log).
- **Training mode (off by default, all three games).** *Settings > Controls >
  Training mode* draws over the image each player's input history (direction,
  buttons, frames held) and the boxes the game itself tests: each fighter's
  body box, built by the game's own strike-check rule, in blue, and every
  attack box the strike check tests, in red. The overlay only reads the
  game's memory and registers; the game runs exactly as without it.
- The games and the app read the keyboard and the controllers.

### Audio

- The board's own sound program, recompiled like the game.
- Adjustable audio queue and per-game software volume. Balanced holds 60 ms
  of sound ahead and returns to the longer reserve for the rest of the session
  after an audio dropout; safe holds 140 ms.
- Remastered plays the board's sound through a
  [studio master in stereo](#studio-sound-remastered). Arcade Original keeps
  the reference kernel, in mono.
- In Mortal Kombat and Mortal Kombat II, Remastered can play
  [your own music](#your-own-music-custom_audio); a missing slot falls back to
  the arcade's music.

### Studio sound (Remastered)

The sound boards of these games play in mono, and the DCS board of Mortal
Kombat II and Mortal Kombat 3 has no treble above about 9 to 11 kHz. In
Remastered, the board's mix goes through a mastering chain that runs inside
the game, in real time:

| Step | What it does |
|------|--------------|
| Reconstruction | Each source is brought to 48 kHz by a windowed sinc instead of the reference kernel, which loses treble and leaves images. |
| Noise gate (DCS) | Lowers the sound board's own noise floor between sounds. |
| Rebuilt treble (DCS) | Fills the band above the sound board's limit, up to 20 kHz, from the band just below it. |
| Equalizer | More bass and presence, a little less of the low mids. |
| Stereo width | Opens the mono mix to the sides; summed back to mono, the widening cancels. |
| Short room | A small room behind the sound, low in the mix. |
| Bus compression | Light 2:1 compression that follows the level of the programme. |

- It is the sound your ROM produces: no sample, voice or music is replaced or
  generated, and the timing of every sound is the arcade's.
- Mortal Kombat's FM music already reaches 20 kHz, so it gets no gate and no
  rebuilt treble, and a milder equalizer.
- In Mortal Kombat 3 the board mixes music, voices and effects before the
  output, so the chain takes the whole mix.
- The chain adds about 12 ms to the sound of Mortal Kombat II and Mortal
  Kombat 3 and under 1 ms to Mortal Kombat's.
- Its state is part of the [save states](#arcade-adjustments-progress-and-save-states).
- Arcade Original does not go through it: its samples are the reference's.

### Arcade adjustments, progress and save states

- **Arcade adjustments (all three games).** Computer difficulty, the game's own
  coinage presets (58 in Mortal Kombat and Mortal Kombat II, 61 in Mortal
  Kombat 3), free play, and the cabinet's blood and violence DIP switches,
  written to the game's own CMOS as its operator menu writes them, and Reset
  high scores through the game's own routine in all three. Mortal Kombat 3
  offers them after its first session has created its profile.
- **Saved progress.** Each game keeps its own CMOS profile (settings and high
  scores) between sessions, as the cabinet does.
- **Save states (all three games, both editions).** <kbd>F5</kbd> saves the
  whole machine and <kbd>F7</kbd> loads it, in memory and in
  `saves/<game>/<program SHA-256>/`, one slot per edition; loading also brings
  back the CMOS of that moment. A Remastered state of Mortal Kombat or Mortal
  Kombat II keeps its video layers and music mix, and loads only with the same
  music files in `custom_audio/<game>/`.
- **Progress is written to the CMOS profile** only after a session the game
  window showed (D3D12 on Windows, SDL_GPU on Linux and macOS) and that ended
  at no translation frontier, in all three games;
  otherwise the profile keeps its previous image.

## Editions

The app (`triunit.exe`; `triunit` on Linux and macOS) only offers games whose setup has finished (a record in
`generated/<game>/<sha256>/setup.json`), and accepts a game executable only by
the SHA-256 that record holds. Each game has two modes:

| | Arcade Original | Remastered |
|---|---|---|
| Image | Arcade image (video filters stay optional) | Video filters (scaling, CRT presets, ScaleFX, CAS, SMAA, bilateral filter) and a TV frame drawn in code (Windows) |
| Audio | The board's audio exactly as the arcade produces it; never reads `custom_audio/` | The board's own sound mastered in stereo (rebuilt treble, equalizer, width, short room); optional music supplied by you in Mortal Kombat and Mortal Kombat II |
| Extras | — | Floor blood that stays for the whole fight (all three games); widescreen 16:9 (all three games); light behind the Dead Pool's air vents (Mortal Kombat II); stage looks and the HUD and text at 8x (Windows) |
| Rules, timing, voices, effects | Arcade | Same as Arcade Original |

`python tools/launcher/build.py` builds the app by hand (`--if-stale` skips an
up-to-date build).

## The app (`triunit.exe`)

One window, drawn entirely in code (no image files), the same on the three
systems (Direct3D 12 on Windows, SDL3 and SDL_GPU on Linux and macOS), with
keyboard, mouse and controller navigation (XInput on Windows, SDL3 gamepads on
Linux and macOS) (<kbd>PgUp</kbd> / <kbd>PgDn</kbd> or
<kbd>LB</kbd> / <kbd>RB</kbd> change pages):

| Page | What it does |
|------|--------------|
| **Overview** | The six setup steps, one card per game (revision, board, ROM folder, manifest and the digests it pins, Build), requirements found on this machine, output and receipt locations, launcher modes and custom audio. |
| **ROM Setup** | ROM folder per game, Verify, and the per-file verification report. |
| **Build** | One game at a time: progress, Cancel (ends the whole build), Open log (`logs/setup-<game>.log`), Open folder, Copy report (after a failure), Play. |
| **Play** | The cabinets, PLAY, and under each cabinet the edition it starts in (ORIGINAL ARCADE / REMASTERED) and shortcuts that save at once: HDR, VRR, WIDE, HI-RES and GAME. |
| **GAME** (gear under a cabinet, <kbd>G</kbd> or <kbd>Y</kbd>) | That game's settings in five sections: Picture, Display & HDR, Audio, Arcade and Hi-Res Art. Every change is saved as you make it; Restore defaults and Reset ranking ask to confirm. |
| **Settings** | The app's own settings: General (launcher window, frame rate, V-Sync, motion, menu music), Controls (shared by all games) and Support (logs). |
| **Legal** | The legal notice, the ROM ownership confirmation and links to `DISCLAIMER.md`, `THIRD_PARTY_NOTICES.md` and `LICENSE`. |

The app runs `tools/setup/setup.py` with the Python found on `PATH` (`python3`
on Linux and macOS), one game at a time, and offers a game only when its setup finished on this machine.

## Build a game from the command line

```sh
python tools/setup/setup.py --game mk1 --roms <folder with your own ROM files>
python tools/setup/setup.py --game mk2 --roms <folder with your own ROM files>
python tools/setup/setup.py --game mk3 --roms <folder with your own ROM files>
```

On Linux and macOS, run `python3`.

```mermaid
flowchart LR
    A[Your ROM files] --> B[1 · Verify<br/>size, CRC32, SHA-1, SHA-256]
    B --> C[2 · Link or copy<br/>roms/&lt;game&gt;/]
    C --> D[3 · Compile<br/>TMS34010 decoder]
    D --> E[4 · Generate C++<br/>generated/&lt;game&gt;/&lt;sha256&gt;/]
    E --> F[5 · Compare with<br/>acceptance digests]
    F --> G[6 · Compile<br/>game executable]
    G --> H[7 · Self-check<br/>pinned digests]
    H --> I[8 · Install<br/>launcher package]
```

The setup:

1. verifies every file of the supported revision by size and checksums
   (including SHA-256) against the manifest, under any file name or inside
   the set's zip;
2. links or copies the verified files into `roms/<game>/`;
3. compiles the TMS34010 decoder from its BSD-3-Clause sources
   (`tools/setup/decoder.py`) into `generated/tools/`;
4. generates the game's C++ into `generated/<game>/<sha256>/`, where `<sha256>`
   identifies the program image;
5. compares the generated output with the acceptance digests;
6. compiles the game executable into the same folder;
7. runs a short, fixed stretch of the compiled game without a window and
   compares its picture and machine state (Mortal Kombat and Mortal Kombat 3
   also the sound, Mortal Kombat also the CMOS) with digests pinned in
   [`tools/acceptance/generated.json`](tools/acceptance/generated.json). The
   result (`self-check mk3: picture equal, …`) is in `logs/setup-<game>.log`;
   a difference stops the setup with an error, and **Copy report** carries it.
   On a Windows PC without an audio output device, Mortal Kombat's check is
   recorded as not run;
8. installs the launcher package of the game from that executable
   (`build/native/…/product`, local and ignored by Git); the player's saved
   profile is kept.

The receipt `setup.json` in the output folder keeps only identities, digests,
counts and timings. `roms/` and `generated/` are ignored by Git.

| Option | Effect |
|--------|--------|
| `--no-compile` | Stops after step 5. |
| `--verify-only` | Checks every ROM file on its own (missing, size, CRC32, SHA-1, SHA-256) and the program image, and leaves nothing written. |
| `--requirements` | (no `--game`) Reports the system and whether it is 64-bit, the Python version and path, the compiler found (path and version) against the validated one, and this system's install commands. |
| `--progress <file>` | Keeps a small JSON file at the current step, with the compiled-unit count during compilation; the launcher reads it. |

## RecompLauncher

A release carries `recomplauncher.json` next to `triunit.exe` (`triunit` on
Linux and macOS), so
[RecompLauncher](https://recomplauncher.com) can install TriUnit Recomp and
run its setup. The player picks the folder with their own ROM files and ticks
the same ROM ownership confirmation as the Legal page; the launcher then runs

```sh
triunit.exe --prepare --roms <folder with your own ROM files> --confirm-roms
./triunit --prepare --roms <folder with your own ROM files> --confirm-roms   # Linux and macOS
```

which opens no window, verifies every game against the folder, builds the
games it holds with the same setup queue as the app and prints
`progress <0..1> <text>` lines. Without `--confirm-roms` it runs only when the
confirmation was already given in the app. Play then opens the app as usual.
Started without arguments, the app behaves exactly as before.

| Exit code | Meaning |
|:---------:|---------|
| `0` | Built |
| `1` | A build failed (`logs/setup-<game>.log`) |
| `2` | No supported ROM set in the folder |
| `3` | Ownership not confirmed |
| `4` | The app could not start (keep it in its folder, next to `native`, `build` and `tools`) |
| `5` | Python 3.12 or later, or the compiler, not found |
| `6` | The app is open |

## Your own music (`custom_audio/`)

Remastered can play music files that you provide; nothing is included. Put them
in `custom_audio/<game>/` (see `custom_audio/<game>/README_AUDIO.txt`):

- WAV, PCM 16-bit, 48000 Hz, mono or stereo;
- one file per neutral slot, named `music-NN.wav`;
- optional `slots.json` for cuts, loops and gain;
- a slot that is missing or cannot be read falls back to the arcade's original
  music from your ROM.

The launcher menu can play `custom_audio/launcher/menu.wav`; without it the
menu is silent.

## Method

The setup reads your ROM, decodes the program and emits C++ for it with the
project's generators. Hardware is modelled in the project's own C++. Nothing
generated is distributed: generated code stays in `generated/` on your machine,
and releases never contain generated code.

## Tests

```sh
python tools/quality/run.py fast
```

`fast` needs no GPU or installed game, but several of its cases read your ROM
files and the setup output: run the setup of the three games first.

On every push, the `platforms` workflow
([`.github/workflows/platforms.yml`](.github/workflows/platforms.yml)) runs
`fast` on Linux and macOS without ROM files (the cases that need a ROM or
Windows are listed as skipped), after fetching the pinned SDL3 and
`stb_truetype.h`. It also builds the release asset of each system with
`tools/publish/package.py` and starts it. The `audit` workflow runs
`tools/publish/audit.py`.

The widescreen acceptance tests (same game, exact centre away from an arena's
ends, no duplicated margin pixels, parallax, nothing black over the picture)
run with one command:

```sh
python tools/widescreen/acceptance.py
```

It also lists, as an advisory, the frames whose sides flash alone for one
frame while the arcade's columns do not.

## Reporting a problem

Open an [issue](https://github.com/macielrecomp/triunit-recomp/issues) with the
release you play (the asset's name, which names the system) and what you saw. Each session leaves a log
folder that shows where it ended; attach it, zipped:

| Game | Logs |
|------|------|
| Mortal Kombat | `logs/temporaria-8/sessao-*/` (the newest; `latest.json` names it) |
| Mortal Kombat II | `build/native/mk2-native-v1/product/logs/native-experiment-latest.log` |
| Mortal Kombat 3 | `logs/mk3-native/launcher-latest.log` |
| A build | `logs/setup-<game>.log` (or **Copy report** in the app) |

The paths are the same on Linux and macOS. The logs hold timings, the display
mode and, when a game stops on its own, the point of its program where it
stopped.

If Mortal Kombat II closes by itself, its log ends with the point where it stopped
(or an `mk2 crash` line) and the replay of the session (`MK2_REPLAY_V1` … `MK2_REPLAY_END`);
on Windows a crash also leaves `build/native/mk2-native-v1/product/logs/mk2-crash.dmp`.
Copy both before you start the game again: the next session replaces the log.

## Roadmap

| Planned | Status |
|---------|--------|
| **Linux and macOS: the rest of the Windows game window** | In progress ([issue #1](https://github.com/macielrecomp/triunit-recomp/issues/1)). The filters, the TV frame, the Remastered pictures, Hi-Res Art, high refresh and HDR on macOS are on SDL_GPU; VRR and HDR on Linux are not yet. |
| **Linux on a desktop** | The game window's work since v0.38.0 was checked by the CI only. Logs and **Copy report** from Linux desktops are welcome in [issue #1](https://github.com/macielrecomp/triunit-recomp/issues/1). |

Already shipped, most recent first: Linux and macOS versions (v0.35.0), with
a self-check of each compiled game at the end of its setup, the stone around the dragon medallion in
Mortal Kombat II's Armory lit like the rest of the wall, without a darker
rectangle (Remastered), Mortal Kombat II's lost-life red in the
life bars without dark specks along its top edge (Remastered), steadier Mortal
Kombat Remastered fights and less work per frame in Mortal Kombat II, the HUD and
the text of the game's screens at 8x in a refined style (Remastered), Mortal
Kombat 3's arcade adjustments in the launcher, the TV frame with speaker panels,
the ARCADE colour mode with glowing light in HDR10, stage looks in the three
Remastered editions, Hi-Res Art prepared from the launcher
(**PREPARE HI-RES ART**) with a queue that starts at the selected game, Mortal
Kombat 3's widescreen sky margins drawn from the sky itself, mirrored and dimmed, no
dark line at the margin seams under the 4x filter, the light behind the Dead Pool's air
vents (Mortal Kombat II Remastered) and a widescreen floor that stays on its
wall in Mortal Kombat 3, two more causes of a Mortal Kombat
session that closed on its own fixed (the joystick read that lands on the
palette, the start of the fight against Goro), fighters at 8x (optional) in the three Remastered editions, the
picture in the monitor's own pixels under Windows scaling and widescreen
stretched over screens that are not 16:9, less work per frame in the three
Remastered editions and widescreen scenery that reaches the screen's edges
everywhere (narrow layers, far planes, flying objects), studio sound in stereo
for the three Remastered editions and a shorter audio queue (60 ms),
widescreen 16:9 for Mortal Kombat 3,
widescreen 16:9 for Mortal Kombat and Mortal Kombat II, training mode, run-ahead, save states, controller and arcade
stick remapping with SOCD, the TV frame, HDR10, floor blood that
stays in all three games, RecompLauncher support.

## Documentation

| Document | Topic |
|----------|-------|
| [`docs/CPP_QUALITY.md`](docs/CPP_QUALITY.md) | Test scope and other quality suites |
| [`docs/LAUNCHER_ARCHITECTURE.md`](docs/LAUNCHER_ARCHITECTURE.md) | Launcher internals |
| [`docs/WIDESCREEN.md`](docs/WIDESCREEN.md) | Widescreen 16:9: margins, arena ends, edge policy, debug mode, acceptance tests |
| [`CONTRIBUTING.md`](CONTRIBUTING.md) | How to contribute |
| [`SECURITY.md`](SECURITY.md) | Security and rights notices |

## Legal notice

> [!WARNING]
> TriUnit Recomp is an independent project, not affiliated with or endorsed by
> the owners of the games. It includes no game files. You need your own legally
> obtained ROM files. Read [DISCLAIMER.md](DISCLAIMER.md).

## License

BSD 3-Clause, see [LICENSE](LICENSE). Third-party components and their
licenses: [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md). Contributions:
[CONTRIBUTING.md](CONTRIBUTING.md). Security and rights notices:
[SECURITY.md](SECURITY.md).
