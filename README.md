# Solidmaid: Alkoldun Vasiliusavich — an mppc disc

A first-person folk-horror shooter set in the post-Soviet 1990s, built as a
`.mppcdisc` for the [3dmppc console](https://github.com/vydramain/3dmppc-polymer).

This repository is the whole disc: its **design** in [`docs/`](docs/), its
**burn manifest** [`disc.toml`](disc.toml), and its **buildable content** in
[`src/`](src/), [`assets/`](assets/), [`data/`](data/) and
[`scripts/`](scripts/). The console lives in its own repository and knows
nothing about this game — see
[its README](https://github.com/vydramain/3dmppc-polymer#readme) for how a disc
is burned and run.

## Layout

```
src/        the game's C++ sources, burned per disc.toml
scenes/     per-area placements (*.scene.toml): billboards, decals, lamps,
            triggers, interactables, spawns, player start
assets/tex/ textures (PNG, baked to IDX4 by mppcbaker)
assets/snd/ sounds (WAV source; burner bakes each to .pcm on the disc)
data/       levels, tuning tables, save schema, loop flags — stub
scripts/    gameplay logic (planned: Lua) — stub
docs/       the design — start at docs/README.md
tools/      build.sh and asset pipeline scripts
tests/      run_tests.sh — unit tests for the disc's pure logic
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
tools/build.sh play [FRAMES]    # burn, run the scripted playthrough
```

Unit tests for the disc's pure logic run with `tests/run_tests.sh`.

Both scripts find the console checkout via `MPPC_ROOT`: reached through a
console's `mppcdiscs/` shelf, they use the checkout above that shelf;
otherwise they default to the sibling directory `../3dmppc-polymer`. Set
`MPPC_ROOT` explicitly if neither applies.

Each area's placements live in `scenes/<area>.scene.toml`, edited in the
3dmppc editor's Scene workspace or by hand; the area's architecture and
colliders stay in `src/sm_level_<area>.cpp`, edited as C++ (see
[`docs/scenes.md`](docs/scenes.md) for the keys) — a malformed scene file
stops the game at load. Sounds start as WAV in `assets/snd/`; the burner
bakes each one to a `.pcm` on the disc, so only the `.wav` is tracked in git.

See the design docs for what goes where:

- [`docs/overview.md`](docs/overview.md) — the game
- [`docs/art-and-audio.md`](docs/art-and-audio.md) — asset budget & pipeline
- [`docs/production.md`](docs/production.md) — milestones

## Budget reminder

Assets here must fit the console: 320×240, 16-bit + dithering, **4/8-bit
paletted textures**, 1 MB VRAM, 2 MB RAM. See
[the console's `specs.md`](https://github.com/vydramain/3dmppc-polymer/blob/master/docs/platform/specs.md).

## Working on this alongside the console

The console repository ignores symlinked discs, so you can put this checkout on
its shelf and keep both under their own version control:

```sh
ln -s "$PWD" ../3dmppc-polymer/mppcdiscs/solid-maid
```
