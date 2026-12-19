#include "display_stabiliser.h"

namespace esphome {
namespace vornado_heater {

// An unreadable frame that isn't lit may be neither lit nor blank
static bool tells_backlight(const DisplayReading &reading) { return reading.lit || reading.readable; }

DisplayChanges DisplayStabiliser::add_frame(const DisplayReading &reading, uint32_t now_ms) {
  // Unsigned subtraction stays right when the clock wraps
  const bool recent = now_ms - previous_reading_ms_ < UNREADABLE_AFTER_MS;
  matched_ = reading.readable && previous_reading_ == reading && recent;
  // The backlight is confirmed by itself, so a Blind Off can see it go out while
  // the rest of the Display can't be read
  const bool backlight_matched = recent && previous_reading_ && tells_backlight(reading) &&
                                 tells_backlight(*previous_reading_) && previous_reading_->lit == reading.lit;
  previous_reading_ = reading;
  previous_reading_ms_ = now_ms;
  DisplayChanges changes;
  if (backlight_matched) {
    lit_ms_ = now_ms;
    lit_current_ = true;
    if (lit_ != reading.lit) {
      lit_ = reading.lit;
      changes.lit = true;
    }
  }
  if (!matched_)
    return changes;
  matched_ms_ = now_ms;

  // While unreadable the sensors show unknown, so they come back even if unchanged
  const bool was_readable = readable_ == true;
  changes.readable = !was_readable;
  changes.display_temperature =
      !was_readable || !reading_ || reading_->display_temperature != reading.display_temperature;
  changes.heater_timer = !was_readable || !reading_ || reading_->heater_timer != reading.heater_timer;
  readable_ = true;
  reading_ = reading;
  return changes;
}

DisplayChanges DisplayStabiliser::tick(uint32_t now_ms) {
  DisplayChanges changes;
  if (now_ms - lit_ms_ >= LIT_CURRENT_FOR_MS)
    lit_current_ = false;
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
