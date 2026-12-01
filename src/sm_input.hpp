// Solidmaid — turns CIO's port state and relative mouse motion into game intent.
#pragma once

#include <cstdint>

#include "pdk/cio/rv_cio.h"

namespace solidmaid {

// One frame of intent. The reader applies stick dead zones and detects edges.
struct sm_input {
  rv_iinput_device device = RV_IINPUT_DEVICE_NONE;
  float move_x = 0.0f; // strafe, -1 left .. +1 right
  float move_y = 0.0f; // forward, -1 back .. +1 forward
  float look_x = 0.0f; // raw deflection, the curve is applied by the player
  float look_y = 0.0f;
  rv_imouse mouse{};  // relative displacement, positive right and down

  bool hand_right = false; // held this frame
  bool hand_left = false;
  bool hand_right_pressed = false; // rising edge
  bool hand_left_pressed = false;
  bool hand_right_released = false; // falling edge
  bool hand_left_released = false;

  // A / F and B / E navigate menus. Assembly uses confirm held.
  bool confirm_pressed = false;
  bool cancel_pressed = false;
  bool confirm_held = false;
  bool sensitivity_down_pressed = false; // R
  bool sensitivity_up_pressed = false;   // T

  bool menu_pressed = false;
  bool menu_held = false;     // level, for the hold-to-restart
  bool view_pressed = false;  // rising edge
  bool view_held = false;     // level, for the hold-to-restart
  bool view_released = false; // falling edge

  // The untouched snapshot, for the debug overlay only. Nothing in the game
  // reads these — they exist so a controller that reports the wrong button can
  // be identified in one press instead of by argument.
  uint64_t raw_buttons = 0;
  float raw_left_trigger = 0.0f;
  float raw_right_trigger = 0.0f;
};

// Snapshot-diff edge detection lives here: rv_cio reports the current LEVEL of
// every source and never an event, so "pressed this frame" is (now & ~was).
class sm_input_reader {
public:
  // Reads port 0. An injected snapshot supplies gamepad input for autopilot.
  void sample(rv_cio *cio, const rv_istate *injected, sm_input &out,
              rv_iinput_device device = RV_IINPUT_DEVICE_NONE,
              rv_imouse mouse = {});

private:
  uint64_t previous_buttons_ = 0;
  bool previous_keyboard_mouse_ = false;
  bool previous_hand_right_ = false;
  bool previous_hand_left_ = false;
};

} // namespace solidmaid
