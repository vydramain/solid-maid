#include "sm_assets.hpp"

#include <cstring>
#include <vector>

#include "pdk/cd/rv_cd.h"
#include "pdk/cv/rv_texture.h"
#include "pdk/rv_err.h"
#include "pdklib/rv_textures/rv_mppctex.hpp"

#include "sm_scene.hpp"

namespace solidmaid {
namespace {

struct sm_tex_desc {
  const char *resource;
  bool tiered;
};

// The manifest from docs/art-and-audio.md, in load order. `tiered` is false for
// anything that must stay readable when the town goes dark: the HUD, the font,
// and the smoke atlas (which carries the self-lit pre-warm ring).
constexpr sm_tex_desc SM_TEXTURES[SM_TEX_COUNT] = {
    {"home_walls.mppctex", true},
    {"home_floor.mppctex", true},
    {"home_furniture.mppctex", true},
    {"home_window.mppctex", true},
    {"home_door.mppctex", true},

    {"street_facade.mppctex", true},
    {"street_ground.mppctex", true},
    {"street_props.mppctex", true},
    {"street_lamp.mppctex", true},
    {"light_pool.mppctex", false},
    {"sky.mppctex", true},
    {"gate.mppctex", true},

    {"factory_walls.mppctex", true},
    {"factory_floor.mppctex", true},
    {"factory_machines.mppctex", true},
    {"factory_board.mppctex", false},
    {"factory_signs.mppctex", true},
    {"lamppost_parts.mppctex", true},

    {"kipuchka.mppctex", true},
    {"smoker.mppctex", true},
    {"smoke.mppctex", false},

    {"items.mppctex", true},
    {"hands.mppctex", true},
    {"hud.mppctex", false},
    {"font.mppctex", false},
};

// One scene resource per sm_area (docs/scenes.md), read once at load().
// Indexed by sm_area, not looped over SM_TEX_COUNT-style, since there are
// only three and each has a fixed slot in scene_texts_.
constexpr const char *SM_SCENE_RESOURCES[3] = {
    "home.scene.toml",
    "street.scene.toml",
    "factory.scene.toml",
};

// docs/art-and-audio.md: each tier "drops a little saturation and one warm hue
// from the environment ramp, shifting the street toward cold grey-blue". The
// floor never reaches zero — tier 5 still keeps well over half the light,
// because the countdown removes pools of light, not the ability to see.
// The darkening ramp, one entry per shift. It ACCELERATES rather than stepping
// evenly, and that is the whole point: an even 0.05 a shift is a slope nobody
// notices from inside, because each shift only ever gets compared to the one
// before it. Widening the step as the count runs down means every shift is a
// bigger drop than the last, so the descent is felt in the moment and shift 5
// is not merely the darkest by arithmetic but by a clear margin.
//
// The floor is safe to push this low because of what sm_palette_tier_entry does
// with it: `keep` is luminance SQUARED, and k = level + (1 - level) * keep, so a
// full-brightness texel comes out at k = 1 at EVERY tier. The ramp takes the
// facades, the asphalt and the concrete; it never touches a lamp core, a lit
// window or the pre-warm ring. That is what lets shift 5 be nearly lightless and
// still be playable — the only things left legible are the things meant to lead.
constexpr float SM_TIER_LEVEL[SM_TIER_COUNT] = {0.72f, 0.64f, 0.55f,
                                                0.45f, 0.34f, 0.22f};
// Colour drains with the light, on the same accelerating curve. Late shifts are
// not just darker, they are colder — the sodium warmth is the first thing a
// failing grid loses.
constexpr float SM_TIER_WARMTH[SM_TIER_COUNT] = {1.00f, 0.95f, 0.89f,
                                                 0.83f, 0.76f, 0.68f};

uint16_t read_u16(const uint8_t *p) {
  return static_cast<uint16_t>(p[0] | (static_cast<uint16_t>(p[1]) << 8));
}

void write_u16(uint8_t *p, uint16_t value) {
  p[0] = static_cast<uint8_t>(value & 0xFF);
  p[1] = static_cast<uint8_t>((value >> 8) & 0xFF);
}

bool read_resource(rv_cd *cd, const char *name,
                   std::vector<uint8_t> &out) {
  if (!cd)
    return false;
  const int64_t handle = rv_cd_asset_open(cd, name);
  if (handle < 0)
    return false;
  const int64_t size = rv_cd_asset_size(cd, handle);
  if (size < 0)
    return false;

  out.assign(static_cast<std::size_t>(size), 0);
  // asset_read's return value is the authoritative length; asset_size is a
  // hint that may go stale between the two calls (pdk/cd/rv_cd.hpp).
  const int64_t read = rv_cd_asset_read(cd, handle, out.data(), size);
  if (read < 0)
    return false;
  out.resize(static_cast<std::size_t>(read));
  return true;
}

} // namespace

sm_tex_id sm_assets_texture_by_resource(std::string_view name) {
  for (int i = 0; i < SM_TEX_COUNT; ++i) {
    if (name == SM_TEXTURES[i].resource) {
      return static_cast<sm_tex_id>(i);
    }
  }
  return SM_TEX_COUNT;
}

uint16_t sm_palette_tier_entry(uint16_t entry, int tier) {
  // A NEGATIVE tier means untiered: the authored image, byte for byte, and the
  // only way to get it. That is what the HUD, the font, the light pool and the
  // smoke atlas ask for — things that must stay readable when the town is at its
  // darkest. Tier 0 is NOT that: shift 1 already sits a little under the
  // authored brightness, because the ramp has to have somewhere to descend
  // FROM, and a first shift at full brightness makes the second look like a bug
  // rather than like a night drawing in.
  if (tier < 0)
    return entry;
  if (tier >= SM_TIER_COUNT)
    tier = SM_TIER_COUNT - 1;

  // 0000h is the cut-out hole and must survive every tier untouched: darkening
  // a hole would turn it into a drawn pixel and put an opaque square around
  // every sprite in the game.
  if (entry == 0)
    return 0;

  const int r = entry & 0x1F;
  const int g = (entry >> 5) & 0x1F;
  const int b = (entry >> 10) & 0x1F;

  const float level = SM_TIER_LEVEL[tier];
  const float warmth = SM_TIER_WARMTH[tier];

  // HIGHLIGHTS SURVIVE THE RAMP. A flat multiply drags a lamp's glass down
  // together with the asphalt around it and the whole frame goes muddy. Instead
  // the scale is blended back toward 1 by the entry's OWN brightness: a dark
  // surface takes the full darkening, and something already near the top of the
  // range — mercury glass, a lit window, a hot filament — keeps very nearly what
  // it had. That is what lets the base level drop this far without the lamps
  // going with it.
  //
  // Luminance is weighted the way the eye resolves it, and the way the baker's
  // own quantiser does: green dominates, blue barely counts.
  const float lum = static_cast<float>(r * 3 + g * 6 + b * 1) / (31.0f * 10.0f);
  const float keep = lum * lum;
  const float k = level + (1.0f - level) * keep;

  int nr = static_cast<int>(static_cast<float>(r) * k * warmth + 0.5f);
  int ng = static_cast<int>(static_cast<float>(g) * k + 0.5f);
  int nb = static_cast<int>(static_cast<float>(b) * k + 0.5f);
  if (nr > 31)
    nr = 31;
  if (ng > 31)
    ng = 31;
  if (nb > 31)
    nb = 31;
  if (nr < 0)
    nr = 0;
  if (ng < 0)
    ng = 0;
  if (nb < 0)
    nb = 0;

  uint16_t packed = static_cast<uint16_t>(nr | (ng << 5) | (nb << 10));
  // The black trap (pdk/tools/mppcbaker/README.md): an OPAQUE colour must never
  // encode to 0000h, or the darkest corner of a texture turns into a window.
  // The baker nudges to 0001h at bake time; the ramp has to do it again,
  // because it is the ramp that walks colours toward black.
  if (packed == 0)
    packed = 1;
  return packed;
}

int64_t sm_assets::load(rv_pdko *pdk) {
  pdk_ = pdk;
  rv_cv *cv = rv_pdko_cv(pdk);
  rv_cd *cd = rv_pdko_cd(pdk);
  if (!cv || !cd)
    return RV_ERR_INVAL;

  const int64_t max_w = rv_cv_texture_max_width(cv);
  const int64_t max_h = rv_cv_texture_max_height(cv);

  std::vector<uint8_t> bytes;
  std::vector<uint8_t> palette_bytes;

  for (int i = 0; i < SM_TEX_COUNT; ++i) {
    const sm_tex_desc &desc = SM_TEXTURES[i];
    sm_tex_slot &slot = slots_[i];
    slot.tiered = desc.tiered;

    // A missing texture is counted, not fatal: the drawing layer falls back
    // to flat vertex colour, so the game stays playable while the atlases
    // are still being authored. Shipping with missing() != 0 is what the
    // acceptance check forbids — see tests/ and the debug overlay.
    if (!read_resource(cd, desc.resource, bytes)) {
      ++missing_;
      continue;
    }

    // Header: "MPTX", version, format, width, height, palette_count.
    // Malformed IS fatal, unlike absent: bytes that claim to be a texture
    // and are not mean the pipeline is broken, and guessing past that ships
    // garbage geometry instead of a clear failure on the loading screen.
    if (bytes.size() < 16 || std::memcmp(bytes.data(), "MPTX", 4) != 0)
      return RV_ERR_INVAL;
    // version is the PDK's, packed: a texture baked under another PDK
    // version is refused rather than misparsed.
    if (read_u16(bytes.data() + 4) != rv_pdklib::rv_mppctex_version)
      return RV_ERR_INVAL;

    const uint16_t format = read_u16(bytes.data() + 6);
    const uint16_t width = read_u16(bytes.data() + 8);
    const uint16_t height = read_u16(bytes.data() + 10);
    const uint16_t palette_count = read_u16(bytes.data() + 12);

    if (width == 0 || height == 0)
      return RV_ERR_INVAL;
    // Validate the baked assumption against the machine that turned up,
    // here on the loading screen (pdk/de/rv_de.hpp).
    if (static_cast<int64_t>(width) > max_w ||
        static_cast<int64_t>(height) > max_h) {
      return RV_ERR_INVAL;
    }

    const std::size_t palette_offset = 16;
    const std::size_t palette_size =
        static_cast<std::size_t>(palette_count) * 2;
    const std::size_t texel_offset = palette_offset + palette_size;
    if (bytes.size() < texel_offset)
      return RV_ERR_INVAL;
    const std::size_t texel_size = bytes.size() - texel_offset;

    const int64_t addr =
        rv_cv_video_asset_malloc(cv, static_cast<int64_t>(texel_size));
    if (addr < 0)
      return addr;

    rv_texture texels{};
    texels.format = static_cast<rv_texfmt>(format);
    texels.data = bytes.data() + texel_offset;
    texels.size = texel_size;
    texels.width = width;
    texels.height = height;
    const int64_t rc = rv_cv_video_asset_write(cv, addr, &texels);
    if (rc < 0) {
      rv_cv_video_asset_free(cv, addr);
      return rc;
    }
    slot.texels = addr;
    slot.width = width;
    slot.height = height;
    video_bytes_ += static_cast<int64_t>(texel_size);

    if (palette_count == 0)
      continue;

    // A palette is uploaded as a texture of its own: DIRECT15, width = entry
    // count, height = 1 (pdk/cv/rv_texture.hpp). One per tier for an
    // environment texture, one only for a protected one.
    const int tiers = desc.tiered ? SM_TIER_COUNT : 1;
    palette_bytes.assign(palette_size, 0);
    for (int tier = 0; tier < tiers; ++tier) {
      for (uint16_t e = 0; e < palette_count; ++e) {
        const uint16_t base = read_u16(bytes.data() + palette_offset + e * 2);
        write_u16(palette_bytes.data() + e * 2,
                  sm_palette_tier_entry(base, desc.tiered ? tier : -1));
      }

      const int64_t paddr =
          rv_cv_video_asset_malloc(cv, static_cast<int64_t>(palette_size));
      if (paddr < 0)
        return paddr;

      rv_texture clut{};
      clut.format = RV_TEXFMT_DIRECT15;
      clut.data = palette_bytes.data();
      clut.size = palette_size;
      clut.width = palette_count;
      clut.height = 1;
      const int64_t prc = rv_cv_video_asset_write(cv, paddr, &clut);
      if (prc < 0) {
        rv_cv_video_asset_free(cv, paddr);
        return prc;
      }
      slot.palettes[tier] = paddr;
      video_bytes_ += static_cast<int64_t>(palette_size);
    }
    if (!desc.tiered) {
      for (int tier = 1; tier < SM_TIER_COUNT; ++tier)
        slot.palettes[tier] = slot.palettes[0];
    }
  }

  // Scene text. Absent is allowed (areas move to scene files one at a time)
  // and just leaves that slot empty; a malformed disc's *.scene.toml would
  // fail in sm_scene_file_parse when a builder actually asks for it, not here.
  for (int i = 0; i < 3; ++i) {
    if (read_resource(cd, SM_SCENE_RESOURCES[i], bytes)) {
      scene_texts_[i].assign(reinterpret_cast<const char *>(bytes.data()),
                              bytes.size());
    }
  }

  return RV_OK;
}

std::string_view sm_assets::scene_text(sm_area area) const {
  if (area < 0 || area >= 3)
    return {};
  return scene_texts_[area];
}

void sm_assets::unload() {
  if (!pdk_)
    return;
  rv_cv *cv = rv_pdko_cv(pdk_);
  if (!cv)
    return;

  for (int i = 0; i < SM_TEX_COUNT; ++i) {
    sm_tex_slot &slot = slots_[i];
    if (slot.texels != 0)
      rv_cv_video_asset_free(cv, slot.texels);
    slot.texels = 0;

    const int tiers = slot.tiered ? SM_TIER_COUNT : 1;
    for (int tier = 0; tier < tiers; ++tier) {
      if (slot.palettes[tier] != 0)
        rv_cv_video_asset_free(cv, slot.palettes[tier]);
    }
    for (int tier = 0; tier < SM_TIER_COUNT; ++tier)
      slot.palettes[tier] = 0;
  }
  video_bytes_ = 0;
  for (auto &text : scene_texts_)
    text.clear();
}

sm_texref sm_assets::ref(sm_tex_id id, int tier) const {
  if (id < 0 || id >= SM_TEX_COUNT)
    return sm_texref{};
  if (tier < 0)
    tier = 0;
  if (tier >= SM_TIER_COUNT)
    tier = SM_TIER_COUNT - 1;

  const sm_tex_slot &slot = slots_[id];
  sm_texref out{};
  out.texels = slot.texels;
  out.palette = slot.palettes[slot.tiered ? tier : 0];
  out.width = slot.width;
  out.height = slot.height;
  return out;
}

} // namespace solidmaid
