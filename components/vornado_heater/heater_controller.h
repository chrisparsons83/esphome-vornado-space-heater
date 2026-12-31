#pragma once

// The Heater controller: reaches what Home Assistant asks for by reading the
// Display, pressing a step at a time and checking the result. The Display always
// wins, except that the Heater is kept to the Earliest On - Latest Off window and
// given a Heater Timer. No ESPHome dependency: it is also built and tested on the
// host.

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
  // Longer for an Off: the Display stays lit for a Countdown that blanks about
  // 9 s after the press, and a blank Display takes 2 frames to confirm
  static constexpr uint32_t OFF_CONFIRM_MS = 15000;
  // A Blind Off watches the Display lit first, in case the Heater is already off
  // and only counting down: longer than the Countdown and the 2 frames that
  // confirm the Display has gone out
  static constexpr uint32_t BLIND_OFF_WAIT_MS = 12000;
  // Past the time a press has to show up by this long, with no reading at all, the
  // command is given up
  static constexpr uint32_t NOT_READ_MS = 10000;
  static constexpr int RETRIES = 2;
  // The Heater Timer locks in 5 s after the last press, then has to be read
  static constexpr uint32_t TIMER_CONFIRM_MS = 7000;
  static constexpr int MAX_TIMER_HOURS = 12;
  // After a turn-on at the Heater, the Heater Timer digits have to stay the same
  // this long before they're touched, so a person can set their own
  static constexpr uint32_t HEATER_SETTLE_MS = 10000;
  // Longer than the Countdown: a Display that is only counting down has blanked
  // by then, and a Power press would turn the Heater back on
  static constexpr uint32_t WINDOW_OFF_AFTER_MS = 15000;
  // Longer in the Heater Timer's last hour: one set on the hour runs out up to a
  // minute after Latest Off, and the time it took to set
  static constexpr uint32_t LAST_HOUR_OFF_AFTER_MS = 90000;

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

  // Whether the Display can be read now, from the stabiliser. While it can't, only
  // a Blind Off is pressed and the Room Temperature is the Shed Sensor's.
  void set_display_readable(bool readable) { this->display_unreadable_ = !readable; }
  // Whether the Display's backlight is lit, which keeps updating while the
  // Display can't be read. Empty if no recent frame has told.
  void set_display_lit(std::optional<bool> lit) { this->display_lit_ = lit; }

  // The window the Heater may run in, in minutes after midnight
  void set_earliest_on(int minute_of_day) { this->earliest_on_ = minute_of_day; }
  void set_latest_off(int minute_of_day) { this->latest_off_ = minute_of_day; }

  // Empty until the Display has been read
  std::optional<ClimateState> climate_state() const;

  // Each new Last Problem, once. The Heater alerts blueprint matches on the
  // wording, which keeps the four kinds apart ("time unknown" for HH:MM
  // until the clock is known):
  //   "<command> abandoned: <reason> (HH:MM)"
  //   "<command> refused: <reason> (HH:MM)"
  //   "Command blocked: <reason> (HH:MM)"
  // and, when the device switches the Heater off by itself, other than at Latest
  // Off:
  //   "Turned off: <reason> (HH:MM)"
  std::optional<std::string> take_problem();

  // Records a problem the device itself noticed, such as a realignment, in the
  // same form and with the same time as the controller's own
  void note_problem(const std::string &problem) { this->report_(problem); }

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
    // Puts back a Set Temperature that setting the Heater Timer moved
    bool restores{false};
    // A TIMER step that cancels a running Heater Timer: two Timer presses
    bool cancels{false};

    // Part of setting the Heater Timer, rather than of a command
    bool for_timer() const { return this->button == Button::TIMER || this->restores; }

    // +1 for a + press, -1 for a −
    int direction() const { return this->button == Button::UP ? 1 : -1; }

    // Of a TIMER step that sets the Heater Timer: a Timer press, then + once
    // for each of these. A cancel has none: it's judged by the timer having gone.
    int hours() const { return this->cancels ? 0 : this->sent + this->unsent - 1; }

    // + presses the step can have sent, which raise the Set Temperature if the
    // Timer press was lost. A cancel sends only Timer presses.
    int up_presses_sent() const { return this->cancels || this->sent <= 1 ? 0 : this->sent - 1; }

    uint32_t confirm_ms() const {
      if (this->button == Button::TIMER)
        return TIMER_CONFIRM_MS;
      return this->button == Button::POWER && this->before.lit ? OFF_CONFIRM_MS : CONFIRM_MS;
    }
  };

  // Why the device is switching the Heater off by itself
  enum class OwnOff { NO_HEATER_TIMER, OUTSIDE_WINDOW };

  // The Heater has been turned on, and is owed a Heater Timer
  struct TimerDue {
    // Turned on or changed by a person, or already on after a restart: a Heater
    // Timer it has is left alone
    bool at_heater{false};
    // The Heater Timer on the Display, since when, and whether that's long enough
    std::optional<int> shown{};
    uint32_t since_ms{0};
    bool settled{true};
    // Presses that ended without the Display showing what they should
    int failures{0};
  };

  // A Power press whose result hasn't been seen. It outlives an abandoned
  // command: another press could undo it.
  struct PowerPress {
    bool wanted_lit;
    uint32_t ms;
    uint32_t confirm_ms;
  };

  // An Off carried out while the Display is lit but can't be read. Waits for the
  // backlight to go out, presses Power once, then waits for it to go out again.
  struct BlindOff {
    bool pressed{false};
    std::optional<uint32_t> since_ms;
  };

  bool accepts_(const ClimateCommand &command);
  bool can_blind_off_(const ClimateCommand &command) const;
  // The Display is lit now, and was last read with the Heater on
  bool lit_and_read_on_() const;
  void begin_blind_off_(std::optional<uint32_t> now_ms);
  std::optional<Button> tick_blind_off_(uint32_t now_ms);
  void start_own_blind_off_(uint32_t now_ms);
  void complete_blind_off_();
  void abandon_blind_off_(const char *reason);
  bool turning_off_() const { return this->target_ && this->target_->hvac_mode == HvacMode::OFF; }
  bool in_window_() const;
  // Why Home Assistant can't turn the Heater on now, or null
  const char *turn_on_refusal_() const;
  void refuse_turn_on_();
  void owe_timer_at_heater_(const DisplayReading &reading, uint32_t now_ms);
  void enforce_window_(uint32_t now_ms);
  // The Heater is running outside the window: reports who started it, if that's
  // not yet been said, and sends the device's own Off
  void switch_off_outside_window_();
  // What enforce_window_() and a Blind Off keep about the time outside the window
  void forget_time_outside_();
  // And about this run of the Heater
  void forget_run_();
  bool explains_(const DisplayReading &reading);
  std::optional<Button> press_(uint32_t now_ms);
  std::optional<Button> next_step_(uint32_t now_ms);
  std::optional<Button> start_timer_step_(uint32_t now_ms);
  void switch_off_(OwnOff reason, const char *problem);
  std::optional<Button> judge_timer_step_(uint32_t now_ms);
  std::optional<Button> start_command_step_(uint32_t now_ms);
  std::optional<Button> start_temperature_step_(int set_temperature, uint32_t now_ms);
  std::optional<Button> start_(Button button, int presses, uint32_t now_ms, bool cancels = false);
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
  int earliest_on_{6 * 60};
  int latest_off_{17 * 60};
  std::optional<TimerDue> timer_due_;
  // What the Set Temperature was before setting the Heater Timer, until that's
  // done: + presses raise it if the Timer press is lost. It outlives timer_due_,
  // so a Heater switched off meanwhile has it put back at the next turn-on.
  std::optional<int> restore_temperature_;
  // Set while the target is the device's own Off
  std::optional<OwnOff> own_off_;
  // Given up for want of a reading: no Heater Timer is set until there is one
  bool unread_{false};
  // The Display can't be read now, as the stabiliser last said
  bool display_unreadable_{false};
  // Whether the Display's backlight is lit, as the stabiliser last said
  std::optional<bool> display_lit_;
  // A Blind Off in progress, and the last one having worked
  std::optional<BlindOff> blind_off_;
  bool blind_off_done_{false};
  // One failed outside the window: the device doesn't press again until the
  // Display has been read, or the window has opened
  bool blind_off_failed_{false};
  // When the Display was first read lit outside the window
  std::optional<uint32_t> outside_since_ms_;
  // The Heater Timer has gone from the Display since then
  bool timer_gone_outside_{false};
  // This run has been in the window, or has been reported for not being
  bool run_accounted_for_{false};
  // This run had started before the controller did, so who started it isn't known
  bool on_at_restart_{false};
  // The Off outside the window never took, so it isn't sent again
  bool window_off_failed_{false};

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
