#include "sm_scene_file.hpp"

#include <cstdio>
#include <limits>
#include <string>
#include <vector>

#include "pdk/rv_err.h"
#include "pdkkit/scene/rv_scene.hpp"

#include "sm_assets.hpp"
#include "sm_atlas.hpp"

namespace solidmaid {
namespace {

using rv_pdklib::rv_manifest_tree_entry;
using rv_pdklib::rv_manifest_value_kind;
using rv_pdkkit::rv_scene;
using rv_pdkkit::rv_scene_object;
using rv_pdkkit::rv_scene_parse;

using sm_entries = std::vector<rv_manifest_tree_entry>;

// The transform rotation is in degrees (rv_scene.hpp); rv_scene's Ry and
// sm_forward() both rotate a +z-facing vector by the same angle in the same
// direction, so player_yaw is this angle in radians with no sign flip.
constexpr float SM_PI = 3.14159265358979323846f;
constexpr float SM_DEG_TO_RAD = SM_PI / 180.0f;

// ponytail: only the UV rects a billboard or decal has needed so far
// (src/sm_level_home.cpp); grow this one name at a time as each area's
// placements move into a scene file (docs/scenes.md, stage 1).
struct sm_uv_name {
  const char *name;
  sm_uvrect rect;
};
constexpr sm_uv_name SM_UV_NAMES[] = {
    {"CHANDELIER", SM_UV_CHANDELIER},
    {"BRICK_WORLD", SM_UV_BRICK_WORLD},
    {"PIPE_WORLD", SM_UV_PIPE_WORLD},
    {"LINO_DENTS", SM_UV_LINO_DENTS},
    {"LINO_RING", SM_UV_LINO_RING},
    {"LINO_BED", SM_UV_LINO_BED},
    {"MANHOLE", SM_UV_MANHOLE},
    {"PUDDLE", SM_UV_PUDDLE},
    {"MUD", SM_UV_MUD},
    {"CROSSING", SM_UV_CROSSING},
    {"FLOOR_BOX", SM_UV_FLOOR_BOX},
    {"COOLANT", SM_UV_COOLANT},
};

struct sm_name_id {
  const char *name;
  int id;
};
constexpr sm_name_id SM_TRIGGER_NAMES[] = {
    {"leave_home", SM_TRIGGER_LEAVE_HOME},
    {"enter_factory", SM_TRIGGER_ENTER_FACTORY},
    {"return_home", SM_TRIGGER_RETURN_HOME},
    {"approach_board", SM_TRIGGER_APPROACH_BOARD},
};
constexpr sm_name_id SM_INTERACT_NAMES[] = {
    {"brick", SM_INTERACT_BRICK},
    {"pipe", SM_INTERACT_PIPE},
    {"television", SM_INTERACT_TELEVISION},
    {"assembly", SM_INTERACT_ASSEMBLY},
};

bool find_texture(const std::string &name, sm_tex_id &out) {
  if (name.empty()) {
    out = SM_TEX_COUNT;
    return true;
  }
  out = sm_assets_texture_by_resource(name);
  return out != SM_TEX_COUNT;
}

bool find_uv(const std::string &name, sm_uvrect &out) {
  for (const sm_uv_name &e : SM_UV_NAMES) {
    if (name == e.name) {
      out = e.rect;
      return true;
    }
  }
  return false;
}

bool find_id(const sm_name_id *table, std::size_t count, const std::string &name, int &out) {
  for (std::size_t i = 0; i < count; ++i) {
    if (name == table[i].name) {
      out = table[i].id;
      return true;
    }
  }
  return false;
}

const rv_manifest_tree_entry *find_entry(const sm_entries &entries, const char *key) {
  for (const rv_manifest_tree_entry &e : entries) {
    if (e.key == key) {
      return &e;
    }
  }
  return nullptr;
}

bool entry_string(const sm_entries &entries, const char *key, std::string &out) {
  const rv_manifest_tree_entry *e = find_entry(entries, key);
  if (e == nullptr || e->value.kind != rv_manifest_value_kind::string) {
    return false;
  }
  out = e->value.str;
  return true;
}

// Absent is fine and leaves `out` at whatever the caller seeded it with;
// present-but-wrong-kind is not.
bool entry_int(const sm_entries &entries, const char *key, int &out) {
  const rv_manifest_tree_entry *e = find_entry(entries, key);
  if (e == nullptr) {
    return true;
  }
  if (e->value.kind != rv_manifest_value_kind::integer) {
    return false;
  }
  out = static_cast<int>(e->value.num);
  return true;
}

int64_t sm_scene_fail(const char *origin, const std::string &id, const std::string &what) {
  std::fprintf(stderr, "%s: object '%s' %s\n", origin, id.c_str(), what.c_str());
  return RV_ERR_INVAL;
}

} // namespace

int64_t sm_scene_file_parse(std::string_view text, const char *origin, int shifts_remaining, sm_scene &out) {
  std::string error;
  rv_scene scene;
  if (rv_scene_parse(std::string(text), origin, scene, error) != 0) {
    std::fprintf(stderr, "%s", error.c_str());
    return RV_ERR_INVAL;
  }

  for (std::size_t index = 0; index < scene.objects.size(); ++index) {
    const rv_scene_object &object = scene.objects[index];
    const sm_entries *game_fields = nullptr;

    // Absent fields keep the defaults: position and rotation 0, scale 1. The numbers go
    // straight to float, not through Q20.12, so 0.1 stays 0.1f as before the port.
    rv_pdklib::rv_vec3 position{0, 0, 0};
    rv_pdklib::rv_vec3 rotation{0, 0, 0};
    rv_pdklib::rv_vec3 scale{1, 1, 1};
    for (const rv_pdkkit::rv_scene_component &component : scene.components) {
      if (component.object != static_cast<int32_t>(index)) {
        continue;
      }
      if (component.name == "solid_maid") {
        game_fields = &component.fields;
      }
      if (component.name != "transform") {
        continue;
      }
      for (const rv_manifest_tree_entry &field : component.fields) {
        rv_pdklib::rv_vec3 *target = field.key == "position" ? &position
            : field.key == "rotation"                         ? &rotation
            : field.key == "scale"                            ? &scale
                                                              : nullptr;
        if (target == nullptr) {
          continue;
        }
        if (field.value.kind != rv_manifest_value_kind::numbers || field.value.nums.size() != 3) {
          return sm_scene_fail(origin, object.id, "has a transform " + field.key + " that is not three numbers");
        }
        *target = rv_pdklib::rv_vec3{static_cast<float>(field.value.nums[0]), static_cast<float>(field.value.nums[1]),
            static_cast<float>(field.value.nums[2])};
      }
    }

    if (game_fields == nullptr) {
      return sm_scene_fail(origin, object.id, "has no solid_maid component");
    }
    const sm_entries &entries = *game_fields;

    int min_shifts = std::numeric_limits<int>::min();
    int max_shifts = std::numeric_limits<int>::max();
    if (!entry_int(entries, "sm_min_shifts", min_shifts)) {
      return sm_scene_fail(origin, object.id, "sm_min_shifts must be an integer");
    }
    if (!entry_int(entries, "sm_max_shifts", max_shifts)) {
      return sm_scene_fail(origin, object.id, "sm_max_shifts must be an integer");
    }
    if (shifts_remaining < min_shifts || shifts_remaining > max_shifts) {
      continue;
    }

    std::string kind;
    if (!entry_string(entries, "sm_kind", kind)) {
      return sm_scene_fail(origin, object.id, "has no sm_kind");
    }

    std::string texture_name;
    entry_string(entries, "sm_texture", texture_name);
    sm_tex_id texture = SM_TEX_COUNT;
    if (!find_texture(texture_name, texture)) {
      return sm_scene_fail(origin, object.id, "names an unknown texture");
    }

    rv_color tint{255, 255, 255};
    const rv_manifest_tree_entry *tint_entry = find_entry(entries, "sm_tint");
    if (tint_entry != nullptr) {
      if (tint_entry->value.kind != rv_manifest_value_kind::numbers || tint_entry->value.nums.size() != 3) {
        return sm_scene_fail(origin, object.id, "sm_tint must be three numbers");
      }
      tint = rv_color{static_cast<uint8_t>(tint_entry->value.nums[0]), static_cast<uint8_t>(tint_entry->value.nums[1]),
          static_cast<uint8_t>(tint_entry->value.nums[2])};
    }

    if (kind == "billboard") {
      std::string uv_name;
      sm_uvrect uv{};
      if (!entry_string(entries, "sm_uv", uv_name) || !find_uv(uv_name, uv)) {
        return sm_scene_fail(origin, object.id, "names an unknown sm_uv");
      }
      sm_billboard billboard{};
      billboard.centre = position;
      billboard.half_width = scale.x * 0.5f;
      billboard.half_height = scale.y * 0.5f;
      billboard.texture = texture;
      billboard.uv = uv;
      billboard.tint = tint;
      out.billboards.push_back(billboard);
    } else if (kind == "decal") {
      std::string uv_name;
      sm_uvrect uv{};
      if (!entry_string(entries, "sm_uv", uv_name) || !find_uv(uv_name, uv)) {
        return sm_scene_fail(origin, object.id, "names an unknown sm_uv");
      }
      sm_decal decal{};
      decal.centre = position;
      decal.half_size = scale.x * 0.5f;
      decal.y = position.y;
      decal.texture = texture;
      decal.uv = uv;
      decal.tint = tint;
      out.decals.push_back(decal);
    } else if (kind == "trigger") {
      std::string trigger_name;
      int trigger_id = SM_TRIGGER_NONE;
      if (!entry_string(entries, "sm_trigger", trigger_name) ||
          !find_id(SM_TRIGGER_NAMES, std::size(SM_TRIGGER_NAMES), trigger_name, trigger_id)) {
        return sm_scene_fail(origin, object.id, "names an unknown sm_trigger");
      }
      sm_trigger trigger{};
      trigger.area.x0 = position.x - scale.x * 0.5f;
      trigger.area.x1 = position.x + scale.x * 0.5f;
      trigger.area.z0 = position.z - scale.z * 0.5f;
      trigger.area.z1 = position.z + scale.z * 0.5f;
      trigger.id = static_cast<sm_trigger_id>(trigger_id);
      trigger.active = true;
      out.triggers.push_back(trigger);
    } else if (kind == "interactable") {
      std::string interact_name;
      int interact_kind = SM_INTERACT_NONE;
      if (!entry_string(entries, "sm_interact", interact_name) ||
          !find_id(SM_INTERACT_NAMES, std::size(SM_INTERACT_NAMES), interact_name, interact_kind)) {
        return sm_scene_fail(origin, object.id, "names an unknown sm_interact");
      }
      sm_interactable interactable{};
      interactable.position = position;
      interactable.kind = static_cast<sm_interact_kind>(interact_kind);
      interactable.radius = scale.x * 0.5f;
      interactable.active = true;
      out.interactables.push_back(interactable);
    } else if (kind == "lamp") {
      int index = -1;
      if (!entry_int(entries, "sm_index", index) || index < 0 || index > 4) {
        return sm_scene_fail(origin, object.id, "needs sm_index 0..4");
      }
      sm_lamp lamp{};
      lamp.base = position;
      lamp.index = index;
      out.lamps.push_back(lamp);
    } else if (kind == "enemy_spawn") {
      out.enemy_spawns.push_back(position);
    } else if (kind == "brick_spawn") {
      out.brick_spawns.push_back(position);
    } else if (kind == "player_start") {
      out.player_start = position;
      out.player_yaw = rotation.y * SM_DEG_TO_RAD;
    } else {
      return sm_scene_fail(origin, object.id, "has an unknown sm_kind");
    }
  }
  return RV_OK;
}

int64_t sm_scene_file_load(rv_cd *cd, const char *resource, int shifts_remaining, sm_scene &out) {
  if (cd == nullptr) {
    return RV_ERR_INVAL;
  }
  const int64_t handle = rv_cd_asset_open(cd, resource);
  if (handle < 0) {
    return RV_ERR_NOENT;
  }
  const int64_t size = rv_cd_asset_size(cd, handle);
  if (size < 0) {
    return RV_ERR_NOENT;
  }
  std::vector<uint8_t> bytes(static_cast<std::size_t>(size), 0);
  // asset_read's return value is the authoritative length; asset_size is a
  // hint that may go stale between the two calls (pdk/cd/rv_cd.hpp).
  const int64_t read = rv_cd_asset_read(cd, handle, bytes.data(), size);
  if (read < 0) {
    return RV_ERR_NOENT;
  }
  const std::string text(bytes.begin(), bytes.begin() + read);
  return sm_scene_file_parse(text, resource, shifts_remaining, out);
}

} // namespace solidmaid
