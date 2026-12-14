#include "heater_controller.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>

namespace esphome {
namespace vornado_heater {

static Mode next_mode(Mode mode) {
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

static HvacMode hvac_mode_of(const DisplayReading &reading) {
  if (!reading.lit)
    return HvacMode::OFF;
  return reading.mode == Mode::FAN_ONLY ? HvacMode::FAN_ONLY : HvacMode::HEAT;
}

void HeaterController::command(const ClimateCommand &command) {
  if (!this->accepts_(command))
    return;
  ClimateCommand target = this->target_.value_or(ClimateCommand{});
  if (command.hvac_mode) {
    target.hvac_mode = command.hvac_mode;
    if (*command.hvac_mode != HvacMode::HEAT) {
      target.preset.reset();
      target.temperature.reset();
    }
  }
  const bool heats = !command.hvac_mode || *command.hvac_mode == HvacMode::HEAT;
  if (command.preset && heats)
    target.preset = command.preset;
  if (command.temperature && heats)
    target.temperature = std::clamp(*command.temperature, MIN_TEMPERATURE, MAX_TEMPERATURE);
  // failures_ is kept: a call that adds to a command doesn't give a failing step
  // more retries
  this->target_ = target;
  // Stop a burst short: what's left of it is worked out again from the Display
  if (this->step_ && this->step_->button != Button::POWER)
    this->step_->unsent = 0;
}

bool HeaterController::accepts_(const ClimateCommand &command) {
  if (!command.hvac_mode && !command.preset && !command.temperature)
    return false;
  if (!this->reading_) {
    this->report_("Command blocked: Display unreadable");
    return false;
  }
  // A preset or temperature on its own never turns the Heater on or changes its
  // HVAC mode, so it needs the Heater to be heating, or about to be
  if (command.hvac_mode)
    return true;
  const HvacMode hvac_mode = this->target_ && this->target_->hvac_mode ? *this->target_->hvac_mode
                                                                        : hvac_mode_of(*this->reading_);
  if (hvac_mode == HvacMode::HEAT)
    return true;
  const std::string what = command.preset ? "Preset" : "Temperature change";
  this->report_(what + " refused: Heater is " + (hvac_mode == HvacMode::OFF ? "off" : "in Fan Only"));
  return false;
}

void HeaterController::on_reading(const DisplayReading &reading, uint32_t now_ms) {
  if (this->power_press_ && (reading.lit == this->power_press_->wanted_lit ||
                             now_ms - this->power_press_->ms >= this->power_press_->confirm_ms))
    this->power_press_.reset();

  const bool explained = !this->step_ || this->explains_(reading);
  this->reading_ = reading;
  if (reading.set_temperature)
    this->last_set_temperature_ = reading.set_temperature;
  if (reading.mode && *reading.mode != Mode::FAN_ONLY)
    this->last_heat_mode_ = reading.mode;

  if (!explained) {
    this->abandon_("Display changed at the Heater");
  } else if (this->step_ && this->step_->unsent == 0 &&
             now_ms - this->step_->last_press_ms >= this->step_->confirm_ms()) {
    this->step_->due = true;
  }
}

// Whether the step in progress can account for what the Display now shows
bool HeaterController::explains_(const DisplayReading &reading) {
  Step &step = *this->step_;
  const DisplayReading &before = step.before;
  if (step.button == Button::POWER) {
    // Turning on restores whatever the Heater had, so anything goes
    if (!before.lit)
      return true;
    // Lit again after blanking is someone turning it back on
    if (!reading.lit) {
      step.blanked = true;
      return true;
    }
    // The countdown shows what was there: anything else was done at the Heater
    return !step.blanked && reading.mode == before.mode && reading.set_temperature == before.set_temperature;
  }
  if (!reading.lit)
    return false;
  if (step.button == Button::MODE) {
    // Fan Only hides the Set Temperature
    const bool temperature_held = !reading.set_temperature || !before.set_temperature ||
                                  reading.set_temperature == before.set_temperature;
    return temperature_held && (reading.mode == before.mode || reading.mode == next_mode(*before.mode));
  }
  if (reading.mode != before.mode || !reading.set_temperature)
    return false;
  // Between what was last read and as far as the presses sent can take it
  const int moved = step.direction() * (*reading.set_temperature - *this->reading_->set_temperature);
  const int past = step.direction() * (*reading.set_temperature - *before.set_temperature) - step.sent;
  return moved >= 0 && past <= 0;
}

std::optional<Button> HeaterController::tick(uint32_t now_ms) {
  if (!this->target_)
    return {};
  if (!this->step_)
    return this->start_next_step_(now_ms);

  Step &step = *this->step_;
  if (step.unsent > 0)
    return this->press_(now_ms);

  bool done = false;
  bool changed = false;
  if (step.button == Button::POWER) {
    changed = this->reading_->lit != step.before.lit;
    // An Off counts only once the countdown is well over
    done = changed && (!step.before.lit || step.due);
  } else if (step.button == Button::MODE) {
    changed = this->reading_->mode != step.before.mode;
    done = changed;
  } else {
    changed = this->reading_->set_temperature != step.before.set_temperature;
    done = this->reading_->set_temperature == *step.before.set_temperature + step.direction() * step.sent;
  }

  if (!done && !step.due) {
    this->abandon_if_not_read_(step.last_press_ms, step.confirm_ms(), now_ms);
    return {};
  }
  if (changed) {
    this->failures_ = 0;
  } else if (++this->failures_ > RETRIES) {
    this->abandon_(step.button == Button::POWER  ? "Power not confirmed"
                   : step.button == Button::MODE ? "Mode not confirmed"
                                                 : "Set Temperature not confirmed");
    return {};
  }
  this->step_.reset();
  return this->start_next_step_(now_ms);
}

// Compares the target with the Display, in the order Power, Mode, Set
// Temperature, and starts on the first that differs
std::optional<Button> HeaterController::start_next_step_(uint32_t now_ms) {
  const DisplayReading &shown = *this->reading_;
  ClimateCommand &target = *this->target_;

  const bool want_lit = !target.hvac_mode || *target.hvac_mode != HvacMode::OFF;
  if (shown.lit != want_lit) {
    // Only a command that asks for an HVAC mode may press Power
    if (!target.hvac_mode) {
      this->abandon_("Display changed at the Heater");
      return {};
    }
    this->turning_on_ = want_lit;
    if (this->power_press_) {
      this->abandon_if_not_read_(this->power_press_->ms, this->power_press_->confirm_ms, now_ms);
      return {};
    }
    return this->start_(Button::POWER, 1, now_ms);
  }
  if (!want_lit) {
    this->finish_();
    return {};
  }

  // Heat with no preset keeps the heat Mode, but has to leave Fan Only
  if (!target.preset && target.hvac_mode == HvacMode::HEAT && shown.mode == Mode::FAN_ONLY)
    target.preset = this->last_heat_mode_.value_or(Mode::HIGH_HEAT);
  const std::optional<Mode> mode =
      target.hvac_mode == HvacMode::FAN_ONLY ? std::optional<Mode>(Mode::FAN_ONLY) : target.preset;
  if (mode && shown.mode && shown.mode != mode)
    return this->start_(Button::MODE, 1, now_ms);

  if (target.temperature && shown.set_temperature && shown.set_temperature != target.temperature) {
    const int difference = *target.temperature - *shown.set_temperature;
    return this->start_(difference > 0 ? Button::UP : Button::DOWN, std::min(std::abs(difference), MAX_BURST), now_ms);
  }
  this->finish_();
  return {};
}

std::optional<Button> HeaterController::start_(Button button, int presses, uint32_t now_ms) {
  this->step_ = Step{button, *this->reading_, presses};
  if (button == Button::POWER)
    this->power_press_ = PowerPress{!this->reading_->lit, now_ms, this->step_->confirm_ms()};
  return this->press_(now_ms);
}

std::optional<Button> HeaterController::press_(uint32_t now_ms) {
  Step &step = *this->step_;
  if (step.sent > 0 && now_ms - step.last_press_ms < PRESS_SPACING_MS)
    return {};
  step.sent++;
  step.unsent--;
  step.last_press_ms = now_ms;
  return step.button;
}

// Past the time a press should have shown up, with no reading at all since
void HeaterController::abandon_if_not_read_(uint32_t pressed_ms, uint32_t confirm_ms, uint32_t now_ms) {
  if (now_ms - pressed_ms >= confirm_ms + NOT_READ_MS)
    this->abandon_("Display not read");
}

void HeaterController::abandon_(const char *reason) {
  this->report_(std::string(this->command_name_()) + " abandoned: " + reason);
  this->finish_();
}

const char *HeaterController::command_name_() const {
  if (this->target_->hvac_mode == HvacMode::OFF)
    return "Turn-off";
  if (this->turning_on_)
    return "Turn-on";
  const bool temperature_step =
      this->step_ && (this->step_->button == Button::UP || this->step_->button == Button::DOWN);
  if (temperature_step || (!this->target_->hvac_mode && !this->target_->preset))
    return "Temperature change";
  return "Mode change";
}

void HeaterController::finish_() {
  this->target_.reset();
  this->step_.reset();
  this->failures_ = 0;
  this->turning_on_ = false;
}

void HeaterController::report_(const std::string &problem) {
  char time[16] = "time unknown";
  if (this->minute_of_day_)
    std::snprintf(time, sizeof(time), "%02d:%02d", *this->minute_of_day_ / 60 % 24, *this->minute_of_day_ % 60);
  this->problem_ = problem + " (" + time + ")";
}

std::optional<std::string> HeaterController::take_problem() {
  std::optional<std::string> problem;
  problem.swap(this->problem_);
  return problem;
}

std::optional<ClimateState> HeaterController::climate_state() const {
  if (!this->reading_)
    return {};
  const DisplayReading &shown = *this->reading_;
  ClimateState state;
  state.hvac_mode = hvac_mode_of(shown);
  state.current_temperature = this->shed_sensor_temperature_;
  if (shown.lit && shown.display_temperature)
    state.current_temperature = static_cast<float>(*shown.display_temperature);
  if (state.hvac_mode == HvacMode::HEAT)
    state.preset = shown.mode;
  if (state.hvac_mode != HvacMode::FAN_ONLY)
    state.target_temperature = this->last_set_temperature_;
  return state;
}

}  // namespace vornado_heater
}  // namespace esphome
