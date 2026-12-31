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
  // Counting down after an Off is already off
  if (!reading.lit || reading.counting_down)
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
  // What Home Assistant asks for takes over from the device's own Off
  this->own_off_.reset();
  if (this->display_unreadable_) {
    // Only an Off gets here, as a Blind Off. Its wait starts at the next tick().
    if (!this->blind_off_)
      this->begin_blind_off_({});
    return;
  }
  if (!this->step_)
    return;
  // An Off doesn't wait for the Heater Timer
  if (target.hvac_mode == HvacMode::OFF && this->step_->for_timer())
    this->step_.reset();
  // Stop a burst short: what's left of it is worked out again from the Display
  else if (this->step_->button == Button::UP || this->step_->button == Button::DOWN)
    this->step_->unsent = 0;
}

bool HeaterController::accepts_(const ClimateCommand &command) {
  if (!command.hvac_mode && !command.preset && !command.temperature)
    return false;
  // While the Display can't be read, only a Blind Off is taken. The last state stays.
  if (!this->reading_ || this->display_unreadable_) {
    if (this->can_blind_off_(command))
      return true;
    this->report_("Command blocked: Display unreadable");
    return false;
  }
  if (command.hvac_mode && *command.hvac_mode != HvacMode::OFF) {
    // Including a Heater that's lit only because an Off is still counting down
    const bool turns_on = !this->reading_->lit || this->turning_off_() ||
                          (this->power_press_ && !this->power_press_->wanted_lit);
    if (turns_on && this->turn_on_refusal_() != nullptr) {
      this->refuse_turn_on_();
      return false;
    }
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

bool HeaterController::can_blind_off_(const ClimateCommand &command) const {
  if (!command.hvac_mode || *command.hvac_mode != HvacMode::OFF)
    return false;
  return this->lit_and_read_on_();
}

bool HeaterController::lit_and_read_on_() const {
  return this->display_lit_ == true && this->reading_ && hvac_mode_of(*this->reading_) != HvacMode::OFF;
}

// Takes over from the step in progress: nothing else can be seen to have worked
void HeaterController::begin_blind_off_(std::optional<uint32_t> now_ms) {
  this->blind_off_ = BlindOff{};
  this->blind_off_->since_ms = now_ms;
  this->blind_off_done_ = false;
  this->step_.reset();
  this->failures_ = 0;
  this->turning_on_ = false;
}

const char *HeaterController::turn_on_refusal_() const {
  if (!this->minute_of_day_)
    return "Clock not synced";
  if (*this->minute_of_day_ < this->earliest_on_)
    return "before Earliest On";
  if (*this->minute_of_day_ >= this->latest_off_)
    return "after Latest Off";
  // There's no whole hour left for the Heater Timer
  if (this->latest_off_ - *this->minute_of_day_ < 60)
    return "less than 1 h before Latest Off";
  return nullptr;
}

void HeaterController::refuse_turn_on_() {
  this->report_(std::string("Turn-on refused: ") + this->turn_on_refusal_());
}

void HeaterController::on_reading(const DisplayReading &reading, uint32_t now_ms) {
  // The Display is readable again, so it is followed again
  this->blind_off_done_ = false;
  this->blind_off_failed_ = false;
  if (this->blind_off_ && !this->blind_off_->pressed)
    this->blind_off_.reset();
  // Lit by the Power press that's still to be confirmed
  const bool turned_on = reading.lit && this->power_press_ && this->power_press_->wanted_lit;
  // Also true of the first reading of a Heater that's already on
  const bool was_lit = this->reading_ && this->reading_->lit;
  if (!this->reading_)
    this->on_at_restart_ = reading.lit;
  if (turned_on) {
    this->timer_due_ = TimerDue{};
  } else if (reading.lit && !was_lit) {
    this->owe_timer_at_heater_(reading, now_ms);
    this->restore_temperature_.reset();
  } else if (!reading.lit) {
    this->timer_due_.reset();
  }
  // Presses may have gone unseen while it couldn't be read
  const bool was_unread = this->unread_;
  this->unread_ = false;

  // It may have run out, so a Countdown may have just started. Only once, so
  // digits that come and go can't put the Off off for good.
  if (this->outside_since_ms_ && !this->timer_gone_outside_ && this->reading_->heater_timer &&
      !reading.heater_timer) {
    this->timer_gone_outside_ = true;
    this->outside_since_ms_ = now_ms;
  }

  if (this->timer_due_ && !this->timer_due_->settled) {
    TimerDue &due = *this->timer_due_;
    if (reading.heater_timer != due.shown) {
      due.shown = reading.heater_timer;
      due.since_ms = now_ms;
    } else {
      due.settled = now_ms - due.since_ms >= HEATER_SETTLE_MS;
    }
  }

  if (this->power_press_ && (reading.lit == this->power_press_->wanted_lit ||
                             now_ms - this->power_press_->ms >= this->power_press_->confirm_ms))
    this->power_press_.reset();

  const bool explained = !this->step_ || this->explains_(reading);
  // A person has chosen another Set Temperature. If the Mode changed too, it was
  // the device's presses that moved it.
  if ((!this->step_ || !explained) && !was_unread && was_lit && reading.lit && reading.mode == this->reading_->mode &&
      reading.set_temperature != this->reading_->set_temperature)
    this->restore_temperature_.reset();
  this->reading_ = reading;
  if (reading.set_temperature)
    this->last_set_temperature_ = reading.set_temperature;
  if (reading.mode && *reading.mode != Mode::FAN_ONLY)
    this->last_heat_mode_ = reading.mode;

  if (!explained) {
    // Whoever is at the Heater keeps what they choose there, so a Heater Timer
    // still owed waits for them
    if (this->timer_due_)
      this->owe_timer_at_heater_(reading, now_ms);
    // The device's own Off isn't given up for a person
    if (this->target_ && !this->own_off_)
      this->abandon_("Display changed at the Heater");
    this->step_.reset();
  } else if (this->step_ && this->step_->unsent == 0 &&
             now_ms - this->step_->last_press_ms >= this->step_->confirm_ms()) {
    this->step_->due = true;
  }
  this->enforce_window_(now_ms);
}

void HeaterController::owe_timer_at_heater_(const DisplayReading &reading, uint32_t now_ms) {
  TimerDue due;
  due.at_heater = true;
  due.shown = reading.heater_timer;
  due.since_ms = now_ms;
  due.settled = false;
  this->timer_due_ = due;
}

bool HeaterController::in_window_() const {
  return this->minute_of_day_ && *this->minute_of_day_ >= this->earliest_on_ &&
         *this->minute_of_day_ < this->latest_off_;
}

// Switches the Heater off if it's running outside the window. Only ever on a
// reading just taken.
void HeaterController::enforce_window_(uint32_t now_ms) {
  // A Display that's only counting down is a Heater already off: pressing Power
  // during it would turn it back on
  const bool lit = this->reading_->lit && !this->reading_->counting_down;
  if (!lit)
    this->forget_run_();
  if (!lit || !this->minute_of_day_ || this->in_window_()) {
    this->forget_time_outside_();
    if (lit && this->in_window_()) {
      this->run_accounted_for_ = true;
      // The window has moved since the Off was decided on
      if (this->own_off_ == OwnOff::OUTSIDE_WINDOW)
        this->finish_();
    }
    return;
  }

  if (!this->outside_since_ms_)
    this->outside_since_ms_ = now_ms;
  const uint32_t off_after_ms =
      this->reading_->heater_timer == 1 ? LAST_HOUR_OFF_AFTER_MS : WINDOW_OFF_AFTER_MS;
  if (this->turning_off_() || this->window_off_failed_ || now_ms - *this->outside_since_ms_ < off_after_ms)
    return;
  this->switch_off_outside_window_();
}

void HeaterController::switch_off_outside_window_() {
  // A run that was in the window has only reached Latest Off
  const char *problem = this->run_accounted_for_ ? nullptr
                        : this->on_at_restart_   ? "Turned off: found on outside the window after a restart"
                                                 : "Turned off: turned on at the Heater outside the window";
  this->switch_off_(OwnOff::OUTSIDE_WINDOW, problem);
  this->run_accounted_for_ = true;
}

void HeaterController::forget_time_outside_() {
  this->outside_since_ms_.reset();
  this->timer_gone_outside_ = false;
  this->window_off_failed_ = false;
}

void HeaterController::forget_run_() {
  this->run_accounted_for_ = false;
  this->on_at_restart_ = false;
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
    if (reading.counting_down)
      return !step.blanked;
    // Until the Countdown starts, what was there, or where + presses for the
    // Heater Timer got to before the Off: anything else was done at the Heater
    return !step.blanked && reading.mode == before.mode &&
           (reading.set_temperature == before.set_temperature || this->restore_temperature_);
  }
  if (!reading.lit)
    return false;
  if (step.button == Button::TIMER) {
    // The + presses raise the Set Temperature if the Timer press never arrived
    const bool temperature_held =
        !reading.set_temperature || !before.set_temperature ||
        (*reading.set_temperature >= *before.set_temperature &&
         *reading.set_temperature <= *before.set_temperature + step.up_presses_sent());
    return temperature_held && reading.mode == before.mode;
  }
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
  // A Blind Off that has pressed Power is seen through even if the Display can be
  // read again, so a second press can never turn the Heater back on
  if (this->blind_off_ && this->blind_off_->pressed)
    return this->tick_blind_off_(now_ms);
  if (this->display_unreadable_) {
    // No reading says the window has opened, so the clock has to
    if (this->in_window_()) {
      this->forget_time_outside_();
      this->blind_off_failed_ = false;
    }
    if (!this->blind_off_)
      this->start_own_blind_off_(now_ms);
    if (this->blind_off_)
      return this->tick_blind_off_(now_ms);
    // A step in progress is still given up on as it is with no reading, after its
    // time is up.
    if (this->step_)
      this->abandon_if_not_read_(this->step_->last_press_ms, this->step_->confirm_ms(), now_ms);
    return {};
  }
  this->blind_off_.reset();
  if (!this->step_)
    return this->next_step_(now_ms);

  Step &step = *this->step_;
  if (step.unsent > 0)
    return this->press_(now_ms);
  if (step.for_timer())
    return this->judge_timer_step_(now_ms);

  bool done = false;
  bool changed = false;
  if (step.button == Button::POWER) {
    changed = this->reading_->lit != step.before.lit;
    // An Off counts only once the Countdown is well over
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
    // The device's own Off isn't started again
    if (this->own_off_ == OwnOff::OUTSIDE_WINDOW)
      this->window_off_failed_ = true;
    else if (this->own_off_ == OwnOff::NO_HEATER_TIMER)
      this->timer_due_.reset();
    this->abandon_(step.button == Button::POWER  ? "Power not confirmed"
                   : step.button == Button::MODE ? "Mode not confirmed"
                                                 : "Set Temperature not confirmed");
    return {};
  }
  this->step_.reset();
  return this->next_step_(now_ms);
}

std::optional<Button> HeaterController::tick_blind_off_(uint32_t now_ms) {
  BlindOff &blind = *this->blind_off_;
  if (!blind.since_ms)
    blind.since_ms = now_ms;
  // Gone out: before the press, the Heater was already off. Only a Display seen
  // dark counts, not one that can't be told either way.
  if (this->display_lit_ == false) {
    this->complete_blind_off_();
    return {};
  }
  if (now_ms - *blind.since_ms < (blind.pressed ? OFF_CONFIRM_MS : BLIND_OFF_WAIT_MS))
    return {};
  if (!this->display_lit_) {
    this->abandon_blind_off_("Display not read");
    return {};
  }
  if (!blind.pressed) {
    blind.pressed = true;
    blind.since_ms = now_ms;
    return Button::POWER;
  }
  // Still lit: never retried, as a second press could turn the Heater back on
  if (this->own_off_ == OwnOff::OUTSIDE_WINDOW)
    this->window_off_failed_ = true;
  else if (this->own_off_ == OwnOff::NO_HEATER_TIMER)
    this->timer_due_.reset();
  this->blind_off_failed_ = !this->in_window_();
  this->abandon_blind_off_("Display stayed lit after the press");
  return {};
}

void HeaterController::start_own_blind_off_(uint32_t now_ms) {
  // An Off asked for by Home Assistant is carried on
  if (this->turning_off_()) {
    if (this->lit_and_read_on_())
      this->begin_blind_off_(now_ms);
    return;
  }
  if (!this->minute_of_day_ || this->in_window_() || !this->lit_and_read_on_())
    return;
  if (this->window_off_failed_ || this->blind_off_failed_)
    return;
  if (!this->outside_since_ms_)
    this->outside_since_ms_ = now_ms;
  // The last reading can be hours old, so a Heater Timer about to run out is
  // always allowed for: pressing Power in its Countdown would turn the Heater on
  if (now_ms - *this->outside_since_ms_ < LAST_HOUR_OFF_AFTER_MS)
    return;
  this->switch_off_outside_window_();
  this->begin_blind_off_(now_ms);
}

void HeaterController::complete_blind_off_() {
  const bool was_turning_off = this->turning_off_();
  // A command taken since the press is carried out next
  if (was_turning_off)
    this->finish_();
  this->blind_off_.reset();
  this->blind_off_done_ = was_turning_off;
  this->forget_time_outside_();
  this->forget_run_();
}

// Named for the Off, whatever has been asked for since
void HeaterController::abandon_blind_off_(const char *reason) {
  this->report_(std::string("Turn-off abandoned: ") + reason);
  if (this->turning_off_())
    this->finish_();
  this->blind_off_.reset();
}

// The failsafe comes before whatever else was asked for
std::optional<Button> HeaterController::next_step_(uint32_t now_ms) {
  if (this->timer_due_ && this->timer_due_->settled && this->in_window_() && !this->unread_ &&
      !this->turning_off_()) {
    const auto button = this->start_timer_step_(now_ms);
    // Nothing to press: the Heater Timer is already right
    if (button || this->timer_due_)
      return button;
  }
  if (this->target_)
    return this->start_command_step_(now_ms);
  return {};
}

// One step towards a Heater Timer of the whole hours left until Latest Off
std::optional<Button> HeaterController::start_timer_step_(uint32_t now_ms) {
  const DisplayReading &shown = *this->reading_;
  TimerDue &due = *this->timer_due_;

  // Put back even if another is asked for: the command may never get that far
  if (this->restore_temperature_ && shown.set_temperature && shown.set_temperature != this->restore_temperature_) {
    const auto button = this->start_temperature_step_(*this->restore_temperature_, now_ms);
    this->step_->restores = true;
    return button;
  }
  if (due.failures > RETRIES) {
    this->switch_off_(OwnOff::NO_HEATER_TIMER, "Turned off: Heater Timer could not be set");
    // Kept, to try again if Home Assistant asks for heat before the Off is sent
    due.failures = 0;
    return this->start_command_step_(now_ms);
  }

  const int hours = std::clamp((this->latest_off_ - *this->minute_of_day_) / 60, 1, MAX_TIMER_HOURS);
  const int running = shown.heater_timer.value_or(0);
  // Before the device has tried, a timer on a Heater turned on there is theirs
  if (running == hours || (running > 0 && due.at_heater && due.failures == 0)) {
    this->timer_due_.reset();
    this->restore_temperature_.reset();
    return {};
  }
  this->restore_temperature_ = shown.set_temperature;
  // A running Heater Timer is cancelled by two Timer presses, then set from
  // blank on the next step.
  const bool cancels = running > 0;
  return this->start_(Button::TIMER, cancels ? 2 : 1 + hours, now_ms, cancels);
}

std::optional<Button> HeaterController::judge_timer_step_(uint32_t now_ms) {
  const Step &step = *this->step_;
  const DisplayReading &shown = *this->reading_;
  TimerDue &due = *this->timer_due_;

  const bool restored =
      step.restores && shown.set_temperature == *step.before.set_temperature + step.direction() * step.sent;
  if (!restored && !step.due) {
    this->abandon_if_not_read_(step.last_press_ms, step.confirm_ms(), now_ms);
    return {};
  }

  if (step.restores) {
    // Given up if the presses do nothing
    if (shown.set_temperature == step.before.set_temperature)
      this->restore_temperature_.reset();
  } else if (step.hours() == 0) {
    if (shown.heater_timer.value_or(0) > 0)
      due.failures++;
  } else if (shown.heater_timer == step.hours()) {
    this->timer_due_.reset();
    this->restore_temperature_.reset();
  } else {
    due.failures++;
  }
  this->step_.reset();
  return this->next_step_(now_ms);
}

void HeaterController::switch_off_(OwnOff reason, const char *problem) {
  if (problem != nullptr)
    this->report_(problem);
  this->finish_();
  this->target_ = ClimateCommand{HvacMode::OFF, {}, {}};
  this->own_off_ = reason;
}

// Compares the target with the Display, in the order Power, Mode, Set
// Temperature, and starts on the first that differs
std::optional<Button> HeaterController::start_command_step_(uint32_t now_ms) {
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
    // The window may have closed while this waited to be sent
    if (want_lit && !this->in_window_()) {
      this->refuse_turn_on_();
      this->finish_();
      return {};
    }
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

  if (target.temperature && shown.set_temperature) {
    this->restore_temperature_.reset();
    if (shown.set_temperature != target.temperature)
      return this->start_temperature_step_(*target.temperature, now_ms);
  }
  this->finish_();
  return {};
}

std::optional<Button> HeaterController::start_temperature_step_(int set_temperature, uint32_t now_ms) {
  const int difference = set_temperature - *this->reading_->set_temperature;
  return this->start_(difference > 0 ? Button::UP : Button::DOWN, std::min(std::abs(difference), MAX_BURST), now_ms);
}

std::optional<Button> HeaterController::start_(Button button, int presses, uint32_t now_ms, bool cancels) {
  this->step_ = Step{button, *this->reading_, presses};
  this->step_->cancels = cancels;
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
  if (step.button != Button::TIMER)
    return step.button;
  if (step.cancels)
    return Button::TIMER;
  return step.sent > 1 ? Button::UP : Button::TIMER;
}

// Past the time a press should have shown up, with no reading at all since
void HeaterController::abandon_if_not_read_(uint32_t pressed_ms, uint32_t confirm_ms, uint32_t now_ms) {
  if (now_ms - pressed_ms >= confirm_ms + NOT_READ_MS) {
    this->unread_ = true;
    this->abandon_("Display not read");
  }
}

void HeaterController::abandon_(const char *reason) {
  // With no command, it was only the Heater Timer being set
  if (this->target_)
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
  this->own_off_.reset();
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
  state.hvac_mode =
      this->display_unreadable_ && this->blind_off_done_ ? HvacMode::OFF : hvac_mode_of(shown);
  state.current_temperature = this->shed_sensor_temperature_;
  // The Display Temperature is only what the Display shows now, not what it last showed
  if (!this->display_unreadable_ && shown.lit && shown.display_temperature)
    state.current_temperature = static_cast<float>(*shown.display_temperature);
  if (state.hvac_mode == HvacMode::HEAT)
    state.preset = shown.mode;
  if (state.hvac_mode != HvacMode::FAN_ONLY)
    state.target_temperature = this->last_set_temperature_;
  return state;
}

}  // namespace vornado_heater
}  // namespace esphome
