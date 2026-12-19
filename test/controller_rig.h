#pragma once

// The Heater controller wired to the simulated heater, as the device wires it to
// the real one: a frame of the Display a second through the stabiliser, and the
// controller's presses sent back.

#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

#include "display_stabiliser.h"
#include "heater_controller.h"
#include "simulated_heater.h"

namespace esphome {
namespace vornado_heater {

struct Rig {
  static constexpr uint32_t STEP_MS = 100;
  static constexpr uint32_t FRAME_MS = 1000;

  SimulatedHeater heater;
  DisplayStabiliser stabiliser;
  HeaterController controller;
  uint32_t now{0};
  uint32_t since_frame_ms{0};
  // Off to make the lit Display unreadable while frames keep arriving, as when the
  // camera has moved. A blank one is still a good reading.
  bool camera{true};
  // Off to stop frames arriving
  bool frames{true};
  // This many of the next frames show a backlight neither clearly on nor off
  int unclear_frames{0};
  // The longest the controller has gone between two confirmed readings
  uint32_t longest_unread_ms{0};
  uint32_t confirmed_ms{0};
  // Every Last Problem, in order
  std::vector<std::string> problems;

  Rig() {
    controller.set_clock(7 * 60);
    controller.set_shed_sensor_temperature(41.5f);
  }

  void run(uint32_t ms) {
    // Counted in steps, so it still works when the millisecond clock wraps
    for (uint32_t step = 0; step < ms / STEP_MS; step++) {
      now += STEP_MS;
      since_frame_ms += STEP_MS;
      const bool frame = since_frame_ms == FRAME_MS;
      if (frame)
        since_frame_ms = 0;
      if (frame && frames) {
        DisplayReading reading = heater.display(now);
        if (unclear_frames > 0) {
          unclear_frames--;
          reading = DisplayReading{};
          reading.readable = false;
        } else if (!camera && reading.lit) {
          reading.readable = false;
          reading.counting_down = false;
        }
        stabiliser.add_frame(reading, now);
        if (stabiliser.matched()) {
          longest_unread_ms = std::max(longest_unread_ms, now - confirmed_ms);
          confirmed_ms = now;
          controller.on_reading(*stabiliser.reading(), now);
        }
      }
      stabiliser.tick(now);
      controller.set_display_readable(stabiliser.readable() == true);
      controller.set_display_lit(stabiliser.current_lit());
      if (const auto button = controller.tick(now))
        heater.press(*button, now);
      if (const auto problem = controller.take_problem())
        problems.push_back(*problem);
    }
  }

  // Long enough for any command to finish or be abandoned
  void settle() { run(90000); }

  // A command from Home Assistant
  void command(const ClimateCommand &command) {
    controller.command(command);
    if (const auto problem = controller.take_problem())
      problems.push_back(*problem);
  }

  ClimateState shown() const { return controller.climate_state().value(); }
};

inline ClimateCommand set_hvac(HvacMode hvac_mode) { return {hvac_mode, {}, {}}; }
inline ClimateCommand set_preset(Mode preset) { return {{}, preset, {}}; }
inline ClimateCommand set_temperature(int temperature) { return {{}, {}, temperature}; }

// The Heater off, once the Display has been read
inline Rig off_rig() {
  Rig rig;
  rig.run(3000);
  return rig;
}

// The Heater turned on by a person, in this Mode at this Set Temperature, with a
// Heater Timer of their own, so the device leaves it alone
inline Rig on_rig(Mode mode = Mode::LOW_HEAT, int set_temperature = 68) {
  Rig rig;
  rig.heater.press_at_heater(Button::POWER, 0);
  while (rig.heater.set_temperature() != set_temperature)
    rig.heater.press_at_heater(rig.heater.set_temperature() < set_temperature ? Button::UP : Button::DOWN, 0);
  while (rig.heater.mode() != mode)
    rig.heater.press_at_heater(Button::MODE, 0);
  rig.heater.press_at_heater(Button::TIMER, 0);
  for (int hour = 0; hour < 8; hour++)
    rig.heater.press_at_heater(Button::UP, 0);
  // Long enough for it to lock in
  rig.run(8000);
  return rig;
}

}  // namespace vornado_heater
}  // namespace esphome
