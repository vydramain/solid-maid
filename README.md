# Solidmaid: Alkoldun Vasiliusavich — an mppc disc

A first-person folk-horror shooter set in the post-Soviet 1990s, built as a
`.mppcdisc` for the [3dmppc console](https://github.com/vydramain/3dmppc-polymer).
The disc targets PDK 2.6 (console commit
`3df70b487eae3e2b39189df542e29c100cd919eb`).

This repository is the whole disc: its **design** in [`docs/`](docs/), its
**burn manifest** [`disc.toml`](disc.toml), and its **buildable content** in
[`src/`](src/), [`assets/`](assets/), [`data/`](data/) and
[`scripts/`](scripts/) (the last two are empty stubs). The console lives in its own repository and knows
nothing about this game — see
[its README](https://github.com/vydramain/3dmppc-polymer#readme) for how a disc
is burned and run.

## Layout

```
disc.toml   the disc manifest: sources, assets, stream music, touch pad, budgets
src/        the game's C++ sources, burned per disc.toml
scenes/     per-area placements (*.scene.toml): billboards, decals,
            lamps, triggers, interactables, spawns, player start
assets/tex/ textures (PNG, baked to IDX4 by mppctexbaker)
assets/snd/ sounds (WAV source; the burner bakes each to .pcm on the disc)
data/       levels, tuning tables, save schema, loop flags: empty stub
scripts/    gameplay logic (planned: Lua): empty stub
docs/       the design: start at docs/README.md
tools/      build.sh, web_perf.mjs and the asset pipeline scripts
tests/      run_tests.sh (unit tests), scene packaging and other checks
archive/    the Godot-era docs and assets, see below
```

## Working on this disc

Build the console once from the console checkout.

```sh
cmake -S . -B build-dev -G Ninja -DCMAKE_BUILD_TYPE=Release -D3DMPPC_DEVTOOLS=ON
cmake --build build-dev
```

From this project directory, set `MPPC_ROOT` to the console checkout and
launch the editor using its build wrapper.

```sh
export MPPC_ROOT=/path/to/3dmppc-polymer
"$MPPC_ROOT/build-dev/pconsole/3dmppc-editor" "$PWD"
```

In **Scene**, right-click the displayed scene filename and choose **Open Scene**
to edit `home`, `street` or `factory`. **Ctrl+Shift+S** saves pending changes,
**Ctrl+B** builds and **F5** runs the latest successful editor build.

Use `tools/build.sh` for headless checks.

```sh
tools/build.sh smoke [FRAMES]   # burn, run headless, dump the last frame
tools/build.sh play [FRAMES]    # burn, run the scripted playthrough (autopilot)
```

The build and test scripts read `MPPC_ROOT`. With no explicit setting, they
use the console checkout above the project's `mppcdiscs/` shelf or look for
a sibling directory named `3dmppc-polymer`.

`disc.toml` packages the three gameplay scenes `home`, `street` and `factory`.
Their placements live in `scenes/<area>.scene.toml`. Each object has a
`solid_maid` component for game data and a `transform` component for position,
rotation and scale. The C++ builders in `src/sm_level_<area>.cpp` define the
area architecture and colliders. A malformed scene file stops the game when
its area loads. See [the scene authoring guide](docs/scenes.md) for the
component fields.

- [Game overview](docs/overview.md)
- [Asset budget and pipeline](docs/art-and-audio.md)
- [Production milestones](docs/production.md)

## Burning and the web build

Run these commands from this project directory with `MPPC_ROOT` set.

```sh
mppc_tools="$MPPC_ROOT/build-dev/pconsole"
"$mppc_tools/mppcinspector" "$PWD"
"$mppc_tools/mppcburner" build "$PWD" -o solid-maid.mppcdisc --baker "$mppc_tools"
```

`mppcinspector` checks the project sources. `mppcburner` builds a disc image
for the native console. To verify that the image includes exactly the three
gameplay scenes with and without an editor draft, run
`tests/check-scene-packaging.sh`.

Run the freshly built native image headlessly with the autopilot for 9000
frames. The subshell uses a fresh memory card and deletes it on exit.

```sh
(
  set -e
  run_dir=$(mktemp -d)
  trap 'rm -rf -- "$run_dir"' EXIT
  SOLIDMAID_AUTOPILOT=1 "$MPPC_ROOT/build-dev/pconsole/3dmppc" \
    --mode=headless --fixed-step --frames 9000 \
    --memcard "$run_dir/memcard.mppccard" solid-maid.mppcdisc
)
```

For a web build, use the burner with the `web` target. The web kit requires
Emscripten. See the console README for setup.

```sh
"$MPPC_ROOT/build-dev/pconsole/mppcburner" build "$PWD" -t web -o web-build
```

Open `web-build/index.html` on desktop or a phone.

## The phone gamepad

On a phone the web page draws an on-screen gamepad, set by `[touch_pad]` in
`disc.toml`. Shown groups: sticks, triggers, face buttons (A, B) and menu
(Menu, View). Hidden: bumpers, D-pad, trackpads, rear buttons and gyro.

| Control | Does |
| --- | --- |
| Left stick | move |
| Right stick | look |
| LT / RT | the left / right hand (swing, throw, pick up) |
| A | confirm (title, ending); hold to assemble |
| B | cancel (on the title it abandons a saved run) |
| Menu | hold to restart the whole game |
| View | toggles the debug overlay |

There is no pause. `tests/check-touch-pad.sh` checks that the manifest keeps
exactly these groups.

## Desktop controls

On desktop, click the game canvas with the mouse to lock the cursor. Press
**Escape** to release it. Keyboard and mouse controls are:

| Control | Does |
| --- | --- |
| WASD | move |
| Mouse | look |
| Left mouse button | right hand (pick up, throw, swing) |
| Right mouse button | left hand |
| F | confirm; hold to assemble |
| E | cancel; on the title, abandon a saved run and start a fresh one |
| R / T | decrease / increase mouse sensitivity by 25 percentage points |
| P (hold) | restart the whole game |
| `[` | toggle the debug overlay |

Mouse sensitivity starts at 100%, ranges from 50% to 200%, and changes in
25-percentage-point steps on the title screen. It is session-local. The phone
gamepad mapping above remains available in the web build.

## Sound

Effects are resident: the bank is about 840 KB of the disc's 1 MiB of sound
memory. Music is streamed from the drive (`[assets.stream]` in `disc.toml`)
one bar after another, so it never takes sound memory.

## Tests and checks

```sh
tests/run_tests.sh                       # unit tests of the pure logic
tests/check-touch-pad.sh                 # burns a copy, checks [touch_pad]
python3 tests/check-budgets.py [--play-log FILE]
node tools/web_perf.mjs <out> [--throttle N] [--seconds S] [--shifts K]
```

`check-budgets.py` recomputes the worst frame from the assets and sources and
compares it with the `[budget.*]` sections of `disc.toml`; the primitive check
needs the log of a `tools/build.sh play` run (`--play-log`), otherwise it is
skipped. `web_perf.mjs` runs a web build under the autopilot in headless
Chromium (needs a Chromium and node 22) and prints the frame interval and the
frame's work per area; `--throttle` is the CPU slowdown (default 1),
`--seconds` the run length (default 30), `--shifts` the shifts left at start.

## Measuring on a phone

The View overlay shows `WORK P99` (the disc's work per frame, including the
console's rasterization) and `IVL >16.7`, the share of frames whose interval
exceeded 16.7 ms. Or attach `chrome://inspect` to the phone's browser.

Performance: the target is a Dimensity 1080 class phone, roughly desktop Chrome
with 4x CPU throttle, with `WORK P99` at most 12 ms. The street fits it
(about 10 to 13 ms at 4x). The factory does not: about 21 to 24 ms at 4x, so
roughly 30 to 40 fps on that class of phone. About 96% of the frame is the
console's software rasterizer; the disc's own logic is about 0.1 ms. Speeding
the factory up means a faster rasterizer or a simpler factory.

## Budgets

The disc states its own needs in `disc.toml`: sound memory 1 MiB
(`[budget.pcca]`), video memory 384 KiB, frame capacity 2048 primitives and
textures up to 256x256 (`[budget.pccv]`). Every texture is IDX4. `[budget.pccg]`
is absent: the disc draws no models. `tests/check-budgets.py` keeps these
numbers honest.

## Archive

[`archive/godot/`](archive/godot/README.md) keeps the Godot-era docs and
assets from before the move to the console, without the engine or its code.

## Jam history

**2025 · Godot 2D.** The earliest surviving commit, dated August 21 in Omsk,
already loops from home through the street and factory and back home. That
fits the *Loop* theme of GMTK Game Jam 2025 (July 30–August 3), which
overlapped with Omsk's Игровое Варенье #4 (August 2–3). The commit came 18 days
after the Omsk jam, so the connection is tentative.
[First prototype's level transitions](https://github.com/vydramain/solid-maid/blob/36c4f99ec74b67bae7da52530bc152c4f8a7ea15/resources/levels/services/Next_Level.gd) ·
[Omsk jam](https://leader-id.ru/events/561991) ·
[GMTK 2025](https://itch.io/jam/gmtk-2025)

**2026 · 3dmppc.** The July 26 design commit (July 25 UTC) describes a jam
version built around *Count Down*. Alkoldun has five factory shifts left.
Later that day in Omsk, the title was shortened to «АЛКОЛДУН» and the
remaining-shifts counter was wired to the game's state. Both commits fall
within the weekend of Omsk's Игровое Варенье #6 (July 25–26), which
overlapped with GMTK Game Jam 2026 (July 22–26).
[Jam design](https://github.com/vydramain/solid-maid/blob/c9945a646d3a86b31ae74d4658771f3b7defc324/docs/overview.md) ·
[Title-screen commit](https://github.com/vydramain/solid-maid/commit/05694579f4646ab242fd3fd603445f11866ba3e3) ·
[Omsk jam](https://leader-id.ru/events/607990) ·
[GMTK 2026](https://itch.io/jam/gmtk-jam-2026)

## Repository lineage

Reference machine: `/data/fst/Repositories/vydramain/solid-maid`; origin:
`git@github.com:vydramain/Solidmaid.git`.

Before this update, local `master` was at `2a791a8`. The
feature branch `3dmppc-polymer-mppcdisc` is at `90de08e`; GitHub `master`
was at baseline commit `8755143` before this update. Local `master` was
fast-forwarded from the feature history, followed
by Godot-asset archive commit `5b15ec4` and the current game-control commit
`3db2544`. The preserved Godot
histories remain on `archive/godot-2d` (`54c1ec1`) and `archive/godot-3d`
(`8755143`).

## Working on this alongside the console

The console repository ignores symlinked discs, so you can put this checkout on
its shelf and keep both under their own version control:

```sh
ln -s "$PWD" ../3dmppc-polymer/mppcdiscs/solid-maid
```
