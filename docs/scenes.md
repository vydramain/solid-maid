# Solidmaid scene files

`scenes/home.scene.toml`, `scenes/street.scene.toml` and
`scenes/factory.scene.toml` contain the gameplay placements for their areas.
They use the component-based scene format supported by the PDK 2.6 kit.
The project manifest (`disc.toml`) lists these three scene files individually
and leaves local drafts such as `scenes/main.scene.toml` outside the disc.

## File structure

A scene starts with `[scene]`, then declares objects and their components.
Each `[[object]]` has a stable `id` and a `parent` field. An empty `parent`
marks a root object. Each `[[component]]` uses its `object` field to refer
to its owner by ID. Put the game's `sm_*` fields in the `solid_maid` component
and keep the `[scene]` header empty. The optional `name` component provides the
label shown in the editor.

The chandelier in `home.scene.toml` is a billboard placement.

```toml
[scene]

[[object]]
id = "2df9f90c"
parent = ""

[[component]]
object = "2df9f90c"
name = "solid_maid"
sm_texture = "home_furniture.mppctex"
sm_kind = "billboard"
sm_uv = "CHANDELIER"

[[component]]
object = "2df9f90c"
name = "name"
text = "Chandelier"

[[component]]
object = "2df9f90c"
name = "transform"
position = [1.7, 2.26, 2.05]
rotation = [0, 0, 0]
scale = [0.6, 0.44, 0.3]
```

Every object needs the `solid_maid` component. The editor preserves its
fields when saving the scene, and the game reads them when loading the area.
The `transform` component provides position, rotation in degrees and scale.
The loader defaults to zero position and rotation and unit scale. For
billboards, scale X and Y are full width and height, which the game converts
to half extents. For decals, scale X is the full size and position Y is the
height. Triggers use scale X and Z as full extents, and interactables use
scale X as the interaction diameter. Every kind uses position. Player start
also uses rotation Y as its yaw.

## Solidmaid component fields

Every placement has `sm_kind`. Use a disc texture resource name, such as
`home_furniture.mppctex`, for `sm_texture` on billboards and decals. The
optional `sm_tint` is an RGB triplet in the range 0 to 255 and defaults
to white.

| `sm_kind` | Required game field | Data read from transform |
| --- | --- | --- |
| `billboard` | `sm_uv` | Position, scale X/Y |
| `decal` | `sm_uv` | Position, scale X |
| `trigger` | `sm_trigger` | Position, scale X/Z |
| `interactable` | `sm_interact` | Position, scale X |
| `lamp` | `sm_index` (0..4) | Position |
| `enemy_spawn` | none | Position |
| `brick_spawn` | none | Position |
| `player_start` | none | Position, rotation Y |

`sm_min_shifts` and `sm_max_shifts` are optional integer bounds on
`shifts_remaining`. The game includes both endpoints. Omit a bound to leave
that side unlimited. For example, setting both bounds to 5 enables the
television interactable only while the player has five shifts left.

The UV, trigger and interaction names must match the values in the game
loader. Unknown kinds, resources or names on an active placement stop the
area from loading. See [the scene loader](../src/sm_scene_file.cpp).

The C++ builders in `src/sm_level_home.cpp`, `src/sm_level_street.cpp` and
`src/sm_level_factory.cpp` define the area architecture and colliders.

Moving full geometry authoring into scenes remains a future direction. It
would require scene and editor support for textured surfaces, UV rectangles
and volumes before the existing C++ geometry and collision builders could be
replaced.

## Editing and checking

From the project directory, set `MPPC_ROOT` to the console checkout and pass
the project directory to the editor wrapper as its positional argument.

```sh
export MPPC_ROOT=/path/to/3dmppc-polymer
"$MPPC_ROOT/build-dev/pconsole/3dmppc-editor" "$PWD"
```

In **Scene**, right-click the displayed scene filename and choose **Open Scene**.
Use **Ctrl+Shift+S** to save pending changes, **Ctrl+B** to build and **F5**
to run the latest successful editor build.

Run these scripts from the project directory.

```sh
tests/check-scene-packaging.sh
tests/run_tests.sh --scenes
```

The packaging check inspects and burns a clean copy of the project and a
second copy with a draft. It verifies that each image contains exactly the
three gameplay scenes. Pass a path to a draft scene as the script's first
argument to use it in place of the built-in fixture.

`--scenes` runs the targeted placement and round-trip checks. By default it
uses the PDK scene writer. Pass a directory containing editor-saved copies of
`home.scene.toml`, `street.scene.toml` and `factory.scene.toml` after
`--scenes` to check those files.

See the [README build instructions](../README.md#burning-and-the-web-build)
for direct inspection, a native build and a headless playthrough.
