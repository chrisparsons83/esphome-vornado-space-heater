#include "display_stabiliser.h"

namespace esphome {
namespace vornado_heater {

DisplayChanges DisplayStabiliser::add_frame(const DisplayReading &frame, uint32_t now_ms) {
  // Unsigned subtraction stays right when the clock wraps
  const bool matches = frame.readable && previous_frame_ == frame && now_ms - previous_frame_ms_ < UNREADABLE_AFTER_MS;
  previous_frame_ = frame;
  previous_frame_ms_ = now_ms;
  if (!matches)
    return {};
  matched_ms_ = now_ms;

  DisplayChanges changes;
  changes.readable = readable_ != true;
  changes.lit = !reading_ || reading_->lit != frame.lit;
  changes.display_temperature = !reading_ || reading_->display_temperature != frame.display_temperature;
  changes.heater_timer = !reading_ || reading_->heater_timer != frame.heater_timer;
  readable_ = true;
  reading_ = frame;
  return changes;
}

DisplayChanges DisplayStabiliser::tick(uint32_t now_ms) {
  DisplayChanges changes;
  if (readable_ != false && now_ms - matched_ms_ >= UNREADABLE_AFTER_MS) {
    readable_ = false;
    changes.readable = true;
  }
  return changes;
}

}  // namespace vornado_heater
}  // namespace esphome
