#include "display_stabiliser.h"

namespace esphome {
namespace vornado_heater {

DisplayChanges DisplayStabiliser::add_frame(const DisplayReading &reading, uint32_t now_ms) {
  // Unsigned subtraction stays right when the clock wraps
  matched_ =
      reading.readable && previous_reading_ == reading && now_ms - previous_reading_ms_ < UNREADABLE_AFTER_MS;
  previous_reading_ = reading;
  previous_reading_ms_ = now_ms;
  DisplayChanges changes;
  // The backlight is followed from every frame, so a Blind Off can see it go
  // out while the rest of the Display can't be read
  if (reading_ && lit_ != reading.lit) {
    lit_ = reading.lit;
    changes.lit = true;
  }
  if (!matched_)
    return changes;
  matched_ms_ = now_ms;

  // While unreadable the sensors show unknown, so they come back even if unchanged
  const bool was_readable = readable_ == true;
  changes.readable = !was_readable;
  if (!reading_) {
    changes.lit = true;
    lit_ = reading.lit;
  }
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
