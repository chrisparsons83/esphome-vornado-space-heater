#pragma once

// The Heater controller: reaches what Home Assistant asks for by reading the
// Display, pressing a step at a time and checking the result. The Display always
// wins. No ESPHome dependency: it is also built and tested on the host.

#include <cstdint>
#include <optional>
#include <string>

#include "display_decoder.h"
#include "heater_button.h"

namespace esphome {
namespace vornado_heater {

enum class HvacMode { OFF, HEAT, FAN_ONLY };

// One climate call. An empty value leaves that setting as it is.
struct ClimateCommand {
  std::optional<HvacMode> hvac_mode;
  // High Heat or Low Heat
  std::optional<Mode> preset;
  std::optional<int> temperature;
};

// What the climate entity shows. Temperatures are °F.
struct ClimateState {
  HvacMode hvac_mode{HvacMode::OFF};
  std::optional<Mode> preset;
  // The Set Temperature: empty in Fan Only, or if none has been read
  std::optional<int> target_temperature;
  // The Room Temperature
  std::optional<float> current_temperature;

  bool operator==(const ClimateState &other) const {
    return hvac_mode == other.hvac_mode && preset == other.preset && target_temperature == other.target_temperature &&
           current_temperature == other.current_temperature;
  }
};

class HeaterController {
 public:
  static constexpr int MIN_TEMPERATURE = 60;
  static constexpr int MAX_TEMPERATURE = 90;
  // Between the presses of a burst
  static constexpr uint32_t PRESS_SPACING_MS = 300;
  // The digits change too fast during a burst for 2 frames to match, so a long
  // change stops to be read before the Display would count as unreadable
  static constexpr int MAX_BURST = 15;
  // A press that hasn't shown up on a reading this long after it never arrived
  static constexpr uint32_t CONFIRM_MS = 4000;
  // Longer for an Off: the Display stays lit for an 8 s countdown
  static constexpr uint32_t OFF_CONFIRM_MS = 12000;
  // Past either of those with no reading at all, the command is given up
  static constexpr uint32_t NOT_READ_MS = 10000;
  static constexpr int RETRIES = 2;

  // Calls made while a command is in progress add to it
  void command(const ClimateCommand &command);

  // Every reading the stabiliser has just confirmed, changed or not. A press is
  // only judged on a reading that has arrived since.
  void on_reading(const DisplayReading &reading, uint32_t now_ms);

  // Call often. Returns the button to press now, if any. Times are milliseconds
  // since boot and may wrap.
  std::optional<Button> tick(uint32_t now_ms);

  void set_shed_sensor_temperature(std::optional<float> fahrenheit) { this->shed_sensor_temperature_ = fahrenheit; }
  // Minutes after midnight, or empty if the time isn't known
  void set_clock(std::optional<int> minute_of_day) { this->minute_of_day_ = minute_of_day; }

  // Empty until the Display has been read
  std::optional<ClimateState> climate_state() const;

  // Each new Last Problem, once. The Heater alerts blueprint matches on the
  // wording, which keeps the three kinds apart ("time unknown" for HH:MM
  // until the clock is known):
  //   "<command> abandoned: <reason> (HH:MM)"
  //   "<command> refused: <reason> (HH:MM)"
  //   "Command blocked: <reason> (HH:MM)"
  std::optional<std::string> take_problem();

 private:
  // A step that has been started and not yet judged
  struct Step {
    Button button;
    // What the Display showed when it started
    DisplayReading before;
    // Presses of a burst still to send, and sent
    int unsent;
    int sent{0};
    uint32_t last_press_ms{0};
    // A reading has arrived long enough after the last press to judge it
    bool due{false};
    // An Off has blanked the Display
    bool blanked{false};

    // +1 for a + press, -1 for a −
    int direction() const { return this->button == Button::UP ? 1 : -1; }

    uint32_t confirm_ms() const {
      return this->button == Button::POWER && this->before.lit ? OFF_CONFIRM_MS : CONFIRM_MS;
    }
  };

  // A Power press whose result hasn't been seen. It outlives an abandoned
  // command: another press could undo it.
  struct PowerPress {
    bool wanted_lit;
    uint32_t ms;
    uint32_t confirm_ms;
  };

  bool accepts_(const ClimateCommand &command);
  bool explains_(const DisplayReading &reading);
  std::optional<Button> press_(uint32_t now_ms);
  std::optional<Button> start_next_step_(uint32_t now_ms);
  std::optional<Button> start_(Button button, int presses, uint32_t now_ms);
  void abandon_if_not_read_(uint32_t pressed_ms, uint32_t confirm_ms, uint32_t now_ms);
  void abandon_(const char *reason);
  const char *command_name_() const;
  void report_(const std::string &problem);
  void finish_();

  std::optional<DisplayReading> reading_;
  std::optional<int> last_set_temperature_;
  std::optional<Mode> last_heat_mode_;
  std::optional<float> shed_sensor_temperature_;
  std::optional<int> minute_of_day_;
  std::optional<std::string> problem_;

  // What the command in progress is reaching for
  std::optional<ClimateCommand> target_;
  std::optional<Step> step_;
  std::optional<PowerPress> power_press_;
  // Times in a row a step has changed nothing
  int failures_{0};
  // The command in progress has had to turn the Heater on
  bool turning_on_{false};
};

}  // namespace vornado_heater
}  // namespace esphome
