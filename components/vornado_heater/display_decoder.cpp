#include "display_decoder.h"

namespace esphome {
namespace vornado_heater {

namespace {

// Segment patterns: bit 0 is segment a, bit 6 is segment g
constexpr uint8_t DIGIT_PATTERNS[10] = {0x3F, 0x06, 0x5B, 0x4F, 0x66, 0x6D, 0x7D, 0x07, 0x7F, 0x6F};
constexpr uint8_t LETTER_F = 0x71;
constexpr uint8_t LETTER_A = 0x77;
constexpr uint8_t BLANK = 0x00;
// The Heater's Set Temperature range, in °F
constexpr int MIN_SET_TEMPERATURE = 60;
constexpr int MAX_SET_TEMPERATURE = 90;
constexpr int MAX_HEATER_TIMER = 12;

bool fits(const Frame &frame, const Region &r) {
  return r.x >= 0 && r.y >= 0 && r.width > 0 && r.height > 0 && r.x + r.width <= frame.width &&
         r.y + r.height <= frame.height;
}

bool all_fit(const Frame &frame, const RegionMap &map) {
  auto all = [&](const auto &regions) {
    for (const Region &region : regions)
      if (!fits(frame, region))
        return false;
    return true;
  };
  return all(map.backlight) && all(map.display_temperature[0]) && all(map.display_temperature[1]) &&
         all(map.set_temperature[0]) && all(map.set_temperature[1]) && all(map.heater_timer_tens) &&
         all(map.heater_timer_ones) && fits(frame, map.high_heat) && fits(frame, map.low_heat) &&
         fits(frame, map.fan_only);
}

int mean_brightness(const Frame &frame, const Region &region) {
  int sum = 0;
  for (int y = region.y; y < region.y + region.height; y++)
    for (int x = region.x; x < region.x + region.width; x++)
      sum += frame.pixels[y * frame.width + x];
  return sum / (region.width * region.height);
}

bool is_lit(const Frame &frame, const RegionMap &map) {
  for (const Region &patch : map.backlight)
    if (mean_brightness(frame, patch) >= patch.threshold)
      return true;
  return false;
}

// Which of the regions are dark (segments and labels are dark on the
// backlight), one bit each. Empty if glare has washed any of them out.
template<size_t N>
std::optional<uint8_t> dark_regions(const Frame &frame, const std::array<Region, N> &regions, uint8_t glare) {
  uint8_t bits = 0;
  for (size_t i = 0; i < N; i++) {
    const int brightness = mean_brightness(frame, regions[i]);
    if (brightness >= glare)
      return std::nullopt;
    if (brightness < regions[i].threshold)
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

// Both temperature fields. A field showing FA is reported in shows_fa.
std::optional<int> read_temperature(const Frame &frame, const std::array<DigitRegions, 2> &field, uint8_t glare,
                                    bool *shows_fa = nullptr) {
  const auto tens_pattern = dark_regions(frame, field[0], glare);
  const auto ones_pattern = dark_regions(frame, field[1], glare);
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
bool read_heater_timer(const Frame &frame, const RegionMap &map, std::optional<int> &hours) {
  const auto tens = dark_regions(frame, map.heater_timer_tens, map.glare);
  const auto ones = dark_regions(frame, map.heater_timer_ones, map.glare);
  // The tens digit is either blank or a 1 (both of its segments)
  if (!tens || !ones || (*tens != 0x0 && *tens != 0x3))
    return false;
  const bool has_ten = *tens != 0x0;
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

// Exactly one Mode label is lit
std::optional<Mode> read_mode(const Frame &frame, const RegionMap &map) {
  const std::array<Region, 3> labels{map.high_heat, map.low_heat, map.fan_only};
  const auto lit = dark_regions(frame, labels, map.glare);
  if (!lit)
    return std::nullopt;
  switch (*lit) {
    case 0x1:
      return Mode::HIGH_HEAT;
    case 0x2:
      return Mode::LOW_HEAT;
    case 0x4:
      return Mode::FAN_ONLY;
    default:
      return std::nullopt;
  }
}

}  // namespace

DisplayReading decode_display(const Frame &frame, const RegionMap &map) {
  DisplayReading reading;
  if (!all_fit(frame, map)) {
    reading.readable = false;
    return reading;
  }
  // A blank Display is a good reading: the Heater is off
  reading.lit = is_lit(frame, map);
  if (!reading.lit)
    return reading;

  reading.display_temperature = read_temperature(frame, map.display_temperature, map.glare);
  if (!reading.display_temperature)
    reading.readable = false;

  bool shows_fa = false;
  const auto set = read_temperature(frame, map.set_temperature, map.glare, &shows_fa);
  if (set && *set >= MIN_SET_TEMPERATURE && *set <= MAX_SET_TEMPERATURE)
    reading.set_temperature = set;
  else if (!shows_fa)
    reading.readable = false;

  reading.mode = read_mode(frame, map);
  // FA is what Fan Only shows in place of a Set Temperature
  if (!reading.mode || shows_fa != (*reading.mode == Mode::FAN_ONLY))
    reading.readable = false;

  if (!read_heater_timer(frame, map, reading.heater_timer))
    reading.readable = false;

  return reading;
}

}  // namespace vornado_heater
}  // namespace esphome
