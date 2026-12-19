#include "display_realigner.h"

#include <algorithm>
#include <cstdlib>
#include <vector>

namespace esphome {
namespace vornado_heater {

Realignment search_offsets(RegionOffset current, const OffsetFit &fit) {
  const int x0 = std::max(-REALIGN_RANGE, current.x - REALIGN_RANGE);
  const int x1 = std::min(REALIGN_RANGE, current.x + REALIGN_RANGE);
  const int y0 = std::max(-REALIGN_RANGE, current.y - REALIGN_RANGE);
  const int y1 = std::min(REALIGN_RANGE, current.y + REALIGN_RANGE);
  std::vector<std::pair<RegionOffset, DisplayReading>> fits;
  for (int y = y0; y <= y1; y++)
    for (int x = x0; x <= x1; x++)
      if (auto reading = fit({x, y}))
        fits.push_back({{x, y}, *reading});
  if (fits.empty())
    return {RealignOutcome::NOT_FOUND, current};

  // The fits must be one block, touching at their edges or corners, that all
  // read the same. A block is one place the slide can be; a split or differing
  // block is more than one answer, and the Display stays unreadable.
  for (const auto &[at, reading] : fits)
    if (!(reading == fits.front().second))
      return {RealignOutcome::NOT_FOUND, current};
  std::vector<bool> reached(fits.size(), false);
  std::vector<size_t> pending{0};
  reached[0] = true;
  size_t count = 0;
  while (!pending.empty()) {
    const size_t next = pending.back();
    pending.pop_back();
    count++;
    for (size_t other = 0; other < fits.size(); other++) {
      const bool touching = std::abs(fits[next].first.x - fits[other].first.x) <= 1 &&
                            std::abs(fits[next].first.y - fits[other].first.y) <= 1;
      if (touching && !reached[other]) {
        reached[other] = true;
        pending.push_back(other);
      }
    }
  }
  if (count != fits.size())
    return {RealignOutcome::NOT_FOUND, current};

  // The fit nearest the middle of the block: the middle of the tolerance
  double sum_x = 0, sum_y = 0;
  for (const auto &[at, reading] : fits) {
    sum_x += at.x;
    sum_y += at.y;
  }
  const double mean_x = sum_x / fits.size(), mean_y = sum_y / fits.size();
  RegionOffset best = fits.front().first;
  double best_distance = 1e9;
  for (const auto &[at, reading] : fits) {
    const double distance = (at.x - mean_x) * (at.x - mean_x) + (at.y - mean_y) * (at.y - mean_y);
    if (distance < best_distance) {
      best_distance = distance;
      best = at;
    }
  }
  return {RealignOutcome::FOUND, best};
}

Realignment realign(const Frame &frame, const RegionMap &map, RegionOffset current) {
  const RegionMap at_current = shifted_region_map(map, current);
  if (!decode_display(frame, at_current).lit || edges_aligned(frame, at_current))
    return {RealignOutcome::NOT_NEEDED, current};
  return search_offsets(current, [&](RegionOffset offset) -> std::optional<DisplayReading> {
    const RegionMap moved = shifted_region_map(map, offset);
    if (!edges_aligned(frame, moved))
      return {};
    const DisplayReading reading = decode_display(frame, moved);
    if (!reading.readable || !reading.lit)
      return {};
    return reading;
  });
}

RegionOffset realign_frame(const Frame &frame, const RegionMap &map, RegionOffset current,
                           HeaterController &controller) {
  const Realignment realignment = realign(frame, map, current);
  if (realignment.outcome == RealignOutcome::FOUND)
    controller.note_problem(realigned_message(realignment.offset));
  return realignment.offset;
}

std::string realigned_message(RegionOffset offset) {
  const auto signed_text = [](int value) {
    return std::string(value < 0 ? "\u2212" : "+") + std::to_string(std::abs(value));
  };
  return "Realigned: offset " + signed_text(offset.x) + ", " + signed_text(offset.y);
}

}  // namespace vornado_heater
}  // namespace esphome
