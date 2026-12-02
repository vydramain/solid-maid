# Alkoldun

## Introduction

Alkoldun is a first-person folk-horror game about factory shifts,
improvised weapons, and losing light. This repository contains the
source project for the Alkoldun disc (`.mppcdisc`) for
[3dmppc](https://github.com/vydramain/3dmppc-polymer), a fantasy console
developed in a separate repository. Use the prebuilt 3dmppc release to run a
finished disc or to develop and build the game.

![The factory gate in Alkoldun](docs/media/alkoldun-factory-gate.png)

See the [player guide](docs/game/README.md) for what the game is about, how to
play, and the gamepad controls.

## Running a finished disc

Use the `3dmppc` console launcher to open a `.mppcdisc` file. It comes in
both `pconsole.zip` and `pconsole-dev.zip` in the
[latest 3dmppc release](https://github.com/vydramain/3dmppc-polymer/releases/latest).
From the extracted folder, run:

```sh
./3dmppc /path/to/alkoldun.mppcdisc
```

## Obtaining the sources

```sh
git clone https://github.com/vydramain/Solidmaid.git alkoldun
```

The current 3dmppc disc project is on `master`. The two archived Godot
branches are listed in [Development history](#development-history).

## Building the disc

### Preparing the development tools

1. Download `pconsole-dev.zip` from **Assets** in the
   [latest 3dmppc release](https://github.com/vydramain/3dmppc-polymer/releases/latest)
   and extract it.
2. Launch `3dmppc-editor` from the extracted folder.


### Building in 3dmppc Editor

Choose **Project → Open Project…** and select the cloned `alkoldun` folder
that contains `disc.toml`.

In the editor, click **Build** in **Runtime Controls** (or press **Ctrl+B**).
Click **Run** (or press **F5**) to playtest the game inside the editor.
To save a standalone `.mppcdisc` file, switch to the **Burn** layout and
open the **Export** tab, choose **Disc**, select an output folder, and click
**Export**.

### Building from the command line

Run this from the extracted 3dmppc devtools folder. Pass the path to the
project folder that contains `disc.toml`.

```sh
./mppcburner build /path/to/alkoldun-project -o alkoldun.mppcdisc
```

## Repository layout

| Path | Contents |
| --- | --- |
| [`disc.toml`](disc.toml) | Disc manifest with source and asset lists and hardware budgets |
| [`src/`](src/) | C++ game code |
| [`scenes/`](scenes/) | Scene data for the apartment, street, and factory |
| [`assets/`](assets/) | Textures, sound effects, and music |
| [`docs/`](docs/) | Game design notes and the player guide |
| [`tools/`](tools/) and [`tests/`](tests/) | Development tools and project checks |
| [`archive/godot/`](archive/godot/README.md) | Documentation and assets from the Godot versions |

## Development history

**2025 · Godot 2D.** The first prototype took shape at Omsk’s
«Игровое Варенье» №4, held on the same weekend as GMTK Game Jam 2025.
The theme was *Loop*, and the prototype already had music, bricks, and a
route that looped from home to the street, through the factory, and back home.
The first commit appeared 18 days later because the project was uploaded
after the jam.

[Original level transitions](https://github.com/vydramain/solid-maid/blob/36c4f99ec74b67bae7da52530bc152c4f8a7ea15/resources/levels/services/Next_Level.gd)

**After the first jam · Godot 2D and 3D.** Development continued in 2D before
the game was tried in first-person 3D, still in Godot. Both Godot projects
are preserved in separate Git branches.

- [`archive/godot-2d`](https://github.com/vydramain/solid-maid/tree/archive/godot-2d)
  contains the original 2D prototype and its later development.
- [`archive/godot-3d`](https://github.com/vydramain/solid-maid/tree/archive/godot-3d)
  contains the first-person Godot version that preceded the 3dmppc remake.

**2026 · 3dmppc remake.** During Omsk’s «Игровое Варенье» №6, on the same
weekend as GMTK Game Jam 2026, the game was remade in 3D for
fantasy console, 3dmppc. The theme *Count Down* became five factory shifts,
with one streetlight going out after each shift. The title screen took the
short name «АЛКОЛДУН» and showed how many shifts remained.

[Title and shift counter](https://github.com/vydramain/solid-maid/commit/05694579f4646ab242fd3fd603445f11866ba3e3)
