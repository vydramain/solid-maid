# Solidmaid — scene files

How an area's placements move out of C++ and into data, in two stages. Stage 1
is shipped: `scenes/{home,street,factory}.scene.toml` hold the placements and
the builders read them. Stage 2 is still only a plan.

The files are in the console's form 2.0 (`[scene] version = "2.5"`): each
placement is an `[[object]]` with `id` and `parent` and the disc's `sm_*` keys
(`sm_kind`, `sm_texture`, `sm_uv`, ...), plus `[[component]]` tables for its
`name` and its `transform` (position, rotation, scale). The sections below
say `texture`, `position` and the like for the object's data; in the files the
texture is the object's `sm_texture` key and the numbers are in the `transform`
component.

## What a scene file is for this game

A scene file holds one area's placements — where a wall segment, a billboard,
a trigger, a spawn point sit — and nothing that decides what those things ARE
made of. The console's own dialect (`pdklib/rv_scene`, `rv_scene_parse`) is
generic: a flat, parented list of `group` / `camera` / `mesh` objects with a
transform and, on a mesh, a mesh and a texture name. It knows nothing about
Solidmaid; everything Solidmaid-specific rides in keys the loader does not
recognise and skips, which `rv_scene_parse` already guarantees.

The disc reads its own asset bytes (`rv_cd_asset_*`, same path as `sm_assets`
uses for textures and sound) and hands them to `rv_scene_parse`. This happens
once, on entering an area — the same moment `sm_build_home` /
`sm_build_street` / `sm_build_factory` runs today — not at disc load. Shipping
is `[assets]` in `disc.toml`, alongside the `.pcm` and `.png` globs already
there: `scenes/*.scene.toml`.

## Stage 1: placement to data, architecture stays in C++

Stage 1 moves WHERE things are, not HOW they are built. The `add_floor` /
`add_ceiling` / `add_wall` / `add_box` / `add_collider` helpers, the winding
order they guarantee, and the worn-strip / trace-swap logic all stay exactly
where they are, in the builder — colliders included: `add_collider` is always
called next to the `add_wall`/`add_box` call it protects, so a collider is
architecture, not placement, and stays in C++ through stage 1. A scene file
supplies the numbers the builder used to hardcode for everything else: an
object per `sm_billboard` / `sm_decal` / `sm_trigger` / `sm_interactable` /
`sm_lamp` / spawn point, read once per area entry and turned into the
matching `sm_scene` field.

Every one of those objects is authored as kind `mesh` with `mesh = ""` (the
PDK's unit cube fallback), never `group`: the 3dmppc editor's Scene viewport
only draws and picks mesh objects — a group is a Hierarchy row with no
on-screen box — and the owner needs to see and drag these placements in the
viewport. `scale` carries the FULL size (twice the half-extent fields below);
the game halves it back on load. A point placement (a spawn, the player
start) gets a small fixed marker scale (0.3 on every axis) that the game
ignores. Anything that reads as an atlas card in-game (billboard, decal,
lamp) sets `texture` to that atlas's disc resource name (e.g.
`items.mppctex`) so it shows its real art in the viewport instead of a bare
cube; kinds with no atlas card (trigger, interactable, spawn, player start)
leave `texture` empty.

Surfaces built by `add_wall`/`add_floor`/`add_box` stay code, because a scene
`mesh` object is one mesh with one transform and cannot express four
generated wall pieces around a doorway.

### Mapping table

| sm_scene placement    | object kind | position / rotation / scale carry (scale = full size, game halves it) | texture | Solidmaid keys the editor keeps as unknown           |
| ---------------------- | ----------- | ----------------------------------------------- | ------- | ----------------------------------------------------- |
| `sm_billboard`          | `mesh` (`mesh=""`) | position = centre; scale.x = 2×half_width, scale.y = 2×half_height | atlas resource name | `sm_kind = "billboard"`, `sm_uv`, `sm_tint`            |
| `sm_decal`              | `mesh` (`mesh=""`) | position = centre (y from `y`); scale.x = scale.z = 2×half_size  | atlas resource name | `sm_kind = "decal"`, `sm_uv`, `sm_tint`                |
| `sm_trigger`            | `mesh` (`mesh=""`) | position = area centre; scale.x/z = full extents; rotation unused | (empty) | `sm_kind = "trigger"`, `sm_trigger` (enum name)        |
| `sm_interactable`       | `mesh` (`mesh=""`) | position = position; scale.x = 2×radius            | (empty) | `sm_kind = "interactable"`, `sm_interact` (enum name)  |
| `sm_lamp`               | `mesh` (`mesh=""`) | position = base; scale = 0.3 marker              | atlas resource name | `sm_kind = "lamp"`, `sm_index` (0..4, extinguish order)|
| `enemy_spawns[i]`       | `mesh` (`mesh=""`) | position; scale = 0.3 marker                     | (empty) | `sm_kind = "enemy_spawn"`                              |
| `brick_spawns[i]`       | `mesh` (`mesh=""`) | position; scale = 0.3 marker                     | (empty) | `sm_kind = "brick_spawn"`                              |
| player start/yaw        | `mesh` (`mesh=""`) | position = player_start; rotation.y (degrees) -> player_yaw (radians), no sign flip; scale = 0.3 marker | (empty) | `sm_kind = "player_start"`                             |

Every placement object also carries `sm_min_shifts` / `sm_max_shifts`
(inclusive `shifts_remaining` bounds; absent = always present). This is the
one number the whole game derives from (`sm_state.hpp`, "ONE WRITER"), so it
is the one axis a scene needs to gate existence on — not the derived
`apartment_state()`/`lamp_lit()` booleans the builder computes internally
today. The builder's own conditionals already read as shifts_remaining
ranges once inverted:

- `sm_level_home.cpp`: `if (dressing < 1) { television… } else { trace… }`
  is two objects — the television group with `sm_min_shifts = 5,
  sm_max_shifts = 5`, and the trace group with `sm_min_shifts = 0,
  sm_max_shifts = 4` (`dressing = state.apartment_state()`, i.e.
  `tier = SM_SHIFTS_START - shifts_remaining`, so `dressing < 1` is exactly
  `shifts_remaining == 5`).
- `const bool l1_lit = state.lamp_lit(0);` picking `SM_UV_LAMP_HEAD_LIT` vs
  `SM_UV_LAMP_HEAD_DEAD` becomes two mesh objects on disjoint
  `sm_min_shifts`/`sm_max_shifts` ranges, one per texture, instead of a
  runtime UV swap — `lamp_lit(index)` is `index >= 5 - lamps_lit()`, itself a
  pure function of `shifts_remaining`.

A quad or wall built by `add_*` is not moved in stage 1: it has no single
transform to hold, so it is not in the table above.

### Procedure, one area at a time

For one area (home, then street, then factory):

1. Add `scenes/<area>.scene.toml` holding that area's `sm_billboard` /
   `sm_decal` / trigger / interactable / lamp / spawn / start placements,
   with `sm_min_shifts`/`sm_max_shifts` where the builder varied them.
2. Load it in `sm_build_<area>`, replacing the corresponding hardcoded
   pushes; keep every `add_floor`/`add_wall`/`add_box`/`add_collider` call
   as is.
3. Compare before/after with `tools/build.sh`'s smoke build: a fresh memory
   card, a fixed frame count, `--dump-frame` at the same frame counts and at
   several `shifts_remaining` values (at least one per dressing tier and one
   per lamp transition) — hashes must match exactly, since stage 1 is a pure
   refactor of where the numbers live, not a content change.
4. Move to the next area only once its hashes match at every sampled state.

`scenes/main.scene.toml` (today's placeholder) is retired once all three
areas load their own file.

## Stage 2: full scenes

Out of scope for stage 1 and its own project once undertaken. It needs the
console's own scene format to grow kinds it does not have yet: a textured
quad/wall with a UV rectangle (to take over `add_wall`/`add_floor`/`add_box`
geometry), a billboard kind, and a volume kind (for triggers and colliders —
today's `add_collider` calls move here too, once a volume is a first-class
shape instead of a scaled unit cube standing in for one). It also needs the
3dmppc editor to draw and edit those kinds, not just list objects.
Only once both exist does the builder's own `add_*` architecture retire in
favour of authored geometry; until then stage 1's split (placement in data,
shape in code) stands. Verification is the same idea as stage 1 — identical
`--dump-frame` hashes against the pre-migration build — plus a manual pass in
the editor confirming the new kinds render and round-trip.

## Rules

- A scene file is data: it places things, it never decides what they are
  made of or how the countdown is computed.
- Object ids are stable once authored; nothing outside the scene depends on
  file order.
- A key the console's `rv_scene` parser does not recognise is the game's —
  `rv_scene_parse` already skips unknown keys, and that boundary is exactly
  how `sm_kind`/`sm_uv`/`sm_min_shifts`/etc. get to exist without a console
  change.
- A scene that fails to parse is fatal, same as a malformed texture
  (`sm_assets.cpp`, "Malformed IS fatal, unlike absent"): the disc logs the
  parse error and stops rather than starting an area with placements it
  could not trust.
