# Solidmaid: Alkoldun Vasiliusavich — an mppc disc

A first-person folk-horror shooter set in the post-Soviet 1990s, built as a
`.mppcdisc` for the [3dmppc console](https://github.com/vydramain/3dmppc-polymer).
The disc needs a console with PDK 2.5 or a later 2.x; its manifest and scene files are in the 2.x form.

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
scenes/     per-area placements (*.scene.toml, form 2.0): billboards, decals,
            lamps, triggers, interactables, spawns, player start
assets/tex/ textures (PNG, baked to IDX4 by mppctexbaker)
assets/snd/ sounds (WAV source; the burner bakes each to .pcm on the disc)
data/       levels, tuning tables, save schema, loop flags: empty stub
scripts/    gameplay logic (planned: Lua): empty stub
docs/       the design: start at docs/README.md
tools/      build.sh, web_perf.mjs and the asset pipeline scripts
tests/      run_tests.sh (unit tests), check-touch-pad.sh, check-budgets.py
archive/    the Godot-era docs and assets, see below
```

## Working on this disc

Build the console once, from the console repository:

```sh
cmake -S . -B build-dev -G Ninja -DCMAKE_BUILD_TYPE=Release -D3DMPPC_DEVTOOLS=ON
cmake --build build-dev
```

The normal way to work on this disc is the editor: open this directory in
`build-dev/pconsole/3dmppc-editor`, then Build and Run.

For headless checks, use `tools/build.sh`:

```sh
tools/build.sh smoke [FRAMES]   # burn, run headless, dump the last frame
tools/build.sh play [FRAMES]    # burn, run the scripted playthrough (autopilot)
```

Both scripts and the tests find the console checkout via `MPPC_ROOT`: reached
through a console's `mppcdiscs/` shelf, they use the checkout above that shelf;
otherwise they default to the sibling directory `../3dmppc-polymer`. Set
`MPPC_ROOT` explicitly if neither applies.

Each area's placements live in `scenes/<area>.scene.toml`, edited in the
3dmppc editor's Scene workspace or by hand; the area's architecture and
colliders stay in `src/sm_level_<area>.cpp`, edited as C++ (see
[`docs/scenes.md`](docs/scenes.md) for the keys). A malformed scene file
stops the game at load.

See the design docs for what goes where:

- [`docs/overview.md`](docs/overview.md): the game
- [`docs/art-and-audio.md`](docs/art-and-audio.md): asset budget and pipeline
- [`docs/production.md`](docs/production.md): milestones

## Burning and the web build

```sh
mppcburner build <disc-directory> -o solid-maid.mppcdisc
mppcburner build <disc-directory> -t web -o <out>
```

The first writes a disc image for the native console. The second writes the
console as a web page: open `<out>/index.html` on desktop or a phone. The web kit needs Emscripten; see the console's
README.

## The phone gamepad

On a phone the web page draws an on-screen gamepad, set by `[touch_pad]` in
`disc.toml`. Shown groups: sticks, triggers, face buttons (A, B) and menu
(Menu, View). Hidden: bumpers, D-pad, trackpads, rear buttons and gyro.

| Control | Does |
| --- | --- |
| Left stick | move |
| Right stick | look |
| LT / RT | the left / right hand (swing, throw, pick up, work) |
| A | confirm (title, ending) |
| B | cancel (on the title it abandons a saved run) |
| Menu | hold to restart the whole game |
| View | toggles the debug overlay |

There is no pause. `tests/check-touch-pad.sh` checks that the manifest keeps
exactly these groups.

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

## Working on this alongside the console

The console repository ignores symlinked discs, so you can put this checkout on
its shelf and keep both under their own version control:

```sh
ln -s "$PWD" ../3dmppc-polymer/mppcdiscs/solid-maid
```
