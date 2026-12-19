#include "doctest.h"

#include "display_realigner.h"
#include <cstdlib>
#include <string>
#include <utility>
#include <vector>

#include "fixture.h"
#include "mount_region_map.h"

using namespace esphome::vornado_heater;

TEST_CASE("A lit Display whose edges are out is found, and the offset is the slide") {
  const Image image = Image::load("low_heat_68_dim");
  const Realignment found = realign(image.shifted(3, -3).frame(), MOUNT_REGION_MAP, {0, 0});
  CHECK(found.outcome == RealignOutcome::FOUND);
  CHECK(found.offset == RegionOffset{3, -3});
}

// A reading that differs from another by its Display Temperature
static DisplayReading reading_showing(int temperature) {
  DisplayReading reading;
  reading.lit = true;
  reading.display_temperature = temperature;
  return reading;
}

// Offsets that fit, each with the reading it gives
static OffsetFit fitting(std::vector<std::pair<RegionOffset, DisplayReading>> fits) {
  return [fits](RegionOffset offset) -> std::optional<DisplayReading> {
    for (const auto &[at, reading] : fits)
      if (at == offset)
        return reading;
    return {};
  };
}

TEST_CASE("Fits that are apart from one another are more than one match, so the Display stays unreadable") {
  const DisplayReading same = reading_showing(71);
  const Realignment found = search_offsets({0, 0}, fitting({{{0, 0}, same}, {{9, 0}, same}}));
  CHECK(found.outcome == RealignOutcome::NOT_FOUND);
  CHECK(found.offset == RegionOffset{0, 0});
}

TEST_CASE("Fits that give different readings are more than one match, so the Display stays unreadable") {
  const Realignment found = search_offsets({0, 0}, fitting({{{4, 0}, reading_showing(71)},
                                                             {{5, 0}, reading_showing(72)}}));
  CHECK(found.outcome == RealignOutcome::NOT_FOUND);
  CHECK(found.offset == RegionOffset{0, 0});
}

TEST_CASE("A slide is found to within 1 px, and the Display then reads as it does at rest") {
  // The fit block is centred on the slide, though its middle can fall a pixel
  // off where it is even (the decoder's tolerance covers that)
  for (const char *name : {"low_heat_68_dim", "high_heat_69_timer_12_dim"}) {
    CAPTURE(std::string(name));
    const Image image = Image::load(name);
    const DisplayReading at_rest = decode_display(image.frame(), MOUNT_REGION_MAP);
    for (int dy : {-7, -4, -3, 0, 3, 5, 8})
      for (int dx : {-8, -3, 0, 3, 6}) {
        if (std::abs(dx) < 3 && std::abs(dy) < 3)
          continue;
        CAPTURE(dx);
        CAPTURE(dy);
        const Image moved = image.shifted(dx, dy);
        const Realignment found = realign(moved.frame(), MOUNT_REGION_MAP, {0, 0});
        REQUIRE(found.outcome == RealignOutcome::FOUND);
        CHECK(std::abs(found.offset.x - dx) <= 1);
        CHECK(std::abs(found.offset.y - dy) <= 1);
        const RegionMap moved_map = shifted_region_map(MOUNT_REGION_MAP, found.offset);
        CHECK(decode_display(moved.frame(), moved_map) == at_rest);
      }
  }
}

TEST_CASE("A slide outside the range is not found, and the offset stays where it was") {
  const Image image = Image::load("low_heat_68_dim");
  for (auto [dx, dy] : {std::pair{25, 0}, std::pair{0, -25}, std::pair{-30, 4}}) {
    CAPTURE(dx);
    CAPTURE(dy);
    const Realignment found = realign(image.shifted(dx, dy).frame(), MOUNT_REGION_MAP, {0, 0});
    CHECK(found.outcome == RealignOutcome::NOT_FOUND);
    CHECK(found.offset == RegionOffset{0, 0});
  }
}

TEST_CASE("A Display that is not lit is never searched") {
  const Image off = Image::load("off");
  for (auto [dx, dy] : {std::pair{0, 0}, std::pair{5, 0}, std::pair{-4, 6}}) {
    CAPTURE(dx);
    CAPTURE(dy);
    const Realignment checked = realign(off.shifted(dx, dy).frame(), MOUNT_REGION_MAP, {1, -2});
    CHECK(checked.outcome == RealignOutcome::NOT_NEEDED);
    CHECK(checked.offset == RegionOffset{1, -2});
  }
}

TEST_CASE("A lit Display whose edges are where the map expects is not searched") {
  const Realignment checked = realign(Image::load("low_heat_68_dim").frame(), MOUNT_REGION_MAP, {0, 0});
  CHECK(checked.outcome == RealignOutcome::NOT_NEEDED);
  CHECK(checked.offset == RegionOffset{0, 0});
}

TEST_CASE("The search looks within 20 px of the current offset, and never beyond 20 px from zero") {
  std::vector<RegionOffset> tried;
  const Realignment none = search_offsets({15, -18}, [&](RegionOffset offset) -> std::optional<DisplayReading> {
    tried.push_back(offset);
    return {};
  });
  CHECK(none.outcome == RealignOutcome::NOT_FOUND);
  CHECK(tried.size() == 26u * 23u);  // x from -5 to 20, y from -20 to 2
  for (const RegionOffset &offset : tried) {
    CHECK(offset.x >= -5);
    CHECK(offset.x <= 20);
    CHECK(offset.y >= -20);
    CHECK(offset.y <= 2);
  }
}

TEST_CASE("The Last Problem line for a realignment gives the offset, with a minus sign") {
  CHECK(realigned_message({6, -3}) == "Realigned: offset +6, \u22123");
  CHECK(realigned_message({0, 0}) == "Realigned: offset +0, +0");
}
