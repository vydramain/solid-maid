// Solidmaid — the placement half of a scene file (docs/scenes.md, stage 1).
//
// Reads one scene resource and appends its billboards, decals, triggers,
// interactables, lamps, spawns and player start to an sm_scene; the surfaces
// an area's own add_wall/add_floor/add_box calls build stay in C++ and are
// untouched here.
#pragma once

#include <cstdint>
#include <string_view>

#include "pdk/cd/rv_cd.h"

#include "sm_scene.hpp"

namespace solidmaid {

// Parses already-read scene TEXT and appends every placement whose
// sm_min_shifts/sm_max_shifts window includes `shifts_remaining` to `out`.
// `origin` names the text for error messages (a path, or a test's own label).
// Returns RV_OK, or a negative rv_err with the problem printed to stderr — a
// scene that fails to parse is fatal, same as a malformed texture
// (sm_assets.cpp, "Malformed IS fatal, unlike absent").
int64_t sm_scene_file_parse(std::string_view text, const char *origin, int shifts_remaining, sm_scene &out);

// Reads `resource` off the disc (rv_cd_asset_*, sm_assets.cpp's own path) and
// parses it the same way. RV_ERR_NOENT if the resource cannot be read.
int64_t sm_scene_file_load(rv_cd *cd, const char *resource, int shifts_remaining, sm_scene &out);

} // namespace solidmaid
