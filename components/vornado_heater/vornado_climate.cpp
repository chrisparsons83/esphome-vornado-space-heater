#include "vornado_climate.h"

#include <cmath>

#include "vornado_heater.h"

namespace esphome {
namespace vornado_heater {

// The two heat Modes, offered as presets
static const char *const HIGH_HEAT_PRESET = "High Heat";
static const char *const LOW_HEAT_PRESET = "Low Heat";

VornadoClimate::VornadoClimate() { this->set_supported_custom_presets({HIGH_HEAT_PRESET, LOW_HEAT_PRESET}); }

climate::ClimateTraits VornadoClimate::traits() {
  climate::ClimateTraits traits;
  traits.add_feature_flags(climate::CLIMATE_SUPPORTS_CURRENT_TEMPERATURE);
  traits.set_supported_modes(
      {climate::CLIMATE_MODE_OFF, climate::CLIMATE_MODE_HEAT, climate::CLIMATE_MODE_FAN_ONLY});
  traits.set_temperature_unit(TemperatureUnit::FAHRENHEIT);
  traits.set_visual_min_temperature(HeaterController::MIN_TEMPERATURE);
  traits.set_visual_max_temperature(HeaterController::MAX_TEMPERATURE);
  traits.set_visual_target_temperature_step(1.0f);
  // The Shed Sensor Temperature has decimals
  traits.set_visual_current_temperature_step(0.1f);
  return traits;
}

void VornadoClimate::control(const climate::ClimateCall &call) {
  ClimateCommand command;
  if (const auto mode = call.get_mode()) {
    if (*mode == climate::CLIMATE_MODE_OFF)
      command.hvac_mode = HvacMode::OFF;
    else if (*mode == climate::CLIMATE_MODE_HEAT)
      command.hvac_mode = HvacMode::HEAT;
    else if (*mode == climate::CLIMATE_MODE_FAN_ONLY)
      command.hvac_mode = HvacMode::FAN_ONLY;
  }
  if (call.has_custom_preset())
    command.preset = call.get_custom_preset() == HIGH_HEAT_PRESET ? Mode::HIGH_HEAT : Mode::LOW_HEAT;
  if (const auto temperature = call.get_target_temperature())
    command.temperature = static_cast<int>(std::lround(*temperature));
  // Nothing is published here: the entity only ever shows what the Display does
  this->parent_->control(command);
}

void VornadoClimate::show(const ClimateState &state) {
  if (this->shown_ == state)
    return;
  this->shown_ = state;

  switch (state.hvac_mode) {
    case HvacMode::OFF:
      this->mode = climate::CLIMATE_MODE_OFF;
      break;
    case HvacMode::HEAT:
      this->mode = climate::CLIMATE_MODE_HEAT;
      break;
    case HvacMode::FAN_ONLY:
      this->mode = climate::CLIMATE_MODE_FAN_ONLY;
      break;
  }
  if (state.preset)
    this->set_custom_preset_(*state.preset == Mode::HIGH_HEAT ? HIGH_HEAT_PRESET : LOW_HEAT_PRESET);
  else
    this->clear_custom_preset_();
  // NAN hides them in Home Assistant
  this->target_temperature = state.target_temperature ? static_cast<float>(*state.target_temperature) : NAN;
  this->current_temperature = state.current_temperature.value_or(NAN);
  this->publish_state();
}

}  // namespace vornado_heater
}  // namespace esphome
