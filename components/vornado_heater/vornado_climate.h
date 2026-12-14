#pragma once

// The climate entity. It only translates between ESPHome's climate calls and
// states and the Heater controller's.

#include "esphome/components/climate/climate.h"
#include "esphome/core/helpers.h"

#include "heater_controller.h"

namespace esphome {
namespace vornado_heater {

class VornadoHeater;

class VornadoClimate : public climate::Climate, public Parented<VornadoHeater> {
 public:
  VornadoClimate();

  climate::ClimateTraits traits() override;
  // Publishes if anything has changed
  void show(const ClimateState &state);

 protected:
  void control(const climate::ClimateCall &call) override;

  std::optional<ClimateState> shown_;
};

}  // namespace vornado_heater
}  // namespace esphome
