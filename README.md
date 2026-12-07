# Extermination: native PC port

[![macOS: playable](https://img.shields.io/badge/macOS-playable-brightgreen)](#platforms)
[![iOS: playable with a controller](https://img.shields.io/badge/iOS-playable_with_a_controller-brightgreen)](#platforms)
[![Windows: not yet](https://img.shields.io/badge/Windows-not_yet-lightgrey)](#platforms)
[![Linux: not yet](https://img.shields.io/badge/Linux-not_yet-lightgrey)](#platforms)

A native port of **Extermination** (Deep Space / Sony, 2001), the PlayStation 2
survival-horror game. It is not an emulator: the game's own code, recovered by the
[extermination-decomp](https://github.com/FastestMolasses/extermination-decomp)
project, is built into a real program for your computer, and the PS2's graphics chip
is rebuilt in software so the picture matches the original.

> **You need your own copy of the game.** This repository contains no game data.
> The port builds its graphics, sound and levels from your own disc, on your own
> machine.

## Status

The whole game plays from New Game to the credits, compared moment by moment with
recordings of the original running in an emulator. A few things are still open
(listed in [`docs/FINISH_LINE.md`](docs/FINISH_LINE.md)).

**There is no download yet.** You build it yourself from your own disc (below):
one command makes every file the game needs from the disc image alone. Windows,
Linux and a launcher with settings are still to come.

## How faithful is it?

The goal is the original game exactly as it played, down to the pixel. Nothing
here is a guess at how the game "probably" behaved; every part is checked against
the original:

- **The game's own code.** The game logic is translated function by function from
  the [decompiled original](https://github.com/FastestMolasses/extermination-decomp),
  whose C compiles back to the exact bytes on the disc. The translations are tested
  against the original machine instructions, run in the project's own interpreters
  on states recorded from the real game.
- **Every moment of a full playthrough.** A complete playthrough from New Game to the
  credits (79 recordings) was made on the original game in an emulator, then played
  in the port from the same controller input. The player's position, heading and
  area match the original on all 676,358 game ticks.
- **Pixel by pixel.** The picture is not redrawn with modern graphics shortcuts. A
  software model of the PS2's graphics chip draws each frame the way the original
  hardware did. It is checked with 906 drawing tests (over 8 million colour values)
  and against frames captured from the game itself; every known difference is
  written down in [`docs/GS_EXACT.md`](docs/GS_EXACT.md).
- **Same speed.** The game runs at the original's 59.94 frames per second, with the
  original's own timing for menus, cutscenes and movies.
- **Honest about limits.** The reference is the original running in the PCSX2
  emulator; no real PS2 was measured. What is proven, and how, is listed claim by
  claim in [`docs/FIDELITY_FEATURES.md`](docs/FIDELITY_FEATURES.md); what is still
  open is in [`docs/FINISH_LINE.md`](docs/FINISH_LINE.md).

## Platforms

| Platform | Status |
|---|---|
| macOS (Apple silicon: M1 or later) | Playable |
| iPhone | Playable with a game controller (no touch controls); see [`docs/IOS.md`](docs/IOS.md) |
| Windows | Not yet |
| Linux | Not yet |

## Building it (macOS)

You need a Mac with Apple silicon (M1 or later), Xcode's command line tools (`xcode-select --install`) and
Python 3.10 or newer.

1. Clone this repository and the decomp **side by side** in one folder:
   ```bash
   git clone https://github.com/FastestMolasses/extermination-recomp.git
   git clone https://github.com/FastestMolasses/extermination-decomp.git
   ```
2. Make the game's files from a disc image (`.iso`) of your own copy of the game
   (USA release, SCUS-97112). This takes about 20 minutes and needs the internet
   once, to install Python packages:
   ```bash
   cd extermination-recomp
   python3 tools/setup_assets.py --disc /path/to/Extermination.iso
   ```
   Everything it makes stays on your machine, in `assets/` and a few folders of
   the decomp, none of which is ever committed.
3. Build and play:
   ```bash
   make run
   ```

Press **Esc** or close the window to quit.

## Controls

A game controller (DualShock 4, DualSense, Xbox or another MFi pad) works as the PS2
controller. On the keyboard:

| PS2 | Keyboard |
|---|---|
| Left stick | W A S D |
| Right stick | T F G H |
| D-pad | Arrow keys |
| Cross / Circle / Square / Triangle | K / L / J / I |
| L1 / R1 | Q / E |
| L2 / R2 | 1 / 3 |
| L3 / R3 | 2 / 4 |
| Start / Select | Return / Delete |

## More

- [`docs/DEVELOPING.md`](docs/DEVELOPING.md): starting at a later point, watching
  the recorded playthrough, comparing your own recorded play with the original
- [`docs/PORT_PROFILES.md`](docs/PORT_PROFILES.md): the plan for two profiles, an
  exact Original and an Enhanced one with improvements
- [`docs/FIDELITY_FEATURES.md`](docs/FIDELITY_FEATURES.md): what is proven to match
  the original, and how
- [Curiosities](https://github.com/FastestMolasses/extermination-decomp/blob/main/docs/CURIOSITIES.md):
  cut and unused content
- `CLAUDE.md`: the project rules followed by the AI agents that do much of the work

## Future Enhancements
- Slide down ladder
- No inverted aiming
- Toggle between classic camera control or modern camera
- Move while aiming
- Going through some doors wont trigger a full black screen fade in / fade out
- Macos window update when changing themes (dark/light)
- Subtitle fixes

## License

The project's own work (its code, tools and documents) is released under the
[MIT No Attribution](LICENSE) license: use it for anything, with no conditions,
not even credit. That covers only what this project wrote; it gives no rights in
the game itself, its code, data, art, music or names, which belong to their owners.

## Legal

This project is not affiliated with Sony Interactive Entertainment or Deep Space.
It contains no copyrighted game code or data and is meant to be used only with a
copy of the game you own.
