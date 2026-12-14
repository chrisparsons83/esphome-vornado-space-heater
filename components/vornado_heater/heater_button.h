#pragma once

// The Heater's remote buttons, as the Heater controller asks for them. No
// ESPHome dependency.

namespace esphome {
namespace vornado_heater {

// UP and DOWN are + and −
enum class Button { POWER, MODE, UP, DOWN, TIMER };

}  // namespace vornado_heater
}  // namespace esphome
