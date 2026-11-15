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

The whole Godot project, with its history, is at the tag `archive/godot-master`:

```sh
git checkout archive/godot-master
git lfs pull
```
