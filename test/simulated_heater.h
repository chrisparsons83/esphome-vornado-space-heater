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
  // The real Countdown blanks about 9 s after the press: rounded up, so the
  // controller is tested against the longer case
  static constexpr uint32_t COUNTDOWN_MS = 10000;
  // A Heater Timer being set locks in this long after the last press
  static constexpr uint32_t TIMER_LOCK_MS = 5000;
  // How long each half of its flashing lasts
  static constexpr uint32_t FLASH_MS = 500;
  static constexpr uint32_t HOUR_MS = 3600000;
  // What a Heater Timer being set can show: 0 to 12 hours, wrapping at both ends
  static constexpr int TIMER_POSITIONS = 13;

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
    advance(now_ms);
    if (button == Button::POWER) {
      on_ = !on_;
      if (!on_)
        turn_off(now_ms);
      return;
    }
    if (!on_)
      return;
    if (button == Button::MODE) {
      mode_ = next(mode_);
    } else if (button == Button::TIMER) {
      if (setting_) {
        if (setting_->opened_on_running) {
          setting_.reset();
          running_.reset();
        } else {
          setting_->hours = (setting_->hours + 1) % TIMER_POSITIONS;
          setting_->ms = now_ms;
        }
      } else if (running_) {
        setting_ = Timer{hours_left_(now_ms), now_ms, true};
      } else {
        setting_ = Timer{0, now_ms};
      }
    } else if (setting_) {
      const int step = button == Button::UP ? 1 : -1;
      setting_->hours = (setting_->hours + step + TIMER_POSITIONS) % TIMER_POSITIONS;
      setting_->ms = now_ms;
      setting_->adjusted = true;
    } else if (mode_ != Mode::FAN_ONLY) {
      set_temperature_ = std::clamp(set_temperature_ + (button == Button::UP ? 1 : -1), 60, 90);
    }
  }

  // Does what the Heater does by itself as time passes
  void advance(uint32_t now_ms) {
    if (setting_ && now_ms - setting_->ms >= TIMER_LOCK_MS) {
      const Timer locked = *setting_;
      setting_.reset();
      if (locked.hours == 0) {
        running_.reset();
      } else if (!(locked.opened_on_running && !locked.adjusted && running_)) {
        // Assumed, not measured: opening a running Heater Timer and leaving it
        // alone carries on its countdown unchanged, and any + or − starts a new
        // one, even if they end on the hours it had
        running_ = Timer{locked.hours, locked.ms + TIMER_LOCK_MS};
      }
    }
    if (running_ && now_ms - running_->ms >= running_->hours * HOUR_MS) {
      on_ = false;
      turn_off(running_->ms + running_->hours * HOUR_MS);
    }
  }

  // The hours left on a Heater Timer that has locked in, rounded up
  std::optional<int> timer(uint32_t now_ms) {
    advance(now_ms);
    if (!running_)
      return {};
    return hours_left_(now_ms);
  }

  // The next `count` presses of this button from the device never arrive
  void drop_next(Button button, int count = 1) { drops_[static_cast<int>(button)] = count; }

  void set_display_temperature(int value) { display_temperature_ = value; }

  DisplayReading display(uint32_t now_ms) {
    advance(now_ms);
    DisplayReading reading;
    // Still lit while an Off counts down, showing only the Countdown
    reading.lit = on_ || (off_ms_ && now_ms - *off_ms_ < COUNTDOWN_MS);
    reading.counting_down = reading.lit && !on_;
    if (!reading.lit || reading.counting_down)
      return reading;
    reading.display_temperature = display_temperature_;
    reading.mode = mode_;
    if (mode_ != Mode::FAN_ONLY)
      reading.set_temperature = set_temperature_;
    if (!setting_)
      reading.heater_timer = timer(now_ms);
    else if ((now_ms - setting_->ms) / FLASH_MS % 2 == 0)
      reading.heater_timer = setting_->hours;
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
  // Hours set, or being set, and since when
  struct Timer {
    int hours;
    uint32_t ms;
    // A setting opened on a running timer: Timer cancels it instead of adding
    bool opened_on_running{false};
    // A setting whose hours + or − changed
    bool adjusted{false};
  };

  int hours_left_(uint32_t now_ms) const {
    const uint32_t left = running_->hours * HOUR_MS - (now_ms - running_->ms);
    return static_cast<int>((left + HOUR_MS - 1) / HOUR_MS);
  }

  // The Countdown starts, and the Heater Timer is forgotten
  void turn_off(uint32_t now_ms) {
    off_ms_ = now_ms;
    setting_.reset();
    running_.reset();
  }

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
  std::optional<Timer> setting_;
  std::optional<Timer> running_;
  Mode mode_{Mode::LOW_HEAT};
  int set_temperature_{68};
  int display_temperature_{55};
  std::vector<Press> sent_;
  std::array<int, 5> drops_{};
};

}  // namespace vornado_heater
}  // namespace esphome
