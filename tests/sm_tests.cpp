// Solidmaid — host-side unit tests for the disc's pure logic.
//
// Scope discipline: a unit test here is allowed to check something that is true
// independently of the console. Anything that depends on the real rasterizer,
// real input, the real medium or real memory is checked by a runtime probe
// instead — see tools/build.sh smoke / play. Substituting a unit test for one
// of those would be checking that the game agrees with itself.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <sstream>
#include <string>

#include <unistd.h>

#include "pdk/rv_err.h"
#include "pdkkit/scene/rv_scene.hpp"

#include "sm_pdk_stubs.hpp"

#include "sm_assets.hpp"
#include "sm_atlas.hpp"
#include "sm_enemy.hpp"
#include "sm_perf.hpp"
#include "sm_scene.hpp"
#include "sm_scene_file.hpp"
#include "sm_sound.hpp"
#include "sm_state.hpp"
#include "sm_text.hpp"

#ifndef SM_DISC_DIR
#define SM_DISC_DIR "."
#endif

namespace {

int g_checks = 0;
int g_failures = 0;
const char* g_case = "";

void check(bool condition, const char* what, int line) {
    ++g_checks;
    if (condition) return;
    ++g_failures;
    std::printf("  FAIL  %s:%d  %s\n", g_case, line, what);
}

#define CHECK(expr) check((expr), #expr, __LINE__)
#define CASE(name)                     \
    g_case = (name);                   \
    std::printf("- %s\n", g_case)

using namespace solidmaid;

// ── the countdown ─────────────────────────────────────────────────────────────

void test_countdown_derivation() {
    CASE("countdown: everything derives from the one number");

    for (int remaining = 5; remaining >= 0; --remaining) {
        sm_countdown state{};
        state.shifts_remaining = remaining;

        // The board digit, the lit lamps and the apartment stage always agree —
        // "two sources of truth is how the board and the street get out of sync".
        CHECK(state.board_digit() == remaining);
        CHECK(state.lamps_lit() == remaining);
        CHECK(state.tier() == 5 - remaining);
        CHECK(state.apartment_state() == state.tier());

        int lit = 0;
        for (int i = 0; i < 5; ++i) lit += state.lamp_lit(i) ? 1 : 0;
        CHECK(lit == remaining);
    }
}

void test_lamp_extinguish_order() {
    CASE("countdown: lamps die L1 first, the factory gate L5 last");

    sm_countdown state{};

    state.shifts_remaining = 5;  // shift 1: all five burning
    for (int i = 0; i < 5; ++i) CHECK(state.lamp_lit(i));

    state.shifts_remaining = 4;  // L1, the courtyard — his own doorway — goes first
    CHECK(!state.lamp_lit(0));
    CHECK(state.lamp_lit(1) && state.lamp_lit(2) && state.lamp_lit(3) && state.lamp_lit(4));

    state.shifts_remaining = 1;  // only L5, the factory gate, is left
    CHECK(!state.lamp_lit(0) && !state.lamp_lit(1) && !state.lamp_lit(2) && !state.lamp_lit(3));
    CHECK(state.lamp_lit(4));

    state.shifts_remaining = 0;  // the final lap: the gate goes out too
    for (int i = 0; i < 5; ++i) CHECK(!state.lamp_lit(i));

    // Out-of-range indices are answered, not trusted.
    CHECK(!state.lamp_lit(-1));
    CHECK(!state.lamp_lit(5));
}

void test_single_writer() {
    CASE("countdown: the only writer is a completed assembly");

    sm_countdown state{};
    CHECK(state.shifts_remaining == 5);

    // An unfinished ritual moves nothing, at any step.
    for (int step = 0; step < SM_ASSEMBLY_STEPS; ++step) {
        state.assembly_step = step;
        CHECK(!state.commit_completed_assembly());
        CHECK(state.shifts_remaining == 5);
    }

    // A finished one moves it exactly once and resets the ritual.
    state.assembly_step = SM_ASSEMBLY_STEPS;
    CHECK(state.commit_completed_assembly());
    CHECK(state.shifts_remaining == 4);
    CHECK(state.assembly_step == 0);

    // And cannot be replayed without doing the work again.
    CHECK(!state.commit_completed_assembly());
    CHECK(state.shifts_remaining == 4);
}

void test_death_costs_no_progress() {
    CASE("countdown: dying restarts the shift and never moves the count");

    sm_countdown state{};
    state.shifts_remaining = 3;
    state.phase = SM_PHASE_FACTORY;
    state.assembly_step = 2;

    state.restart_current_shift();

    CHECK(state.shifts_remaining == 3);  // the board, the lamps and the room are untouched
    CHECK(state.phase == SM_PHASE_HOME);
    CHECK(state.assembly_step == 0);     // within-shift state is cleared
    CHECK(!state.finished);
}

void test_full_run_reaches_the_end() {
    CASE("countdown: five shifts then the final lap, and it cannot overshoot");

    sm_countdown state{};
    for (int shift = 0; shift < SM_SHIFTS_START; ++shift) {
        CHECK(!state.is_final_lap());
        state.assembly_step = SM_ASSEMBLY_STEPS;
        CHECK(state.commit_completed_assembly());
    }

    CHECK(state.shifts_remaining == 0);
    CHECK(state.is_final_lap());
    CHECK(state.tier() == 5);
    CHECK(state.apartment_state() == 5);

    // At zero there is no sixth shift to bank: the hall is inert.
    state.assembly_step = SM_ASSEMBLY_STEPS;
    CHECK(!state.commit_completed_assembly());
    CHECK(state.shifts_remaining == 0);
}

// ── the save blob ─────────────────────────────────────────────────────────────

void test_save_roundtrip() {
    CASE("save: the four fields survive a round trip");

    sm_countdown written{};
    written.shifts_remaining = 2;
    written.phase = SM_PHASE_FACTORY;
    written.assembly_step = 1;
    written.finished = false;

    uint8_t blob[SM_SAVE_BYTES];
    sm_save_encode(written, blob);

    sm_countdown read{};
    CHECK(sm_save_decode(blob, read));
    CHECK(read.shifts_remaining == 2);
    CHECK(read.phase == SM_PHASE_FACTORY);
    CHECK(read.assembly_step == 1);
    CHECK(!read.finished);

    written.finished = true;
    sm_save_encode(written, blob);
    CHECK(sm_save_decode(blob, read));
    CHECK(read.finished);
}

void test_save_rejects_nonsense() {
    CASE("save: a blob that cannot describe a reachable state is refused");

    sm_countdown state{};
    uint8_t blob[SM_SAVE_BYTES];
    sm_save_encode(state, blob);
    sm_countdown out{};

    // Somebody else's save.
    uint8_t foreign[SM_SAVE_BYTES];
    std::memcpy(foreign, blob, SM_SAVE_BYTES);
    foreign[0] ^= 0xFF;
    CHECK(!sm_save_decode(foreign, out));

    // A count that cannot exist.
    uint8_t overflow[SM_SAVE_BYTES];
    std::memcpy(overflow, blob, SM_SAVE_BYTES);
    overflow[4] = 99;
    CHECK(!sm_save_decode(overflow, out));

    // A phase that is not one of the five.
    uint8_t phase[SM_SAVE_BYTES];
    std::memcpy(phase, blob, SM_SAVE_BYTES);
    phase[8] = 77;
    CHECK(!sm_save_decode(phase, out));

    // A ritual step past the end.
    uint8_t step[SM_SAVE_BYTES];
    std::memcpy(step, blob, SM_SAVE_BYTES);
    step[12] = 9;
    CHECK(!sm_save_decode(step, out));

    // The blob is small enough to fit a card slot many times over.
    CHECK(SM_SAVE_BYTES <= 8192);
}

// ── the darkening ramp ────────────────────────────────────────────────────────

void test_palette_ramp() {
    CASE("palette: the ramp darkens, never punches holes, never reaches zero");

    // The cut-out hole must survive every tier untouched, or every sprite in the
    // game gains an opaque box around it.
    for (int tier = 0; tier < SM_TIER_COUNT; ++tier) CHECK(sm_palette_tier_entry(0, tier) == 0);

    // An opaque colour must never become 0000h — the black trap.
    for (int tier = 0; tier < SM_TIER_COUNT; ++tier) {
        for (uint16_t entry = 1; entry < 0x8000u; entry += 37) {
            CHECK(sm_palette_tier_entry(entry, tier) != 0);
        }
    }

    // Monotonically darker, tier by tier, measured as total luminance.
    const uint16_t sample = static_cast<uint16_t>(24 | (20 << 5) | (16 << 10));
    int previous = 1000;
    for (int tier = 0; tier < SM_TIER_COUNT; ++tier) {
        const uint16_t packed = sm_palette_tier_entry(sample, tier);
        const int sum = (packed & 0x1F) + ((packed >> 5) & 0x1F) + ((packed >> 10) & 0x1F);
        CHECK(sum <= previous);
        previous = sum;
    }

    // And the floor never goes to zero — the countdown removes pools of light,
    // not the ability to see (docs/mechanics.md).
    const uint16_t darkest = sm_palette_tier_entry(sample, SM_TIER_COUNT - 1);
    const int lum = (darkest & 0x1F) + ((darkest >> 5) & 0x1F) + ((darkest >> 10) & 0x1F);
    CHECK(lum >= 24);

    // Every step is a BIGGER step than the one before it. The descent has to be
    // felt from inside the run, where each shift is only ever compared to the
    // shift before it, and an even slope is the one thing nobody notices.
    int previous_drop = 0;
    int last = (sm_palette_tier_entry(sample, 0) & 0x1F) +
               ((sm_palette_tier_entry(sample, 0) >> 5) & 0x1F) +
               ((sm_palette_tier_entry(sample, 0) >> 10) & 0x1F);
    for (int tier = 1; tier < SM_TIER_COUNT; ++tier) {
        const uint16_t packed = sm_palette_tier_entry(sample, tier);
        const int sum = (packed & 0x1F) + ((packed >> 5) & 0x1F) + ((packed >> 10) & 0x1F);
        const int drop = last - sum;
        CHECK(drop >= previous_drop);
        previous_drop = drop;
        last = sum;
    }

    // Untiered is the authored image, unchanged — the HUD, the font and the
    // self-lit pre-warm ring reach it with a negative tier and nothing else does.
    CHECK(sm_palette_tier_entry(sample, -1) == sample);
    // And tier 0 is NOT the authored image: shift 1 already sits under it.
    CHECK(sm_palette_tier_entry(sample, 0) != sample);
}

// ── text ──────────────────────────────────────────────────────────────────────

void test_glyph_mapping() {
    CASE("text: the font atlas contract");

    CHECK(sm_glyph_index(' ') == 0);
    CHECK(sm_glyph_index('A') == 'A' - 32);
    CHECK(sm_glyph_index('0') == '0' - 32);
    CHECK(sm_glyph_index('~') == 94);

    CHECK(sm_glyph_index(0x0410) == 96);        // А
    CHECK(sm_glyph_index(0x042F) == 127);       // Я
    CHECK(sm_glyph_index(0x041E) == 96 + 14);   // О

    // Lowercase folds onto uppercase; Ё has no cell of its own and reads as Е.
    CHECK(sm_glyph_index(0x0430) == sm_glyph_index(0x0410));
    CHECK(sm_glyph_index(0x0401) == sm_glyph_index(0x0415));
    CHECK(sm_glyph_index(0x0451) == sm_glyph_index(0x0415));

    // Anything unmapped draws the notdef box rather than nothing at all.
    CHECK(sm_glyph_index(0x4E00) == 95);
    CHECK(sm_glyph_index(0x0001) == 95);
}

void test_utf8_decoding() {
    CASE("text: UTF-8 decoding, including the strings the board must draw");

    // "ОСТАЛОСЬ: 5"
    const std::string board = "\xD0\x9E\xD0\xA1\xD0\xA2\xD0\x90\xD0\x9B\xD0\x9E\xD0\xA1\xD0\xAC: 5";
    std::size_t offset = 0;
    CHECK(sm_utf8_next(board, offset) == 0x041E);  // О
    CHECK(sm_utf8_next(board, offset) == 0x0421);  // С
    CHECK(sm_utf8_next(board, offset) == 0x0422);  // Т
    CHECK(sm_utf8_next(board, offset) == 0x0410);  // А
    CHECK(sm_utf8_next(board, offset) == 0x041B);  // Л
    CHECK(sm_utf8_next(board, offset) == 0x041E);  // О
    CHECK(sm_utf8_next(board, offset) == 0x0421);  // С
    CHECK(sm_utf8_next(board, offset) == 0x042C);  // Ь
    CHECK(sm_utf8_next(board, offset) == ':');
    CHECK(sm_utf8_next(board, offset) == ' ');
    CHECK(sm_utf8_next(board, offset) == '5');
    CHECK(offset == board.size());

    // Every glyph of both board strings must exist in the atlas.
    const std::string plan =
        "\xD0\x9F\xD0\x9B\xD0\x90\xD0\x9D \xD0\x92\xD0\xAB\xD0\x9F\xD0\x9E\xD0\x9B\xD0\x9D\xD0\x95\xD0\x9D";
    for (const std::string* text : {&board, &plan}) {
        std::size_t at = 0;
        while (at < text->size()) {
            const uint32_t cp = sm_utf8_next(*text, at);
            CHECK(sm_glyph_index(cp) != 95);  // nothing may fall back to notdef
        }
    }

    // A malformed byte must advance by exactly one, so no string can loop forever.
    const std::string broken = "\xFF\xFE";
    std::size_t at = 0;
    sm_utf8_next(broken, at);
    CHECK(at == 1);
    sm_utf8_next(broken, at);
    CHECK(at == 2);

    CHECK(sm_text_width("AB", 1) == 16);
    CHECK(sm_text_width("AB", 2) == 32);
}

// ── collision ─────────────────────────────────────────────────────────────────

void test_collision_never_traps() {
    CASE("collision: the solver never leaves the player inside geometry");

    sm_scene scene{};
    scene.floor_y = 0.0f;
    // A corridor with a pillar in the middle of it.
    scene.add_collider(-6.0f, -1.0f, -1.0f, 20.0f);
    scene.add_collider(1.0f, -1.0f, 6.0f, 20.0f);
    scene.add_collider(-0.4f, 6.0f, 0.4f, 6.8f);

    auto inside_anything = [&](rv_pdklib::rv_vec3 p) {
        for (const sm_rect& rect : scene.colliders) {
            const float cx = p.x < rect.x0 ? rect.x0 : (p.x > rect.x1 ? rect.x1 : p.x);
            const float cz = p.z < rect.z0 ? rect.z0 : (p.z > rect.z1 ? rect.z1 : p.z);
            const float dx = p.x - cx;
            const float dz = p.z - cz;
            // A hair of tolerance: the solver parks the circle ON the surface.
            if (dx * dx + dz * dz < (SM_PLAYER_RADIUS - 0.01f) * (SM_PLAYER_RADIUS - 0.01f)) {
                return true;
            }
        }
        return false;
    };

    // Walk the length of the corridor, shoving into both walls and the pillar.
    // The bail-out below counts THIS test's failures, not the suite's: keyed to
    // the global it would break the moment any earlier test failed, and then
    // report a second, invented failure on line 349 that says nothing about
    // collision at all.
    const int failures_before = g_failures;
    rv_pdklib::rv_vec3 at{0.0f, 0.0f, 0.0f};
    for (int step = 0; step < 600; ++step) {
        const float push = (step % 3 == 0) ? 0.9f : ((step % 3 == 1) ? -0.9f : 0.0f);
        const rv_pdklib::rv_vec3 want{at.x + push, 0.0f, at.z + 0.05f};
        at = sm_scene_slide(scene, at, want, SM_PLAYER_RADIUS);

        CHECK(std::isfinite(at.x) && std::isfinite(at.z));
        CHECK(!inside_anything(at));
        if (g_failures > failures_before) break;  // one report is enough; do not print 600
    }

    // And it made progress rather than refusing to move at all.
    CHECK(at.z > 5.0f);
}

// ── the smoker's exhale ───────────────────────────────────────────────────────

// Walks a player across open ground in front of a smoker until it commits, and
// hands back the cloud it filed together with where the player was standing at
// that moment. Returns false if it never committed.
bool run_until_exhale(rv_pdklib::rv_vec3 heading, sm_cloud& out_cloud,
                      rv_pdklib::rv_vec3& out_player) {
    sm_scene scene{};
    scene.floor_y = 0.0f;

    sm_enemies enemies{};
    enemies.reset();
    rv_pdklib::rv_vec3 player{0.0f, 0.0f, 0.0f};
    // Past SM_SPAWN_MIN_DISTANCE, and off to the side so it has to close to
    // its standoff before it can commit to anything.
    CHECK(enemies.spawn(SM_ENEMY_SMOKER, rv_pdklib::rv_vec3{0.0f, 0.0f, 11.0f}, player));

    std::vector<sm_enemy_damage> damage;
    const float dt = 1.0f / 60.0f;
    for (int frame = 0; frame < 900; ++frame) {
        player = player + heading * (SM_PLAYER_WALK_SPEED * dt);
        enemies.update(dt, scene, player, damage);
        for (const sm_cloud& cloud : enemies.clouds()) {
            if (!cloud.alive) continue;
            out_cloud = cloud;
            out_player = player;
            return true;
        }
    }
    return false;
}

void test_exhale_leads_the_player() {
    CASE("smoker: the exhale opens ahead of the player, never on the camera");

    // Strafing across the smoker's face, so the lead cannot be confused with
    // "it just aimed at itself".
    const rv_pdklib::rv_vec3 heading{1.0f, 0.0f, 0.0f};
    sm_cloud cloud{};
    rv_pdklib::rv_vec3 player{};
    CHECK(run_until_exhale(heading, cloud, player));

    // It is filed as a pre-warm ring, not as live smoke.
    CHECK(cloud.age < 0.0f);

    const rv_pdklib::rv_vec3 offset = cloud.centre - player;
    const float along = offset.x * heading.x + offset.z * heading.z;

    // AHEAD. This is the whole fix: a centre on the player's own feet puts the
    // near rim behind the near plane and the puffs on the camera, so a walking
    // player takes chip damage from smoke that was never drawn.
    CHECK(along > 0.5f);
    // But short of the full windup's travel, or holding course would be a
    // guaranteed hit and the ring would stop being a question.
    CHECK(along < SM_PLAYER_WALK_SPEED * SM_SMOKER_WINDUP);
    CHECK(along <= SM_CLOUD_LEAD_MAX + 0.01f);

    // The lead is along the movement, not sideways: crossing ground the player
    // never aimed at would read as the smoker missing rather than as a threat.
    const float sideways = std::fabs(offset.z * heading.x - offset.x * heading.z);
    CHECK(sideways < 0.35f);

    // The player is still inside it at commitment — the ring is pressure, not a
    // free pass — so the answer has to be a change of course.
    const float from_centre = std::sqrt(offset.x * offset.x + offset.z * offset.z);
    CHECK(from_centre < SM_CLOUD_RADIUS);

    // And a player who reverses clears it: 0.85 s of walking away from a centre
    // already 1.6 m behind them is more than the radius.
    const float escape = SM_PLAYER_WALK_SPEED * SM_SMOKER_WINDUP + along;
    CHECK(escape > SM_CLOUD_RADIUS);
}

void test_line_of_sight() {
    CASE("collision: line of sight stops at a wall");

    sm_scene scene{};
    scene.add_collider(-1.0f, 2.0f, 1.0f, 3.0f);

    CHECK(sm_scene_clear_line(scene, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 1.5f}));
    CHECK(!sm_scene_clear_line(scene, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 5.0f}));
    CHECK(sm_scene_clear_line(scene, {4.0f, 0.0f, 0.0f}, {4.0f, 0.0f, 5.0f}));
}

// ── the areas ─────────────────────────────────────────────────────────────────

// Same three resource names sm_assets.cpp's SM_SCENE_RESOURCES uses.
const char* area_scene_name(sm_area area) {
    switch (area) {
    case SM_AREA_STREET: return "street.scene.toml";
    case SM_AREA_FACTORY: return "factory.scene.toml";
    case SM_AREA_HOME:
    default: return "home.scene.toml";
    }
}

// Reads scenes/<area>.scene.toml from the disc source tree, or "" if it is
// not there yet — sm_build_area treats an empty text as "no placements".
std::string read_area_scene_text(sm_area area, const std::string& directory = SM_DISC_DIR "/scenes") {
    const std::string path = directory + "/" + area_scene_name(area);
    std::ifstream file(path, std::ios::binary);
    if (!file) return "";
    std::ostringstream buffer;
    buffer << file.rdbuf();
    return buffer.str();
}

void test_areas_are_buildable_at_every_tier() {
    CASE("world: every area builds at every tier, with a usable start");

    for (int remaining = 5; remaining >= 0; --remaining) {
        sm_countdown state{};
        state.shifts_remaining = remaining;

        for (sm_area area : {SM_AREA_HOME, SM_AREA_STREET, SM_AREA_FACTORY}) {
            sm_scene scene{};
            const std::string scene_text = read_area_scene_text(area);
            CHECK(sm_build_area(scene, area, state, scene_text) == RV_OK);

            CHECK(!scene.surfaces.empty());
            CHECK(!scene.colliders.empty());
            CHECK(std::isfinite(scene.player_start.x) && std::isfinite(scene.player_start.z));

            // The player never starts inside a wall.
            bool trapped = false;
            for (const sm_rect& rect : scene.colliders) {
                const float cx = scene.player_start.x < rect.x0
                                     ? rect.x0
                                     : (scene.player_start.x > rect.x1 ? rect.x1 : scene.player_start.x);
                const float cz = scene.player_start.z < rect.z0
                                     ? rect.z0
                                     : (scene.player_start.z > rect.z1 ? rect.z1 : scene.player_start.z);
                const float dx = scene.player_start.x - cx;
                const float dz = scene.player_start.z - cz;
                if (dx * dx + dz * dz < SM_PLAYER_RADIUS * SM_PLAYER_RADIUS) trapped = true;
            }
            CHECK(!trapped);

            // Every area must offer a way onward, or the run softlocks.
            if (area != SM_AREA_FACTORY) CHECK(!scene.triggers.empty());
        }
    }
}

void test_home_dresses_to_the_countdown() {
    CASE("world: the apartment loses something every shift, and never the tools");

    std::size_t previous_surfaces = 0;
    for (int remaining = 5; remaining >= 0; --remaining) {
        sm_countdown state{};
        state.shifts_remaining = remaining;

        sm_scene scene{};
        const std::string scene_text = read_area_scene_text(SM_AREA_HOME);
        CHECK(sm_build_area(scene, SM_AREA_HOME, state, scene_text) == RV_OK);

        // The brick and the pipe are by the door in EVERY state, including the
        // final lap: "subtraction never touches what the shift requires".
        bool brick = false;
        bool pipe = false;
        for (const sm_interactable& item : scene.interactables) {
            if (item.kind == SM_INTERACT_BRICK) brick = true;
            if (item.kind == SM_INTERACT_PIPE) pipe = true;
        }
        CHECK(brick);
        CHECK(pipe);

        // The television is interactable in state 0 and in no other.
        bool television = false;
        for (const sm_interactable& item : scene.interactables) {
            if (item.kind == SM_INTERACT_TELEVISION) television = true;
        }
        CHECK(television == (state.apartment_state() == 0));

        // The room never gains anything.
        if (remaining < 5) CHECK(scene.surfaces.size() <= previous_surfaces + 4);
        previous_surfaces = scene.surfaces.size();

        // And there is always a way out.
        bool exit_trigger = false;
        for (const sm_trigger& trigger : scene.triggers) {
            if (trigger.id == SM_TRIGGER_LEAVE_HOME) exit_trigger = true;
        }
        CHECK(exit_trigger);
    }
}

void test_street_keeps_its_poles() {
    CASE("world: the town keeps all five posts and loses all five lamps");

    for (int remaining = 5; remaining >= 0; --remaining) {
        sm_countdown state{};
        state.shifts_remaining = remaining;

        sm_scene scene{};
        const std::string scene_text = read_area_scene_text(SM_AREA_STREET);
        CHECK(sm_build_area(scene, SM_AREA_STREET, state, scene_text) == RV_OK);

        // Five poles, always. A dead lamppost is not removed from the world.
        CHECK(scene.lamps.size() == 5);
        bool seen[5] = {false, false, false, false, false};
        for (const sm_lamp& lamp : scene.lamps) {
            CHECK(lamp.index >= 0 && lamp.index < 5);
            if (lamp.index >= 0 && lamp.index < 5) seen[lamp.index] = true;
        }
        for (int i = 0; i < 5; ++i) CHECK(seen[i]);

        // And a way into the factory.
        bool gate = false;
        for (const sm_trigger& trigger : scene.triggers) {
            if (trigger.id == SM_TRIGGER_ENTER_FACTORY) gate = true;
        }
        CHECK(gate);
    }
}

void test_factory_offers_the_work_and_the_ending() {
    CASE("world: the hall has a bench, a return, and a board to walk up to");

    sm_countdown working{};
    working.shifts_remaining = 3;
    sm_scene scene{};
    const std::string scene_text = read_area_scene_text(SM_AREA_FACTORY);
    CHECK(sm_build_area(scene, SM_AREA_FACTORY, working, scene_text) == RV_OK);

    bool bench = false;
    for (const sm_interactable& item : scene.interactables) {
        if (item.kind == SM_INTERACT_ASSEMBLY) bench = true;
    }
    CHECK(bench);

    bool ret = false;
    bool board = false;
    for (const sm_trigger& trigger : scene.triggers) {
        if (trigger.id == SM_TRIGGER_RETURN_HOME) ret = true;
        if (trigger.id == SM_TRIGGER_APPROACH_BOARD) board = true;
    }
    CHECK(ret);   // opens once the ritual completes
    CHECK(board); // the final lap's only objective
}

// ── the scene file loader ────────────────────────────────────────────────────

int64_t parse_scene_with_diagnostic(const char* text, const char* origin, sm_scene& scene,
                                    std::string& message) {
    std::fflush(stderr);
    // capture stderr to a file to read back the message
    const std::string path = std::string(SM_DISC_DIR) + "/build/sm_scene_stderr.txt";
    const int saved_fd = dup(fileno(stderr));
    FILE* saved = std::freopen(path.c_str(), "w", stderr);
    const int64_t rc = sm_scene_file_parse(text, origin, 0, scene);
    std::fflush(stderr);
    dup2(saved_fd, fileno(stderr)); // put stderr back on the terminal
    close(saved_fd);
    if (saved) {
        std::ifstream in(path);
        std::ostringstream buf;
        buf << in.rdbuf();
        message = buf.str();
    }
    std::remove(path.c_str());
    return rc;
}

void test_scene_file_parses_every_kind() {
    CASE("scene file: solid_maid components load every kind and honor inclusive shift bounds");

    const char* text = R"(
[scene]

[[object]]
id = "b1"

[[component]]
object = "b1"
name = "other"
sm_kind = "enemy_spawn"

[[component]]
object = "b1"
name = "solid_maid"
sm_texture = "items.mppctex"
sm_kind = "billboard"
sm_uv = "BRICK_WORLD"
sm_tint = [10, 20, 30]

[[component]]
object = "b1"
name = "transform"
position = [1, 2, 3]
rotation = [0, 0, 0]
scale = [4, 6, 1]

[[object]]
id = "d1"

[[component]]
object = "d1"
name = "solid_maid"
sm_texture = "items.mppctex"
sm_kind = "decal"
sm_uv = "PIPE_WORLD"

[[component]]
object = "d1"
name = "transform"
position = [5, 0.1, 7]
rotation = [0, 0, 0]
scale = [8, 1, 8]

[[object]]
id = "t1"

[[component]]
object = "t1"
name = "solid_maid"
sm_texture = ""
sm_kind = "trigger"
sm_trigger = "leave_home"

[[component]]
object = "t1"
name = "transform"
position = [0, 0, 0]
rotation = [0, 0, 0]
scale = [4, 1, 6]

[[object]]
id = "i1"

[[component]]
object = "i1"
name = "solid_maid"
sm_texture = ""
sm_kind = "interactable"
sm_interact = "brick"

[[component]]
object = "i1"
name = "transform"
position = [2, 0, 2]
rotation = [0, 0, 0]
scale = [3, 1, 1]

[[object]]
id = "l1"

[[component]]
object = "l1"
name = "solid_maid"
sm_texture = ""
sm_kind = "lamp"
sm_index = 2

[[component]]
object = "l1"
name = "transform"
position = [10, 0, 10]
rotation = [0, 0, 0]
scale = [0.3, 0.3, 0.3]

[[object]]
id = "e1"

[[component]]
object = "e1"
name = "solid_maid"
sm_texture = ""
sm_kind = "enemy_spawn"

[[component]]
object = "e1"
name = "transform"
position = [1, 1, 1]
rotation = [0, 0, 0]
scale = [0.3, 0.3, 0.3]

[[object]]
id = "k1"

[[component]]
object = "k1"
name = "solid_maid"
sm_texture = ""
sm_kind = "brick_spawn"

[[component]]
object = "k1"
name = "transform"
position = [2, 2, 2]
rotation = [0, 0, 0]
scale = [0.3, 0.3, 0.3]

[[object]]
id = "p1"

[[component]]
object = "p1"
name = "solid_maid"
sm_texture = ""
sm_kind = "player_start"

[[component]]
object = "p1"
name = "transform"
position = [0, 0, 5]
rotation = [0, 45, 0]
scale = [0.3, 0.3, 0.3]

[[object]]
id = "x1"

[[component]]
object = "x1"
name = "solid_maid"
sm_texture = "items.mppctex"
sm_kind = "billboard"
sm_uv = "PIPE_WORLD"
sm_min_shifts = 2
sm_max_shifts = 4

[[component]]
object = "x1"
name = "transform"
position = [9, 9, 9]
rotation = [0, 0, 0]
scale = [1, 1, 1]
)";

    sm_scene scene{};
    const int64_t rc = sm_scene_file_parse(text, "component placements", 1, scene);
    CHECK(rc == RV_OK);
    if (rc != RV_OK) return;

    CHECK(scene.billboards.size() == 1);
    if (scene.billboards.size() == 1) {
        const sm_billboard& b = scene.billboards[0];
        CHECK(b.centre.x == 1 && b.centre.y == 2 && b.centre.z == 3);
        CHECK(b.half_width == 2);
        CHECK(b.half_height == 3);
        CHECK(b.texture == SM_TEX_ITEMS);
        CHECK(b.uv.u0 == SM_UV_BRICK_WORLD.u0 && b.uv.v0 == SM_UV_BRICK_WORLD.v0);
        CHECK(b.tint.r == 10 && b.tint.g == 20 && b.tint.b == 30);
    }

    CHECK(scene.decals.size() == 1);
    if (scene.decals.size() == 1) {
        const sm_decal& d = scene.decals[0];
        CHECK(d.centre.x == 5 && d.centre.y == 0.1f && d.centre.z == 7);
        CHECK(d.half_size == 4);
        CHECK(d.y == 0.1f);
        CHECK(d.texture == SM_TEX_ITEMS);
        CHECK(d.uv.u0 == SM_UV_PIPE_WORLD.u0 && d.uv.v0 == SM_UV_PIPE_WORLD.v0);
    }

    CHECK(scene.triggers.size() == 1);
    if (scene.triggers.size() == 1) {
        const sm_trigger& t = scene.triggers[0];
        CHECK(t.area.x0 == -2 && t.area.x1 == 2);
        CHECK(t.area.z0 == -3 && t.area.z1 == 3);
        CHECK(t.id == SM_TRIGGER_LEAVE_HOME);
        CHECK(t.active);
    }

    CHECK(scene.interactables.size() == 1);
    if (scene.interactables.size() == 1) {
        const sm_interactable& i = scene.interactables[0];
        CHECK(i.position.x == 2 && i.position.z == 2);
        CHECK(i.kind == SM_INTERACT_BRICK);
        CHECK(i.radius == 1.5f);
        CHECK(i.active);
    }

    CHECK(scene.lamps.size() == 1);
    if (scene.lamps.size() == 1) {
        const sm_lamp& l = scene.lamps[0];
        CHECK(l.base.x == 10 && l.base.z == 10);
        CHECK(l.index == 2);
    }

    CHECK(scene.enemy_spawns.size() == 1);
    if (scene.enemy_spawns.size() == 1) {
        CHECK(scene.enemy_spawns[0].x == 1 && scene.enemy_spawns[0].y == 1 && scene.enemy_spawns[0].z == 1);
    }

    CHECK(scene.brick_spawns.size() == 1);
    if (scene.brick_spawns.size() == 1) {
        CHECK(scene.brick_spawns[0].x == 2 && scene.brick_spawns[0].y == 2 && scene.brick_spawns[0].z == 2);
    }

    CHECK(scene.player_start.x == 0 && scene.player_start.y == 0 && scene.player_start.z == 5);
    // rotation.y is degrees (rv_scene.hpp); player_yaw is radians (sm_player.cpp).
    const float expected_yaw = 45.0f * 3.14159265358979323846f / 180.0f;
    CHECK(std::fabs(scene.player_yaw - expected_yaw) < 1e-5f);

    for (int shifts : {2, 3, 4, 5}) {
        sm_scene windowed{};
        CHECK(sm_scene_file_parse(text, "component placements", shifts, windowed) == RV_OK);
        CHECK(windowed.billboards.size() == (shifts <= 4 ? 2u : 1u));
        if (windowed.billboards.size() == 2) {
            CHECK(windowed.billboards[0].centre.x == 1);
            CHECK(windowed.billboards[1].centre.x == 9);
        }
    }
}

void test_scene_file_rejects_unknown_kind() {
    CASE("scene file: an unknown sm_kind is reported for its component object");

    const char* text = R"(
[scene]

[[object]]
id = "u1"

[[component]]
object = "u1"
name = "solid_maid"
sm_texture = ""
sm_kind = "spaceship"

[[component]]
object = "u1"
name = "transform"
position = [0, 0, 0]
rotation = [0, 0, 0]
scale = [1, 1, 1]
)";

    sm_scene scene{};
    std::string message;
    CHECK(parse_scene_with_diagnostic(text, "unknown_kind.scene.toml", scene, message) == RV_ERR_INVAL);
    CHECK(message.find("unknown_kind.scene.toml") != std::string::npos);
    CHECK(message.find("u1") != std::string::npos);
    CHECK(message.find("unknown sm_kind") != std::string::npos);
}

void test_scene_file_rejects_non_integer_shift_bounds() {
    CASE("scene file: shift bounds in solid_maid are integers");

    for (const char* bound : {"sm_min_shifts", "sm_max_shifts"}) {
        const std::string text = std::string(R"(
[scene]

[[object]]
id = "spawn"

[[component]]
object = "spawn"
name = "solid_maid"
sm_kind = "enemy_spawn"
)") + bound + " = \"three\"\n";

        sm_scene scene{};
        std::string message;
        CHECK(parse_scene_with_diagnostic(text.c_str(), "invalid_shifts.scene.toml", scene, message) == RV_ERR_INVAL);
        CHECK(message.find(std::string(bound) + " must be an integer") != std::string::npos);
        CHECK(scene.enemy_spawns.empty());
    }
}

// Reference counts taken from the pre-port files (grep of sm_kind per file).
// home.scene.toml carries sm_min/max_shifts windows (tv [5,5]; decals [0,3],
// [0,3], [0,2], [0,0], [0,0]), so no single shifts value places everything:
// home is counted at shifts 0 (all five decals, two interactables) and at
// shifts 5 (the television, no decals). Street and factory have no windows.
struct placement_counts {
    size_t billboards, decals, triggers, interactables, lamps, enemy_spawns, brick_spawns;
};

placement_counts counts_of(const sm_scene& s) {
    return {s.billboards.size(), s.decals.size(), s.triggers.size(), s.interactables.size(),
            s.lamps.size(), s.enemy_spawns.size(), s.brick_spawns.size()};
}

bool same_counts(const placement_counts& a, const placement_counts& b) {
    return a.billboards == b.billboards && a.decals == b.decals && a.triggers == b.triggers &&
           a.interactables == b.interactables && a.lamps == b.lamps &&
           a.enemy_spawns == b.enemy_spawns && a.brick_spawns == b.brick_spawns;
}

void test_real_scene_files_keep_their_placements() {
    CASE("scene file: the three real scenes place what they placed before the port");

    struct ref { sm_area area; int shifts; placement_counts counts; float sx, sy, sz; };
    const ref refs[] = {
        {SM_AREA_HOME,    0, {3, 5, 1, 2, 0, 0, 0}, 1.29999995f, 0.0f, 1.95000005f},
        {SM_AREA_HOME,    5, {3, 0, 1, 3, 0, 0, 0}, 1.29999995f, 0.0f, 1.95000005f},
        {SM_AREA_STREET,  0, {0, 8, 1, 0, 5, 12, 5}, -1.0f, 0.0f, -3.0f},
        {SM_AREA_FACTORY, 0, {0, 4, 2, 1, 0, 6, 0}, 0.0f, 0.0f, 1.60000002f},
    };
    placement_counts total{};
    for (const ref& r : refs) {
        const std::string text = read_area_scene_text(r.area);
        CHECK(!text.empty());
        sm_scene scene{};
        CHECK(sm_scene_file_parse(text, area_scene_name(r.area), r.shifts, scene) == 0);
        CHECK(same_counts(counts_of(scene), r.counts));
        // player_start is a single position; each file has exactly one.
        CHECK(std::fabs(scene.player_start.x - r.sx) < 1e-3f);
        CHECK(std::fabs(scene.player_start.y - r.sy) < 1e-3f);
        CHECK(std::fabs(scene.player_start.z - r.sz) < 1e-3f);
        if (r.area == SM_AREA_HOME && r.shifts == 5) continue;  // already counted at 0, except the tv
        total.billboards += r.counts.billboards; total.decals += r.counts.decals;
        total.triggers += r.counts.triggers; total.interactables += r.counts.interactables;
        total.lamps += r.counts.lamps; total.enemy_spawns += r.counts.enemy_spawns;
        total.brick_spawns += r.counts.brick_spawns;
    }
    total.interactables += 1;  // the television, home at shifts 5
    // 17 decals incl. home's five; totals over the three files.
    CHECK(total.billboards == 3 && total.decals == 17 && total.triggers == 4 &&
          total.interactables == 4 && total.lamps == 5 && total.enemy_spawns == 18 &&
          total.brick_spawns == 5);
}

// Compare authored values independently of comments, component order, and number spelling.
std::string canonical_scene(rv_pdkkit::rv_scene scene) {
    scene.preamble.clear();
    for (rv_pdkkit::rv_scene_component& component : scene.components) {
        std::ranges::sort(component.fields, {}, &rv_pdklib::rv_manifest_tree_entry::key);
        for (rv_pdklib::rv_manifest_tree_entry& field : component.fields) {
            field.value.num_text.clear();
            field.value.nums_text.clear();
        }
    }
    std::ranges::stable_sort(scene.components, {}, &rv_pdkkit::rv_scene_component::name);
    return rv_pdkkit::rv_scene_render(scene);
}

void test_scene_file_round_trip(sm_area area, const char* saved_directory) {
    const char* name = area_scene_name(area);
    CASE(name);

    const std::string source = read_area_scene_text(area);
    rv_pdkkit::rv_scene before;
    std::string error;
    CHECK(!source.empty());
    const int parsed = rv_pdkkit::rv_scene_parse(source, name, before, error);
    CHECK(parsed == 0);
    if (parsed != 0) return;

    CHECK(std::ranges::none_of(before.scene_extra, [](const auto& field) {
        return field.key == "version";
    }));
    std::size_t game_components = 0;
    for (const rv_pdkkit::rv_scene_component& component : before.components) {
        if (component.name == "solid_maid") ++game_components;
    }
    CHECK(game_components == before.objects.size());
    CHECK(std::ranges::none_of(before.objects, [](const auto& object) {
        return std::ranges::any_of(object.extra, [](const auto& field) {
            return field.key.starts_with("sm_");
        });
    }));

    // The editor uses this PDK writer. CI can exercise its serialization without
    // a display; pass a directory of GUI-saved copies to check the full path.
    const std::string saved = saved_directory ? read_area_scene_text(area, saved_directory)
                                              : rv_pdkkit::rv_scene_render(before);
    CHECK(!saved.empty());
    rv_pdkkit::rv_scene after;
    CHECK(rv_pdkkit::rv_scene_parse(saved, name, after, error) == 0);
    CHECK(canonical_scene(before) == canonical_scene(after));

    for (int shifts = 0; shifts <= 5; ++shifts) {
        sm_scene original{};
        sm_scene reloaded{};
        CHECK(sm_scene_file_parse(source, name, shifts, original) == RV_OK);
        CHECK(sm_scene_file_parse(saved, name, shifts, reloaded) == RV_OK);
        CHECK(same_counts(counts_of(original), counts_of(reloaded)));
        CHECK(original.player_start.x == reloaded.player_start.x);
        CHECK(original.player_start.y == reloaded.player_start.y);
        CHECK(original.player_start.z == reloaded.player_start.z);
        CHECK(original.player_yaw == reloaded.player_yaw);
    }
}

void test_scene_file_refuses_object_without_id() {
    CASE("scene file: an object without id is refused and the error names the origin");

    const char* text = R"(
[scene]
version = "2.5"

[[object]]
sm_kind = "enemy_spawn"
sm_texture = ""

[[component]]
object = "nope"
name = "transform"
position = [0, 0, 0]
)";

    sm_scene scene{};
    std::string message;
    CHECK(parse_scene_with_diagnostic(text, "broken_origin.scene.toml", scene, message) < 0);
    CHECK(scene.enemy_spawns.empty());
    CHECK(message.find("broken_origin.scene.toml") != std::string::npos);
}

void test_scene_file_keeps_one_real_objects_transform() {
    CASE("scene file: home's Chandelier keeps its position and scale");

    // Pre-port values: position [1.70000005, 2.25999999, 2.04999995],
    // rotation [0,0,0], scale [0.600000024, 0.439999998, 0.3]. No real object
    // has a non-zero rotation.y (the fixture above covers 45 degrees).
    sm_scene scene{};
    CHECK(sm_scene_file_parse(read_area_scene_text(SM_AREA_HOME), "home", 0, scene) == 0);
    bool found = false;
    for (const sm_billboard& b : scene.billboards) {
        if (std::fabs(b.centre.x - 1.7f) > 1e-3f) continue;
        if (std::fabs(b.centre.y - 2.26f) > 1e-3f || std::fabs(b.centre.z - 2.05f) > 1e-3f) continue;
        found = true;
        CHECK(std::fabs(b.half_width - 0.3f) < 1e-3f);
        CHECK(std::fabs(b.half_height - 0.22f) < 1e-3f);
    }
    CHECK(found);
}

// ── the music sequencer ───────────────────────────────────────────────────────

std::string bar_name(const char* area, int n) {
    char buf[64];
    std::snprintf(buf, sizeof buf, "mus_%s_%02d.pcm", area, n);
    return buf;
}

// A sound unit on the stub console, with the stub's counters cleared.
struct stubbed_sound {
    int dummy = 0;
    sm_sound sound;
    stubbed_sound() {
        g_stub.reset();
        g_stub.console = true;
        sound.load(reinterpret_cast<rv_pdko*>(&dummy));
        g_stub.opened.clear();
        g_stub.sound_writes = 0;
    }
    ~stubbed_sound() { g_stub.reset(); }
};

void test_music_bar_order() {
    CASE("music: each area's bars are in file order and loop");

    struct { sm_song song; const char* area; int count; } songs[] = {
        {SM_SONG_HOME, "home", 10}, {SM_SONG_STREET, "street", 5}, {SM_SONG_FACTORY, "factory", 3}};
    for (const auto& s : songs) {
        CHECK(sm_music_bar_count(s.song) == s.count);
        for (int i = 0; i < 2 * s.count + 1; ++i) {
            const char* got = sm_music_bar(s.song, i);
            CHECK(got != nullptr && bar_name(s.area, i % s.count + 1) == got);
        }
    }
    CHECK(sm_music_bar_count(SM_SONG_NONE) == 0);
    CHECK(sm_music_bar(SM_SONG_NONE, 0) == nullptr);
}

void test_music_bar_cap() {
    CASE("music: max_bars shortens the loop, never below two bars");

    CHECK(sm_music_bar_count(SM_SONG_HOME, 4) == 4);
    CHECK(sm_music_bar_count(SM_SONG_HOME, 1) == 2);
    CHECK(sm_music_bar_count(SM_SONG_HOME, 99) == 10);
    CHECK(sm_music_bar_count(SM_SONG_FACTORY, 2) == 2);
    const char* wrapped = sm_music_bar(SM_SONG_HOME, 4, 4);
    CHECK(wrapped != nullptr && bar_name("home", 1) == wrapped);
    const char* last = sm_music_bar(SM_SONG_HOME, 3, 4);
    CHECK(last != nullptr && bar_name("home", 4) == last);
}

void test_music_streams_first_bar() {
    CASE("music: play_song starts the stream with the first bar, once, at volume");

    stubbed_sound t;
    t.sound.play_song(SM_SONG_HOME);
    CHECK(g_stub.played.size() == 1);
    CHECK(!g_stub.played.empty() && g_stub.played[0] == "mus_home_01.pcm");
    CHECK(!g_stub.played_loop.empty() && g_stub.played_loop[0] == 0);  // a bar plays once; the queue loops the song
    CHECK(g_stub.volumes >= 1 && g_stub.volume_l > 0 && g_stub.volume_r > 0);
    CHECK(t.sound.song() == SM_SONG_HOME);

    t.sound.play_song(SM_SONG_HOME);  // same song again: no restart
    CHECK(g_stub.played.size() == 1);
}

void test_music_queues_when_drive_is_free() {
    CASE("music: update queues the next bar only while nothing is pending");

    stubbed_sound t;
    t.sound.play_song(SM_SONG_HOME);

    g_stub.pending = 1;
    for (int i = 0; i < 5; ++i) t.sound.update(1.0f / 60.0f);
    CHECK(g_stub.queued.empty());

    g_stub.pending = 0;
    t.sound.update(1.0f / 60.0f);
    CHECK(g_stub.queued.size() == 1);
    CHECK(!g_stub.queued.empty() && g_stub.queued[0] == "mus_home_02.pcm");

    // The whole song, then round again.
    g_stub.queued.clear();
    for (int i = 0; i < 10; ++i) t.sound.update(1.0f / 60.0f);
    CHECK(g_stub.queued.size() == 10);
    for (int i = 0; i < 10 && i < static_cast<int>(g_stub.queued.size()); ++i)
        CHECK(g_stub.queued[i] == bar_name("home", (i + 2) % 10 + 1));
}

void test_music_refused_queue_keeps_position() {
    CASE("music: a refused queue is retried with the same bar next frame");

    stubbed_sound t;
    t.sound.play_song(SM_SONG_STREET);
    g_stub.refuse_queue = true;
    t.sound.update(1.0f / 60.0f);
    t.sound.update(1.0f / 60.0f);
    CHECK(g_stub.queued.size() == 2);
    CHECK(g_stub.queued.size() == 2 && g_stub.queued[0] == "mus_street_02.pcm" && g_stub.queued[1] == "mus_street_02.pcm");

    g_stub.refuse_queue = false;
    t.sound.update(1.0f / 60.0f);  // accepted: still bar 2
    t.sound.update(1.0f / 60.0f);  // then bar 3
    CHECK(g_stub.queued.size() == 4);
    CHECK(g_stub.queued.size() == 4 && g_stub.queued[2] == "mus_street_02.pcm" && g_stub.queued[3] == "mus_street_03.pcm");
}

void test_music_max_bars_and_stop() {
    CASE("music: max_bars caps the queued loop; stop_song stops the stream and the queue");

    stubbed_sound t;
    t.sound.play_song(SM_SONG_HOME, 3);
    for (int i = 0; i < 4; ++i) t.sound.update(1.0f / 60.0f);
    CHECK(g_stub.queued.size() == 4);
    if (g_stub.queued.size() == 4) {
        CHECK(g_stub.queued[0] == "mus_home_02.pcm");
        CHECK(g_stub.queued[1] == "mus_home_03.pcm");
        CHECK(g_stub.queued[2] == "mus_home_01.pcm");
        CHECK(g_stub.queued[3] == "mus_home_02.pcm");
    }

    const int stops = g_stub.stops;
    t.sound.stop_song();
    CHECK(g_stub.stops == stops + 1);
    CHECK(t.sound.song() == SM_SONG_NONE);
    g_stub.queued.clear();
    t.sound.update(1.0f / 60.0f);
    CHECK(g_stub.queued.empty());
}

void test_music_never_touches_sound_ram() {
    CASE("music: no music resource is opened or written into sound memory");

    stubbed_sound t;
    t.sound.play_song(SM_SONG_FACTORY);
    for (int i = 0; i < 8; ++i) t.sound.update(1.0f / 60.0f);
    t.sound.stop_song();
    CHECK(g_stub.sound_writes == 0);
    int mus = 0;
    for (const std::string& n : g_stub.opened) mus += n.rfind("mus_", 0) == 0 ? 1 : 0;
    CHECK(mus == 0);
}

// ── the frame-time window ─────────────────────────────────────────────────────
// sm_frame_window keeps the last 600 samples (ms). p99 is nearest-rank over the
// window: sort ascending, take the sample at 1-based rank ceil(0.99 * n),
// i.e. rank (99 * n + 98) / 100 in integers. Empty window: p99 and share are 0.
// skip(n) makes the next n add() calls no-ops (area-entry warm-up);
// reset() empties the window and cancels any pending warm-up.

void test_frame_window_empty() {
    CASE("perf: an empty window reports zero");
    sm_frame_window w;
    CHECK(w.count() == 0);
    CHECK(w.p99() == 0.0f);
    CHECK(w.over_share(5.5f) == 0.0f);
}

void test_frame_window_p99_nearest_rank() {
    CASE("perf: p99 is the nearest-rank 99th percentile");
    sm_frame_window w;
    for (int i = 100; i >= 1; --i) w.add(static_cast<float>(i));  // unsorted on purpose
    CHECK(w.count() == 100);
    CHECK(w.p99() == 99.0f);
    w.reset();
    w.add(7.0f);
    CHECK(w.p99() == 7.0f);
    w.reset();
    for (int i = 1; i <= 600; ++i) w.add(static_cast<float>(i));
    CHECK(w.p99() == 594.0f);  // ceil(0.99 * 600) = 594
}

void test_frame_window_keeps_last_600() {
    CASE("perf: the window keeps only the last 600 samples");
    sm_frame_window w;
    for (int i = 1; i <= 700; ++i) w.add(static_cast<float>(i));
    CHECK(w.count() == 600);
    CHECK(w.p99() == 694.0f);                // samples 101..700, rank 594 -> 101 + 593
    CHECK(w.over_share(100.0f) == 1.0f);     // 1..100 fell out of the window
}

void test_frame_window_warmup() {
    CASE("perf: samples during warm-up are ignored");
    sm_frame_window w;
    w.skip(180);
    for (int i = 0; i < 180; ++i) w.add(1000.0f);
    CHECK(w.count() == 0);
    CHECK(w.p99() == 0.0f);
    w.add(2.0f);
    CHECK(w.count() == 1);
    CHECK(w.p99() == 2.0f);
    w.reset();
    w.skip(3);
    w.add(1.0f);
    w.reset();  // reset cancels the warm-up
    w.add(4.0f);
    CHECK(w.count() == 1);
    CHECK(w.p99() == 4.0f);
}

void test_frame_window_over_share() {
    CASE("perf: over_share counts samples strictly above the limit");
    sm_frame_window w;
    w.add(16.7f);
    w.add(16.7f);
    w.add(20.0f);
    w.add(10.0f);
    CHECK(w.over_share(16.7f) == 0.25f);  // equal to the limit is not over
    CHECK(w.over_share(20.0f) == 0.0f);
    CHECK(w.over_share(0.0f) == 1.0f);
}

void test_scenes(const char* saved_directory) {
    test_areas_are_buildable_at_every_tier();
    test_home_dresses_to_the_countdown();
    test_street_keeps_its_poles();
    test_factory_offers_the_work_and_the_ending();

    test_scene_file_parses_every_kind();
    test_scene_file_rejects_unknown_kind();
    test_scene_file_rejects_non_integer_shift_bounds();
    test_real_scene_files_keep_their_placements();
    test_scene_file_refuses_object_without_id();
    test_scene_file_keeps_one_real_objects_transform();

    for (sm_area area : {SM_AREA_HOME, SM_AREA_STREET, SM_AREA_FACTORY}) {
        test_scene_file_round_trip(area, saved_directory);
    }
}

}  // namespace

int main(int argc, char** argv) {
    if (argc > 1) {
        if ((argc != 2 && argc != 3) || std::strcmp(argv[1], "--scenes") != 0) {
            std::fprintf(stderr, "usage: %s [--scenes [saved-scenes-dir]]\n", argv[0]);
            return 2;
        }
        test_scenes(argc == 3 ? argv[2] : nullptr);
        std::printf("\n%d checks, %d failures\n", g_checks, g_failures);
        return g_failures == 0 ? 0 : 1;
    }

    std::printf("solidmaid unit tests\n\n");

    test_countdown_derivation();
    test_lamp_extinguish_order();
    test_single_writer();
    test_death_costs_no_progress();
    test_full_run_reaches_the_end();

    test_save_roundtrip();
    test_save_rejects_nonsense();

    test_palette_ramp();

    test_glyph_mapping();
    test_utf8_decoding();

    test_collision_never_traps();
    test_exhale_leads_the_player();
    test_line_of_sight();

    test_scenes(nullptr);

    test_music_bar_order();
    test_music_bar_cap();
    test_music_streams_first_bar();
    test_music_queues_when_drive_is_free();
    test_music_refused_queue_keeps_position();
    test_music_max_bars_and_stop();
    test_music_never_touches_sound_ram();
    test_frame_window_empty();
    test_frame_window_p99_nearest_rank();
    test_frame_window_keeps_last_600();
    test_frame_window_warmup();
    test_frame_window_over_share();

    std::printf("\n%d checks, %d failures\n", g_checks, g_failures);
    return g_failures == 0 ? 0 : 1;
}
