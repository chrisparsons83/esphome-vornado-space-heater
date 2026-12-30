#pragma once

// The Display decoder (ADR 0001). No ESPHome dependency: it is also built and
// tested on the host.

#include <algorithm>
#include <array>
#include <cstdint>
#include <optional>

namespace esphome {
namespace vornado_heater {

// An 8-bit grayscale camera frame, row by row. The pixels are borrowed.
struct Frame {
  const uint8_t *pixels;
  int width;
  int height;
};

// A rectangle of the frame, judged by its mean brightness against a threshold.
// For a backlight patch the threshold is a brightness. For everything else it is
// a percentage of the backlight level (the mean of the backlight patches),
// because the Heater dims its backlight to about half 20 s after the last press.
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
  // Strips of the dark bezel just outside the LCD's left, top and bottom edges,
  // dark below their threshold. One that isn't means the camera has moved
  // towards it, far enough for a segment to slide off its region.
  std::array<Region, 3> alignment;
  // A strip of backlight just inside the LCD's left edge, lit at or above its
  // threshold, for a camera moved the other way (the right edge has no region of
  // its own)
  Region left_edge;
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

  // Calls visit on every region above, of a const map or not. The one list of
  // them: a region added above goes here too.
  template<typename Map, typename Visit> static void for_each_region(Map &map, Visit visit) {
    const auto visit_all = [&](auto &regions) {
      for (auto &region : regions)
        visit(region);
    };
    visit_all(map.backlight);
    visit_all(map.alignment);
    visit(map.left_edge);
    for (auto &field : map.display_temperature)
      visit_all(field);
    for (auto &field : map.set_temperature)
      visit_all(field);
    visit_all(map.heater_timer_tens);
    visit_all(map.heater_timer_ones);
    visit(map.high_heat);
    visit(map.low_heat);
    visit(map.fan_only);
  }

  // Whether every region above passes the test
  template<typename Test> bool all_regions(Test test) const {
    bool all = true;
    for_each_region(*this, [&](const Region &region) { all = all && test(region); });
    return all;
  }
};

// A whole-pixel move of every region, for a camera that has slid (ADR 0001)
struct RegionOffset {
  int x{0};
  int y{0};

  bool operator==(const RegionOffset &other) const { return x == other.x && y == other.y; }
};

// The map with every region moved by the Region offset: backlight patches, alignment
// marks, digit segments and Mode labels alike
RegionMap shifted_region_map(const RegionMap &map, RegionOffset offset);

// Whether the LCD's edges are where the map expects them: the bezel dark beside
// them, and the backlight lit inside the left one. Meaningful for a lit Display;
// false if any edge region is outside the frame.
bool edges_aligned(const Frame &frame, const RegionMap &map);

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
  // Lit only by the Countdown after an Off: a single digit, and nothing else
  bool counting_down{false};
  // False when any region gives an invalid pattern. Check it before lit: a
  // backlight that is neither clearly on nor off leaves lit false too.
  bool readable{true};

  bool operator==(const DisplayReading &other) const {
    return lit == other.lit && display_temperature == other.display_temperature &&
           set_temperature == other.set_temperature && mode == other.mode && heater_timer == other.heater_timer &&
           counting_down == other.counting_down && readable == other.readable;
  }
};

DisplayReading decode_display(const Frame &frame, const RegionMap &map);

}  // namespace vornado_heater
}  // namespace esphome
