# The macOS app (Extermination.app)

The shape of a macOS release (user, 2026-12-07): players download the app from a GitHub
release (no game data in it), give it their own disc image on first launch, and play. This
file is how that works, how to build and test it, and what a release still needs. The
remaining work is also listed in `FINISH_LINE.md` section 34 ("macOS completion").

## The data folder

The game opens its files by relative path (`assets/...`, `data/memcard/...`), so the data
root is the working directory. `src/em_data_root.c` picks it before anything opens a file:

| Launch | Data root | Kind |
|---|---|---|
| `EM_DATA_DIR=<dir>` set | that folder (made if missing) | EXPLICIT |
| the executable is inside a `.app` | `~/Library/Application Support/Extermination` | USER |
| anything else (`make run`, every test) | the working directory, untouched | CHECKOUT |

A checkout behaves exactly as before: no data check, no setup, Escape quits, no new
messages beyond one hint when there is no `assets/` at all. In a USER or EXPLICIT root:

- `assets/` holds the game data made from the player's disc, with the stamp
  `assets/.em_assets_stamp` (`format <EM_ASSETS_FORMAT>`, when, which builder, the disc
  image's path);
- `data/memcard/slot1`, `slot2` are the memory cards (the saves), as in a checkout. A host
  failure while the game writes or reads one (the disk full, the folder not writable, a file
  not readable) is answered to the game as a failed card command, so the game shows its own
  message (the save's failure message, with the battery charge given back; a load's
  rejected card) instead of stopping; the log names the host error. With less free disk
  space than a save needs, the save's own "not enough space" screen comes up (the card's
  free count is the disk's when that is lower). A save that failed while making the
  game's folder leaves `BASCUS-97112-DS00-00` incomplete, and the game then rejects that
  card, as it rejects any incomplete save folder: remove that folder (or save to the other
  card) and save again (`SAVE_GAME.md` section 5). Removing a card's folder while the game
  runs is taking the card out: the game answers it as the original answers an empty slot
  (its card screen shows its own "no card" error, measured on the emulator), and making the
  folder again puts the card back (`SAVE_GAME.md` section 5, "A card taken out");
- `.em_lock` keeps it to one running copy: the app holds an exclusive lock on it for its
  whole run (the kernel drops it when the process ends, however it ends; the rebuild's
  relaunch takes it again). A second copy started on the same folder (`open -n`, the
  executable run twice, the same `EM_DATA_DIR`) does not start: it brings the running copy
  to the front, or says the folder is in use, and exits 1. Two copies would otherwise write
  the same memory cards and build into the same staging folder;
- `extermination.log` is the run's output when the app was started from Finder (the
  previous run's is `extermination.prev.log`); started from a terminal it prints there.

At launch the app checks the data: the stamp's format against `EM_ASSETS_FORMAT`
(`src/em_data_root.h`) and every file of `tools/asset_required.txt`, which the Makefile
compiles in (`build/gen/em_asset_required.inc`). Missing, incomplete or outdated data starts
the setup.

## First launch: the setup window

`src/platform/mac/em_app_mac.m`. Before the game window exists, a window explains that the
app contains no game data and asks for a disc image (.iso): chosen with "Choose Disc
Image…", dropped on the window, or dropped on the app's icon / Open With (the bundle declares
`public.iso-image` as an alternate handler). Choosing one checks it at once
(`src/em_disc_check.c`, the same rule as `tools/setup_assets.py`): an ISO 9660 image whose
SYSTEM.CNF boots SCUS_971.12 with the pinned SHA-1. Each wrong case gets its own answer: not
a disc image; a raw 2352-byte `.bin` (convert to .iso); not a PlayStation 2 disc; another PS2
game (its product code and region from SYSTEM.CNF, e.g. "SLES-12345 (Europe (PAL))"); a
modified or rebuilt Extermination. "Make Game Data" then runs the build on a background
thread with a progress bar and the step's name; a failure shows the reason, "Show Log" and
"Try Again". When the data is in place the game starts. Quit (or Cmd-Q, or the close button)
during a build asks first and stops the build's helper process.

The build itself is `src/em_data_install.c`: disc check, free space (2 GB asked, the data is
about 1.2 GB), `em_assets_build(disc, <root>/assets.building, progress, ud)`, the required-file
check, the stamp, then `assets.building` replaces `assets/` by renames (an older `assets/`
stays usable until the new one is complete) and the old one is removed.

### The asset builder

The setup calls exactly `int em_assets_build(const char *disc_path, const char *out_dir,
void (*progress)(int done, int total, const char *step, void *ud), void *ud);` from
`src/assetbuild/em_assets.h`. The Makefile links the native builder by default (`ASSETBUILD=native`,
docs/NATIVE_ASSETS.md: all 244 recipe steps in C, about 40 s from the disc image). `make app
ASSETBUILD=stub` links `src/assetbuild/em_assets_stub.c` instead, which runs
`tools/setup_assets.py --disc <image>` in the checkout the executable was built in and clones that
checkout's `assets/` into `out_dir`. The stub is a developer tool: a player's machine has no checkout and no Python, so
`make app-zip` refuses to package it (`APP_ALLOW_STUB=1` for a test build).

What the setup expects of the builder:
- `out_dir` is the folder that becomes the data root's `assets/` (its files are `out_dir/<path
  without assets/>`); it does not exist when the call starts; the builder makes it;
- 0 on success; nonzero on failure, with the reason on stderr (the log);
- `progress` is called from the builder's thread, any number of times, with `done < total`
  while a step runs; the setup marshals it to the window;
- it may take its time; it needs no network and writes nothing outside `out_dir`.
`em_data_install.c` picks up `assetbuild/em_assets.h` by itself (`__has_include`).

Developer switches of the setup (none is a player option): `EM_DATA_DIR=<dir>`;
`EM_SETUP_DISC=<image>` runs the setup without a window and then starts the game (scripted
installs, the tests); `EM_SETUP_SNAPSHOT=<file.png>` (with `EM_SETUP_SNAPSHOT_DISC=<image>`,
`EM_SETUP_SNAPSHOT_DARK=1`, `EM_SETUP_SNAPSHOT_STATE=progress`) draws the setup window into a
PNG without showing it and quits; `EM_SETUP_REBUILD=1` runs the setup even when the data checks
out (read once and cleared, so the game never sees it); `EM_APP_REBUILD_ON_EXIT=1` acts as if
"Rebuild Game Data…" was chosen (the relaunch after the run);
`EM_DISC_ELF=<file>` takes the boot ELF from that file (a rebuilt image, as `setup_assets.py
--elf`); the stub's `EM_ASSETS_STUB_CHECKOUT`, `EM_ASSETS_STUB_PYTHON` and `EM_ASSETS_STUB_DRY=1`
(list the recipe as progress and clone the existing `assets/`, writing nothing in the checkout).

## The app around the game

`src/platform/mac/em_platform_mac.m`, shared with every windowed run unless noted:

- **Menu bar**: Extermination (About, Rebuild Game Data…, Hide, Hide Others, Show All, Quit
  Cmd-Q) and Window
  (Minimize, Zoom, Enter Full Screen Ctrl-Cmd-F). Hide and Minimize have no Command shortcut:
  Command is a game key (the keyboard's walk hold), so Command + H (a right-stick key) must
  not hide the game.
- **Rebuild Game Data…** (the player's app only; enabled while the game runs): for a damaged
  install or a new builder. It asks first, then the game quits through the quit path below,
  `main` starts the app again (`em_app_relaunch_for_rebuild`: the same executable, with
  `EM_SETUP_REBUILD=1`) and the setup window opens in its rebuild form over the good data. The
  build replaces the data only when the new data is complete; Cancel (or the close button)
  goes back to the game with the data there; the saves are never touched.
- **Quitting**: in the app (USER / EXPLICIT) Cmd-Q, the close button and Escape ask "Quit
  Extermination? Progress since your last save will be lost." In a checkout they quit at once
  as before. Escape in full screen leaves full screen first. The Dock's Quit, logout and
  shutdown quit without asking. Every quit waits for a save in progress: while the memory
  card is being written (a descriptor open, or a change less than 1 s ago) the frame loop
  keeps running and quits when the card is quiet ("quit: waiting for the memory card to
  finish"; at most about 10 s), so quitting from the save screen never leaves half a save
  (`em_frame_set_quit_gate`, `em_memcard_changing`).
- **Full screen**: the green button or Ctrl-Cmd-F; the 4:3 picture is pillarboxed by the
  renderer as in any window size. The choice, the window's size and its place are kept for the
  next launch (shown windows only; headless test windows never read or write them).
- **Focus**: when the window stops receiving keys (Cmd-Tab, another window), every held key
  is released (`EM_EVENT_FOCUS_LOST`, `em_input_handle_event`), so the player does not keep
  running with a key whose release went elsewhere. A controller reads neutral while the app is
  not frontmost (macOS stops sending its input then).
- **Display sleep**: while the game window is in front, the display does not sleep (a
  controller's input is not user activity to macOS; an `NSProcessInfo` activity).
- **Keyboard by position**: letters and digits map by the key's place (the US layout's key
  there), so WASD, IJKL and the rest sit in the same place on AZERTY, QWERTZ or Dvorak.
- **The pointer** hides while keys are pressed and in full screen, until the mouse moves.
- **When the game stops on its own** (a fail-stop, or a file it cannot read): in the app the
  run ends and an alert says what happened, with the log's last lines and "Show Log". A
  checkout keeps the old behaviour (the scene task stops and the window stays).

None of this changes what the game computes; it is host presentation and input handling.

## Building and testing

    make app                               # build/Extermination.app, this Mac's architecture, ad-hoc signed
    make app APP_ARCHS="arm64 x86_64"      # universal
    make app-zip [APP_VERSION=0.1.0]       # build/Extermination-<version>-macos.zip (refused with the stub)
    make test-app                          # headless bundle checks, ~20 s (tools/test_macos_app.py)
    make test-disc-check                   # the disc check on synthetic images (+ the local image)
    make test-mac-platform                 # window input: keys by position, modifiers, quit, Escape

`make test-app` never shows a window and never touches the real `~/Library`: it runs the
bundle with `HOME` in `build/test_app/`, checks the missing-data report, installs the data
through a whole native setup from the decomp's disc image (the stub's dry run in an
`ASSETBUILD=stub` build), passes the New Game control test from the data folder (30 input
ticks travel 9.599849), then the second launch, the rebuild (the relaunch and the setup over
good data, around the title's OPTIONS test), an outdated stamp, a missing file, and a second
copy refused while the folder's lock is held.

The app is built with `-mmacosx-version-min=11.0` (GameController's `GCController.current`
is macOS 11) into its own objects (`build/app-obj-<archs>/`). Info.plist comes from
`tools/macos/Info.plist.in` (bundle id `com.exterminationport.game`, the iOS app's; version
`APP_VERSION`, build = commit count, `EMSourceCommit`).

CI: `.github/workflows/macos-app.yml` (macOS runner, never a disc): zero-warning build,
`test-input` and `test-disc-check`, the universal app, a test zip as a workflow artifact; on
a `v*` tag a draft release, refused while the stub builder is linked.

Removing the app: delete `Extermination.app` and the data folder
(`~/Library/Application Support/Extermination`; it holds the saves too) and the app's
preferences (`defaults delete com.exterminationport.game`: the window's place and full screen).

## Signing and notarization (needs the user's Apple Developer ID)

Without it the app is ad-hoc signed: it runs on the Mac that built it, but a downloaded copy
is quarantined and Gatekeeper refuses to open it ("cannot be opened because Apple cannot check
it"; the player can still open it with right-click > Open or System Settings > Privacy &
Security). `tools/macos/sign_and_notarize.sh` signs with a Developer ID and the hardened
runtime (no entitlements needed), notarizes, staples and remakes the zip; the release job runs
it when the secrets `MACOS_CERT_P12`, `MACOS_CERT_PASSWORD`, `MACOS_SIGN_IDENTITY`,
`APPLE_ID`, `APPLE_TEAM_ID`, `APPLE_APP_PASSWORD` exist. Nobody has run it yet.

## Release checklist

1. The native asset builder is linked (`ASSETBUILD_SRC`), and a setup from a real,
   unmodified disc image on a clean account works end to end.
2. `EM_ASSETS_FORMAT` (`src/em_data_root.h`) is bumped if any file the game opens changed
   since the last release (the asset freshness map, `tools/asset_exporters.json`, says which
   steps changed), so players' older data is rebuilt instead of misread.
3. `make test-app`, the level smoke, the user's runs: as for any milestone.
4. Tag `v<version>`; the release job builds, signs and notarizes when the secrets exist, and
   makes a draft release to review.
