#include "display_realigner.h"

#include <algorithm>
#include <cstdlib>
#include <vector>

namespace esphome {
namespace vornado_heater {

namespace {

struct Fit {
  RegionOffset at;
  DisplayReading reading;
};

bool within_1px(RegionOffset a, RegionOffset b) { return std::abs(a.x - b.x) <= 1 && std::abs(a.y - b.y) <= 1; }

// Whether every fit can be reached from the first, stepping between neighbours
bool is_one_block(const std::vector<Fit> &fits) {
  std::vector<bool> reached(fits.size(), false);
  std::vector<size_t> pending{0};
  reached[0] = true;
  size_t count = 0;
  while (!pending.empty()) {
    const size_t next = pending.back();
    pending.pop_back();
    count++;
    for (size_t other = 0; other < fits.size(); other++) {
      if (!reached[other] && within_1px(fits[next].at, fits[other].at)) {
        reached[other] = true;
        pending.push_back(other);
      }
    }
  }
  return count == fits.size();
}

// Whether the fits fill a square of REALIGN_MIN_BLOCK each way somewhere
bool has_solid_block(const std::vector<Fit> &fits) {
  const auto fits_at = [&](RegionOffset offset) {
    return std::any_of(fits.begin(), fits.end(), [&](const Fit &fit) { return fit.at == offset; });
  };
  return std::any_of(fits.begin(), fits.end(), [&](const Fit &corner) {
    for (int dy = 0; dy < REALIGN_MIN_BLOCK; dy++)
      for (int dx = 0; dx < REALIGN_MIN_BLOCK; dx++)
        if (!fits_at({corner.at.x + dx, corner.at.y + dy}))
          return false;
    return true;
  });
}

// The fit nearest the middle of the block: the middle of the tolerance
RegionOffset middle_of(const std::vector<Fit> &fits) {
  double sum_x = 0, sum_y = 0;
  for (const Fit &fit : fits) {
    sum_x += fit.at.x;
    sum_y += fit.at.y;
  }
  const double mean_x = sum_x / fits.size(), mean_y = sum_y / fits.size();
  const auto distance = [&](const Fit &fit) {
    return (fit.at.x - mean_x) * (fit.at.x - mean_x) + (fit.at.y - mean_y) * (fit.at.y - mean_y);
  };
  return std::min_element(fits.begin(), fits.end(), [&](const Fit &a, const Fit &b) { return distance(a) < distance(b); })
      ->at;
}

}  // namespace

Realignment search_offsets(RegionOffset current, const OffsetFit &fit) {
  const int x0 = std::max(-REALIGN_RANGE, current.x - REALIGN_RANGE);
  const int x1 = std::min(REALIGN_RANGE, current.x + REALIGN_RANGE);
  const int y0 = std::max(-REALIGN_RANGE, current.y - REALIGN_RANGE);
  const int y1 = std::min(REALIGN_RANGE, current.y + REALIGN_RANGE);
  std::vector<Fit> fits;
  for (int y = y0; y <= y1; y++)
    for (int x = x0; x <= x1; x++)
      if (auto reading = fit({x, y}))
        fits.push_back({{x, y}, *reading});

  // The fits must be one block, touching at their edges or corners, that all
  // read the same. A block is one place the slide can be; a split or differing
  // block is more than one answer, and the Display stays unreadable.
  const bool agree = std::all_of(fits.begin(), fits.end(),
                                 [&](const Fit &other) { return other.reading == fits.front().reading; });
  if (!has_solid_block(fits) || !agree || !is_one_block(fits))
    return {RealignOutcome::NOT_FOUND, current};
  return {RealignOutcome::FOUND, middle_of(fits)};
}

Realignment realign(const Frame &frame, const RegionMap &map, RegionOffset current) {
  const RegionMap at_current = shifted_region_map(map, current);
  // Edges first: cheap, and where the map expects them on nearly every frame
  if (edges_aligned(frame, at_current) || !decode_display(frame, at_current).lit)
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

RegionOffset DisplayRealigner::add_frame(const Frame &frame, const RegionMap &map, RegionOffset current,
                                         HeaterController &controller) {
  const Realignment found = realign(frame, map, current);
  if (found.outcome != RealignOutcome::FOUND) {
    this->candidate_.reset();
    return current;
  }
  // A Region offset changed since the last frame starts again
  const bool confirmed =
      this->candidate_ && this->candidate_->from == current && within_1px(this->candidate_->to, found.offset);
  if (!confirmed) {
    this->candidate_ = Candidate{current, found.offset};
    return current;
  }
  this->candidate_.reset();
  controller.note_problem(realigned_message(found.offset));
  return found.offset;
}

std::string realigned_message(RegionOffset offset) {
  const auto signed_text = [](int value) {
    return std::string(value < 0 ? "\u2212" : "+") + std::to_string(std::abs(value));
  };
  return "Realigned: offset " + signed_text(offset.x) + ", " + signed_text(offset.y);
}

}  // namespace vornado_heater
}  // namespace esphome
