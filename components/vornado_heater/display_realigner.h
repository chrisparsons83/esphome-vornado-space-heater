#pragma once

// Realigns the Display's regions after the camera has slid (ADR 0001): finds the
// Region offset at which the edge checks pass and the Display reads validly. No
// ESPHome dependency: it is also built and tested on the host.

#include <functional>
#include <optional>
#include <string>

#include "display_decoder.h"
#include "heater_controller.h"

namespace esphome {
namespace vornado_heater {

// The smallest block of fitting Region offsets, each way, that is believed
constexpr int REALIGN_MIN_BLOCK = 3;

// How far a search looks from the current Region offset, and how far a Region
// offset may be from zero: the Region offset entities take this range.
// heater-cam.yaml gives their limits: keep the two in step.
constexpr int REALIGN_RANGE = 20;

enum class RealignOutcome {
  // The Display isn't lit, or its edges are where the map expects them
  NOT_NEEDED,
  // A Region offset was found: the Display's edges now line up with it
  FOUND,
  // The Display is lit and misaligned, but no single Region offset fits
  NOT_FOUND,
};

struct Realignment {
  RealignOutcome outcome{RealignOutcome::NOT_NEEDED};
  // The Region offset to use from now on: the one found, or the current one otherwise
  RegionOffset offset;
};

// Whether a Region offset fits: the edges line up with it, and the Display reads
// validly. Empty if it doesn't.
using OffsetFit = std::function<std::optional<DisplayReading>(RegionOffset)>;

// Searches the Region offsets within REALIGN_RANGE of current, and within the
// range itself, for the ones that fit. They must include a solid block of
// REALIGN_MIN_BLOCK each way: a slide fits over a square of them, while a camera
// that has tilted or moved closer can fit at a stray one and read wrong.
Realignment search_offsets(RegionOffset current, const OffsetFit &fit);

// Looks at one frame. The map is the one at a zero Region offset, and
// current is the Region offset in use. Searches only when the Display is lit and its edges are out.
Realignment realign(const Frame &frame, const RegionMap &map, RegionOffset current);

// Realigns the Display frame by frame on the device. It takes two frames in a
// row finding the same Region offset (within 1 px), so one bad frame, such as a
// reflection over an edge strip, doesn't move the stored one.
class DisplayRealigner {
 public:
  // Returns the Region offset to read this frame with. When that differs from
  // current, the realignment has been noted in the controller's Last Problem,
  // and the caller publishes it.
  RegionOffset add_frame(const Frame &frame, const RegionMap &map, RegionOffset current, HeaterController &controller);

 private:
  // What the last frame found, waiting for this one to agree
  struct Candidate {
    RegionOffset from;
    RegionOffset to;
  };
  std::optional<Candidate> candidate_;
};

// The Last Problem line for a realignment, without its time
std::string realigned_message(RegionOffset offset);

}  // namespace vornado_heater
}  // namespace esphome
