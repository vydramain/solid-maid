# Godot-era archive

Docs and assets from before the project moved to the 3dmppc console. The engine
and all Godot code are deliberately not here: no project files, no `.gd`,
`.tscn` or `.tres`, no `godot-cpp`, no gdextension.

## What is here

- [`docs/`](docs/): GDD v1 and v2 ([`design/`](docs/design/)), the architecture
  ([`architecture/`](docs/architecture/)), the devlog from 2025-11 to 2026-03
  ([`devlog/`](docs/devlog/)), guidelines, howto, instructions, templates,
  [`CROM.md`](docs/CROM.md) and [`SOURCES.md`](docs/SOURCES.md).
- `assets/`: textures, sketches, models (the GLBs are Git LFS pointers), music,
  fonts and references.

Asset history is indexed by [`assets/index.csv`](assets/index.csv). The index
maps 134 source-path/blob versions to 127 unique file contents. Repeated
historical versions reuse the same archived path; additional historical
contents are stored under `assets/history/sha256/`. Five LFS objects are
verified. The index retains each source path, source commit, Git
blob ID and content hash so a file can be traced to its historical version.
`.import` metadata and engine code remain in the Godot branch history; they
are not part of this asset snapshot.

To recover a version, filter `source_path`, choose `source_commit`, then open
`archive_path` relative to the repository root.

## Legacy and reboot

- The legacy top-down 2D prototype is described by
  [`GDD_v1`](docs/design/GDD_v1.md) (a top-down brawler); its 2D art is in
  `assets/textures/` (`outside`, `home`, `factory`, `enemies`, `lampposts`).
- The first-person reboot on Godot 4.5 is [`GDD_v2`](docs/design/GDD_v2.md) and
  the devlog (2025-11-06 to 2026-03-10). The player models and sketches
  (`assets/models/player`, `assets/sketches/player`) belong to it.

The disc in the repository root is the third step: the same game on the 3dmppc
console.

## The full project

The Godot source histories are kept on two local branches. The 2D branch is
`archive/godot-2d` at `54c1ec1` (70 commits); the first-person Godot 3D branch
is `archive/godot-3d` at `8755143` (100 commits). Switch to the relevant branch
to inspect its original project, engine files and import metadata:

```sh
git switch archive/godot-2d
# or
git switch archive/godot-3d
git lfs pull
```
