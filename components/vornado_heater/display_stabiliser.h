#pragma once

// The Display stabiliser: turns the decoder's frame-by-frame readings into the
// values to publish. No ESPHome dependency: it is also built and tested on the
// host.

#include <cstdint>
#include <optional>

#include "display_decoder.h"

namespace esphome {
namespace vornado_heater {

// The published values that have just changed
struct DisplayChanges {
  bool readable{false};
  bool lit{false};
  bool display_temperature{false};
  bool heater_timer{false};

  bool any() const { return readable || lit || display_temperature || heater_timer; }
};

class DisplayStabiliser {
 public:
  // How long without 2 matching frames before the Display counts as unreadable
  static constexpr uint32_t UNREADABLE_AFTER_MS = 10000;
  // How long the backlight counts as known after 2 matching frames of it: shorter,
  // as a Blind Off presses Power on it
  static constexpr uint32_t LIT_CURRENT_FOR_MS = 5000;

  // Takes the decoder's reading of one frame. Times are milliseconds since boot
  // and may wrap.
  DisplayChanges add_frame(const DisplayReading &reading, uint32_t now_ms);

  // Call often: the Display turns unreadable with time, even if frames stop
  DisplayChanges tick(uint32_t now_ms);

  // Whether the last frame added agreed with the one before, so reading() was
  // confirmed just now, changed or not
  bool matched() const { return matched_; }

  // Whether the Display can be read. Empty until that is known either way.
  std::optional<bool> readable() const { return readable_; }

  // The last reading that 2 frames in a row agreed on. Empty until there is one.
  // Kept while the Display is unreadable, though Display Temperature and Heater
  // Timer are published as unknown then.
  const std::optional<DisplayReading> &reading() const { return reading_; }

  // Whether the backlight is lit, as 2 frames in a row last agreed, even while the
  // rest of the Display can't be read. Empty until they have.
  std::optional<bool> lit() const { return lit_; }

  // lit(), but empty once no 2 frames have agreed for LIT_CURRENT_FOR_MS
  std::optional<bool> current_lit() const { return lit_current_ ? lit_ : std::nullopt; }

 private:
  std::optional<bool> readable_;
  std::optional<DisplayReading> reading_;
  std::optional<bool> lit_;
  uint32_t lit_ms_{0};
  bool lit_current_{false};
  std::optional<DisplayReading> previous_reading_;
  uint32_t previous_reading_ms_{0};
  bool matched_{false};
  // Boot, until 2 frames have matched
  uint32_t matched_ms_{0};
};

}  // namespace vornado_heater
}  // namespace esphome
