#pragma once

// The Display decoder (ADR 0001). No ESPHome dependency: it is also built and
// tested on the host.

#include <algorithm>
#include <array>
#include <cstdint>
#include <optional>

namespace esphome {
namespace vornado_heater {

// An 8-bit grayscale crop of the LCD, row by row. The pixels are borrowed.
struct Frame {
  const uint8_t *pixels;
  int width;
  int height;
};

// A rectangle of the frame, judged by its mean brightness against a threshold
struct Region {
  int x;
  int y;
  int width;
  int height;
  uint8_t threshold;
};

// Segments a, b, c, d, e, f, g: clockwise from the top, then the middle
using DigitRegions = std::array<Region, 7>;

// Where everything sits on the Display. Plain data, tuned to the camera mount.
struct RegionMap {
  // Patches of blank background, spread out. The Display is lit if any is at or
  // above its threshold, so a knocked camera that puts a digit over one of them
  // doesn't read a running Heater as off.
  std::array<Region, 3> backlight;
  // A blank Display leaves every patch below this. A patch at or above it, but
  // below its own threshold, is too dim to call lit and too bright to call off.
  uint8_t blank_ceiling;
  // Thin strokes of the printing that is there whenever the Display is lit, one
  // upright and one level. Any of them not dark means the camera has moved.
  std::array<Region, 2> alignment;
  // A region this bright is washed out by glare and can't be trusted
  uint8_t glare;
  // Each pair is tens, ones
  std::array<DigitRegions, 2> display_temperature;
  std::array<DigitRegions, 2> set_temperature;
  // The Heater Timer's tens digit only has segments b and c (it shows 1 or nothing)
  std::array<Region, 2> heater_timer_tens;
  DigitRegions heater_timer_ones;
  // Mode labels, lit when below their threshold
  Region high_heat;
  Region low_heat;
  Region fan_only;

  // Whether every region above passes the test
  template<typename Test> bool all_regions(Test test) const {
    auto all = [&](const auto &regions) { return std::all_of(regions.begin(), regions.end(), test); };
    return all(backlight) && all(alignment) && all(display_temperature[0]) && all(display_temperature[1]) &&
           all(set_temperature[0]) && all(set_temperature[1]) && all(heater_timer_tens) && all(heater_timer_ones) &&
           test(high_heat) && test(low_heat) && test(fan_only);
  }
};

enum class Mode { HIGH_HEAT, LOW_HEAT, FAN_ONLY };

// What one frame shows. A value is empty when the Display isn't showing it or
// it couldn't be read; readable tells the two apart.
struct DisplayReading {
  bool lit{false};
  std::optional<int> display_temperature;
  // Empty in Fan Only, where the Display shows FA
  std::optional<int> set_temperature;
  std::optional<Mode> mode;
  // 0 while the Heater shows 0, as it does when the timer is being set
  std::optional<int> heater_timer;
  // False when any region gives an invalid pattern. Check it before lit: a
  // backlight that is neither clearly on nor off leaves lit false too.
  bool readable{true};

  bool operator==(const DisplayReading &other) const {
    return lit == other.lit && display_temperature == other.display_temperature &&
           set_temperature == other.set_temperature && mode == other.mode && heater_timer == other.heater_timer &&
           readable == other.readable;
  }
};

DisplayReading decode_display(const Frame &frame, const RegionMap &map);

}  // namespace vornado_heater
}  // namespace esphome
