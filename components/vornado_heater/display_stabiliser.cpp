#include "display_stabiliser.h"

namespace esphome {
namespace vornado_heater {

DisplayChanges DisplayStabiliser::add_frame(const DisplayReading &reading, uint32_t now_ms) {
  // Unsigned subtraction stays right when the clock wraps
  const bool matches =
      reading.readable && previous_reading_ == reading && now_ms - previous_reading_ms_ < UNREADABLE_AFTER_MS;
  previous_reading_ = reading;
  previous_reading_ms_ = now_ms;
  if (!matches)
    return {};
  matched_ms_ = now_ms;

  // While unreadable the sensors show unknown, so they come back even if unchanged
  const bool was_readable = readable_ == true;
  DisplayChanges changes;
  changes.readable = !was_readable;
  changes.lit = !reading_ || reading_->lit != reading.lit;
  changes.display_temperature =
      !was_readable || !reading_ || reading_->display_temperature != reading.display_temperature;
  changes.heater_timer = !was_readable || !reading_ || reading_->heater_timer != reading.heater_timer;
  readable_ = true;
  reading_ = reading;
  return changes;
}

DisplayChanges DisplayStabiliser::tick(uint32_t now_ms) {
  DisplayChanges changes;
  if (readable_ != false && now_ms - matched_ms_ >= UNREADABLE_AFTER_MS) {
    readable_ = false;
    changes.readable = true;
    // Their last values can't be trusted any more: they turn unknown
    changes.display_temperature = changes.heater_timer = reading_.has_value();
  }
  return changes;
}

}  // namespace vornado_heater
}  // namespace esphome
