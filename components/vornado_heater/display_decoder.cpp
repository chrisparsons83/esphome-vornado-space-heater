#include "display_decoder.h"

namespace esphome {
namespace vornado_heater {

namespace {

// Segment patterns: bit 0 is segment a, bit 6 is segment g
constexpr uint8_t DIGIT_PATTERNS[10] = {0x3F, 0x06, 0x5B, 0x4F, 0x66, 0x6D, 0x7D, 0x07, 0x7F, 0x6F};
constexpr uint8_t LETTER_F = 0x71;
constexpr uint8_t LETTER_A = 0x77;
constexpr uint8_t BLANK = 0x00;
// The timer's tens digit is a 1: both of its two segments
constexpr uint8_t TIMER_ONE = 0x3;
// The Heater's Set Temperature range, in °F
constexpr int MIN_SET_TEMPERATURE = 60;
constexpr int MAX_SET_TEMPERATURE = 90;
constexpr int MAX_HEATER_TIMER = 12;

bool fits(const Frame &frame, const Region &r) {
  return r.x >= 0 && r.y >= 0 && r.width > 0 && r.height > 0 && r.x + r.width <= frame.width &&
         r.y + r.height <= frame.height;
}

int mean_brightness(const Frame &frame, const Region &region) {
  int sum = 0;
  for (int y = region.y; y < region.y + region.height; y++)
    for (int x = region.x; x < region.x + region.width; x++)
      sum += frame.pixels[y * frame.width + x];
  return sum / (region.width * region.height);
}

enum class Backlight { LIT, BLANK, UNCLEAR };

// What a segment or label's threshold is a percentage of
int backlight_level(const Frame &frame, const RegionMap &map) {
  int sum = 0;
  for (const Region &patch : map.backlight)
    sum += mean_brightness(frame, patch);
  return sum / static_cast<int>(map.backlight.size());
}

Backlight read_backlight(const Frame &frame, const RegionMap &map) {
  Backlight backlight = Backlight::BLANK;
  for (const Region &patch : map.backlight) {
    const int brightness = mean_brightness(frame, patch);
    if (brightness >= patch.threshold)
      return Backlight::LIT;
    if (brightness >= map.blank_ceiling)
      backlight = Backlight::UNCLEAR;
  }
  return backlight;
}

// What a frame's segments and labels are judged by
struct Lighting {
  // The backlight level, that thresholds are a percentage of
  int level;
  uint8_t glare;
};

// Which of the regions are dark (segments and labels are dark on the
// backlight), one bit each. Empty if glare has washed any of them out.
template<size_t N>
std::optional<uint8_t> dark_regions(const Frame &frame, const std::array<Region, N> &regions, const Lighting &lighting) {
  uint8_t bits = 0;
  for (size_t i = 0; i < N; i++) {
    const int brightness = mean_brightness(frame, regions[i]);
    if (brightness >= lighting.glare)
      return std::nullopt;
    if (brightness * 100 < regions[i].threshold * lighting.level)
      bits |= 1 << i;
  }
  return bits;
}

std::optional<int> digit_value(uint8_t pattern) {
  for (int value = 0; value < 10; value++)
    if (DIGIT_PATTERNS[value] == pattern)
      return value;
  return std::nullopt;
}

// Whether the LCD's edges are where the map expects them: the bezel dark
// beside them, and the backlight lit inside the left one
bool is_aligned(const Frame &frame, const RegionMap &map, const Lighting &lighting) {
  constexpr uint8_t ALL_DARK = (1 << std::tuple_size<decltype(map.alignment)>::value) - 1;
  const auto bezel = dark_regions(frame, map.alignment, lighting);
  const auto inside = dark_regions(frame, std::array<Region, 1>{map.left_edge}, lighting);
  const bool inside_lit = inside && *inside == 0;
  return bezel && *bezel == ALL_DARK && inside_lit;
}

// Both temperature fields. A field showing FA is reported in shows_fa.
std::optional<int> read_temperature(const Frame &frame, const std::array<DigitRegions, 2> &field,
                                    const Lighting &lighting, bool *shows_fa = nullptr) {
  const auto tens_pattern = dark_regions(frame, field[0], lighting);
  const auto ones_pattern = dark_regions(frame, field[1], lighting);
  if (!tens_pattern || !ones_pattern)
    return std::nullopt;
  if (shows_fa != nullptr)
    *shows_fa = *tens_pattern == LETTER_F && *ones_pattern == LETTER_A;
  const auto tens = digit_value(*tens_pattern);
  const auto ones = digit_value(*ones_pattern);
  if (!tens || !ones)
    return std::nullopt;
  return *tens * 10 + *ones;
}

// Returns false if the timer digits make no sense. hours stays empty when the
// Display shows no timer.
bool read_heater_timer(const Frame &frame, const RegionMap &map, const Lighting &lighting,
                       std::optional<int> &hours) {
  const auto tens = dark_regions(frame, map.heater_timer_tens, lighting);
  const auto ones = dark_regions(frame, map.heater_timer_ones, lighting);
  if (!tens || !ones || (*tens != BLANK && *tens != TIMER_ONE))
    return false;
  const bool has_ten = *tens == TIMER_ONE;
  if (*ones == BLANK)
    return !has_ten;
  const auto digit = digit_value(*ones);
  if (!digit)
    return false;
  const int value = (has_ten ? 10 : 0) + *digit;
  if (value > MAX_HEATER_TIMER)
    return false;
  hours = value;
  return true;
}

// The Mode labels, in the order of MODES
std::array<Region, 3> mode_labels(const RegionMap &map) { return {map.high_heat, map.low_heat, map.fan_only}; }
constexpr std::array<Mode, 3> MODES{Mode::HIGH_HEAT, Mode::LOW_HEAT, Mode::FAN_ONLY};

// Exactly one Mode label is lit
std::optional<Mode> read_mode(const Frame &frame, const RegionMap &map, const Lighting &lighting) {
  const auto labels = mode_labels(map);
  const auto lit = dark_regions(frame, labels, lighting);
  if (!lit)
    return std::nullopt;
  for (size_t i = 0; i < labels.size(); i++)
    if (*lit == 1 << i)
      return MODES[i];
  return std::nullopt;
}

// The Countdown after an Off: one digit where the Display Temperature's ones
// are, and every other region unlit
bool is_counting_down(const Frame &frame, const RegionMap &map, const Lighting &lighting) {
  const auto blank = [&](const auto &regions) {
    const auto dark = dark_regions(frame, regions, lighting);
    return dark && *dark == BLANK;
  };
  const auto ones = dark_regions(frame, map.display_temperature[1], lighting);
  return ones && digit_value(*ones) && blank(map.display_temperature[0]) && blank(map.set_temperature[0]) &&
         blank(map.set_temperature[1]) && blank(map.heater_timer_tens) && blank(map.heater_timer_ones) &&
         blank(mode_labels(map));
}

}  // namespace

bool edges_aligned(const Frame &frame, const RegionMap &map) {
  if (!std::all_of(map.alignment.begin(), map.alignment.end(), [&](const Region &r) { return fits(frame, r); }) ||
      !fits(frame, map.left_edge))
    return false;
  const Lighting lighting{backlight_level(frame, map), map.glare};
  return is_aligned(frame, map, lighting);
}

RegionMap shifted_region_map(const RegionMap &map, RegionOffset offset) {
  RegionMap moved = map;
  const auto move = [&](Region &region) {
    region.x += offset.x;
    region.y += offset.y;
  };
  const auto move_all = [&](auto &regions) {
    for (auto &region : regions)
      move(region);
  };
  move_all(moved.backlight);
  move_all(moved.alignment);
  move(moved.left_edge);
  for (auto &field : moved.display_temperature)
    move_all(field);
  for (auto &field : moved.set_temperature)
    move_all(field);
  move_all(moved.heater_timer_tens);
  move_all(moved.heater_timer_ones);
  move(moved.high_heat);
  move(moved.low_heat);
  move(moved.fan_only);
  return moved;
}

DisplayReading decode_display(const Frame &frame, const RegionMap &map) {
  DisplayReading reading;
  if (!map.all_regions([&](const Region &region) { return fits(frame, region); })) {
    reading.readable = false;
    return reading;
  }
  // A blank Display is a good reading: the Heater is off
  const Backlight backlight = read_backlight(frame, map);
  reading.lit = backlight == Backlight::LIT;
  if (!reading.lit) {
    reading.readable = backlight == Backlight::BLANK;
    return reading;
  }
  const Lighting lighting{backlight_level(frame, map), map.glare};
  // Regions that have slid off their segments can spell a different digit
  if (!is_aligned(frame, map, lighting)) {
    reading.readable = false;
    return reading;
  }

  if (is_counting_down(frame, map, lighting)) {
    reading.counting_down = true;
    return reading;
  }

  reading.display_temperature = read_temperature(frame, map.display_temperature, lighting);
  if (!reading.display_temperature)
    reading.readable = false;

  bool shows_fa = false;
  const auto set_temperature = read_temperature(frame, map.set_temperature, lighting, &shows_fa);
  if (set_temperature && *set_temperature >= MIN_SET_TEMPERATURE && *set_temperature <= MAX_SET_TEMPERATURE)
    reading.set_temperature = set_temperature;
  else if (!shows_fa)
    reading.readable = false;

  reading.mode = read_mode(frame, map, lighting);
  // FA is what Fan Only shows in place of a Set Temperature
  if (!reading.mode || shows_fa != (*reading.mode == Mode::FAN_ONLY))
    reading.readable = false;

  if (!read_heater_timer(frame, map, lighting, reading.heater_timer))
    reading.readable = false;

  return reading;
}

}  // namespace vornado_heater
}  // namespace esphome
