#pragma once

// Realigns the Display's regions after the camera has slid (ADR 0001): finds the
// offset at which the edge checks pass and the Display reads validly. No
// ESPHome dependency: it is also built and tested on the host.

#include <functional>
#include <optional>
#include <string>

#include "display_decoder.h"

namespace esphome {
namespace vornado_heater {

// How far a search looks from the current offset, and how far an offset may
// be from zero: the Region offset entities take this range
constexpr int REALIGN_RANGE = 20;

enum class RealignOutcome {
  // The Display isn't lit, or its edges are where the map expects them
  NOT_NEEDED,
  // An offset was found: the Display's edges now line up with it
  FOUND,
  // The Display is lit and misaligned, but no single offset fits
  NOT_FOUND,
};

struct Realignment {
  RealignOutcome outcome{RealignOutcome::NOT_NEEDED};
  // The offset to use from now on: the one found, or the current one otherwise
  RegionOffset offset;
};

// Whether an offset fits: the edges line up with it, and the Display reads
// validly. Empty if it doesn't.
using OffsetFit = std::function<std::optional<DisplayReading>(RegionOffset)>;

// Searches the offsets within REALIGN_RANGE of current, and within the range
// itself, for the ones that fit.
Realignment search_offsets(RegionOffset current, const OffsetFit &fit);

// Looks at one frame. The map is the one at zero offset, and current is the offset
// in use. Searches only when the Display is lit and its edges are out.
Realignment realign(const Frame &frame, const RegionMap &map, RegionOffset current);

// The Last Problem line for a realignment, without its time
std::string realigned_message(RegionOffset offset);

}  // namespace vornado_heater
}  // namespace esphome
