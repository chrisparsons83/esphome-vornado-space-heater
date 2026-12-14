#pragma once

// A stand-in for the Heater on the host: it reacts to presses the way the real
// one does and shows the result on its Display.

#include <algorithm>
#include <array>
#include <cstdint>
#include <optional>
#include <vector>

#include "display_decoder.h"
#include "heater_button.h"

namespace esphome {
namespace vornado_heater {

class SimulatedHeater {
 public:
  static constexpr uint32_t COUNTDOWN_MS = 8000;

  struct Press {
    Button button;
    uint32_t ms;
  };

  // A press sent by the device over IR
  void press(Button button, uint32_t now_ms) {
    sent_.push_back({button, now_ms});
    int &drops = drops_[static_cast<int>(button)];
    if (drops > 0) {
      drops--;
      return;
    }
    press_at_heater(button, now_ms);
  }

  // A press by a person, at the Heater or with its own remote
  void press_at_heater(Button button, uint32_t now_ms) {
    if (button == Button::POWER) {
      on_ = !on_;
      if (!on_)
        off_ms_ = now_ms;
      return;
    }
    if (!on_)
      return;
    if (button == Button::MODE) {
      mode_ = next(mode_);
    } else if (mode_ != Mode::FAN_ONLY) {
      set_temperature_ = std::clamp(set_temperature_ + (button == Button::UP ? 1 : -1), 60, 90);
    }
  }

  // The next `count` presses of this button from the device never arrive
  void drop_next(Button button, int count = 1) { drops_[static_cast<int>(button)] = count; }

  void set_display_temperature(int value) { display_temperature_ = value; }

  DisplayReading display(uint32_t now_ms) const {
    DisplayReading reading;
    // Still lit, showing the same, while an Off counts down
    reading.lit = on_ || (off_ms_ && now_ms - *off_ms_ < COUNTDOWN_MS);
    if (!reading.lit)
      return reading;
    reading.display_temperature = display_temperature_;
    reading.mode = mode_;
    if (mode_ != Mode::FAN_ONLY)
      reading.set_temperature = set_temperature_;
    return reading;
  }

  bool on() const { return on_; }
  Mode mode() const { return mode_; }
  int set_temperature() const { return set_temperature_; }

  // Every press the device has sent, in order
  const std::vector<Press> &sent() const { return sent_; }

  int presses(Button button) const {
    return static_cast<int>(
        std::count_if(sent_.begin(), sent_.end(), [&](const Press &p) { return p.button == button; }));
  }

 private:
  static Mode next(Mode mode) {
    switch (mode) {
      case Mode::LOW_HEAT:
        return Mode::HIGH_HEAT;
      case Mode::HIGH_HEAT:
        return Mode::FAN_ONLY;
      case Mode::FAN_ONLY:
        return Mode::LOW_HEAT;
    }
    return mode;
  }

  bool on_{false};
  std::optional<uint32_t> off_ms_;
  Mode mode_{Mode::LOW_HEAT};
  int set_temperature_{68};
  int display_temperature_{55};
  std::vector<Press> sent_;
  std::array<int, 4> drops_{};
};

}  // namespace vornado_heater
}  // namespace esphome
