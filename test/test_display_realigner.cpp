#include "doctest.h"

#include "display_realigner.h"
#include <cstdlib>
#include <string>
#include <utility>
#include <vector>

#include "fixture.h"
#include "mount_region_map.h"

using namespace esphome::vornado_heater;

TEST_CASE("A lit Display whose edges are out is found, and the Region offset is the slide") {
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

using Fits = std::vector<std::pair<RegionOffset, DisplayReading>>;

// A square of fits from a corner, all giving one reading
static Fits block(RegionOffset corner, const DisplayReading &reading, int size = 3) {
  Fits fits;
  for (int y = 0; y < size; y++)
    for (int x = 0; x < size; x++)
      fits.push_back({{corner.x + x, corner.y + y}, reading});
  return fits;
}

static Fits together(Fits fits, const Fits &more) {
  fits.insert(fits.end(), more.begin(), more.end());
  return fits;
}

// Region offsets that fit, each with the reading it gives
static OffsetFit fitting(Fits fits) {
  return [fits](RegionOffset offset) -> std::optional<DisplayReading> {
    for (const auto &[at, reading] : fits)
      if (at == offset)
        return reading;
    return {};
  };
}

// Whether a camera slid by (dx, dy) can be read at the Region offset a search left
static bool readable_after(const Realignment &search, int dx, int dy) {
  const Image moved = Image::load("low_heat_68_dim").shifted(dx, dy);
  return decode_display(moved.frame(), shifted_region_map(MOUNT_REGION_MAP, search.offset)).readable;
}

TEST_CASE("Fits that are apart from one another are more than one match, so the Display stays unreadable") {
  const DisplayReading same = reading_showing(71);
  const Realignment found = search_offsets({0, 0}, fitting(together(block({-1, -1}, same), block({8, -1}, same))));
  CHECK(found.outcome == RealignOutcome::NOT_FOUND);
  CHECK(found.offset == RegionOffset{0, 0});
  CHECK_FALSE(readable_after(found, 9, 0));
}

TEST_CASE("Fits that give different readings are more than one match, so the Display stays unreadable") {
  const Realignment found = search_offsets(
      {0, 0}, fitting(together(block({2, -1}, reading_showing(71)), block({5, -1}, reading_showing(72)))));
  CHECK(found.outcome == RealignOutcome::NOT_FOUND);
  CHECK(found.offset == RegionOffset{0, 0});
  CHECK_FALSE(readable_after(found, 5, 0));
}

TEST_CASE("A solid 3x3 block of fits is believed, at its middle") {
  const Realignment found = search_offsets({0, 0}, fitting(block({3, -5}, reading_showing(71))));
  CHECK(found.outcome == RealignOutcome::FOUND);
  CHECK(found.offset == RegionOffset{4, -4});
}

TEST_CASE("Fits with no solid 3x3 block are not believed") {
  const DisplayReading same = reading_showing(71);
  const Fits lone{{{4, 0}, same}};
  const Fits diagonal{{{4, 0}, same}, {{5, 1}, same}, {{6, 2}, same}, {{7, 3}, same}};
  for (const Fits &fits : {lone, diagonal, block({4, 0}, same, 2)})
    CHECK(search_offsets({0, 0}, fitting(fits)).outcome == RealignOutcome::NOT_FOUND);
}

TEST_CASE("A camera that has moved closer and turned is not realigned to a wrong reading") {
  // A single Region offset fits this frame, and reads it wrong
  const Image moved = Image::load("low_heat_68_bright").zoomed(1.02, 1).shifted(0, 4);
  const Realignment found = realign(moved.frame(), MOUNT_REGION_MAP, {0, 0});
  CHECK(found.outcome == RealignOutcome::NOT_FOUND);
  CHECK(found.offset == RegionOffset{0, 0});
}

TEST_CASE("A slide is found to within 1 px, and the Display then reads as it does at rest") {
  // The fit block is centred on the slide, though its middle can fall a pixel
  // off where it is even (the decoder's tolerance covers that)
  for (const char *name : {"low_heat_68_dim", "high_heat_68_timer_12_dim"}) {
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

TEST_CASE("A slide outside the range is not found, and the Region offset stays where it was") {
  const Image image = Image::load("low_heat_68_dim");
  for (auto [dx, dy] : {std::pair{25, 0}, std::pair{0, -25}, std::pair{-30, 4}}) {
    CAPTURE(dx);
    CAPTURE(dy);
    const Realignment found = realign(image.shifted(dx, dy).frame(), MOUNT_REGION_MAP, {0, 0});
    CHECK(found.outcome == RealignOutcome::NOT_FOUND);
    CHECK(found.offset == RegionOffset{0, 0});
    CHECK_FALSE(readable_after(found, dx, dy));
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

TEST_CASE("The search looks within 20 px of the current Region offset, and never beyond 20 px from zero") {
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

// Feeds frames to a realigner, keeping the Region offset as the device does
struct Realigning {
  DisplayRealigner realigner;
  HeaterController controller;
  RegionOffset offset{0, 0};

  RegionOffset see(const Image &image) {
    offset = realigner.add_frame(image.frame(), MOUNT_REGION_MAP, offset, controller);
    return offset;
  }
};

TEST_CASE("Two frames in a row that find the slide give the Region offset to publish, and record it in Last Problem") {
  Realigning device;
  device.controller.set_clock(14 * 60 + 2);
  const Image moved = Image::load("low_heat_68_dim").shifted(3, -3);
  CHECK(device.see(moved) == RegionOffset{0, 0});
  CHECK_FALSE(device.controller.take_problem().has_value());
  CHECK(device.see(moved) == RegionOffset{3, -3});
  CHECK(device.controller.take_problem() == std::optional<std::string>("Realigned: offset +3, \u22123 (14:02)"));
  // It reads at the new Region offset from then on
  CHECK(device.see(moved) == RegionOffset{3, -3});
  CHECK_FALSE(device.controller.take_problem().has_value());
}

TEST_CASE("One bad frame doesn't move the Region offset, even when another follows later") {
  Realigning device;
  const Image image = Image::load("low_heat_68_dim");
  const Image moved = image.shifted(3, -3);
  for (const Image *seen : {&moved, &image, &moved})
    CHECK(device.see(*seen) == RegionOffset{0, 0});
  CHECK_FALSE(device.controller.take_problem().has_value());
}

TEST_CASE("Two frames that find different slides don't move the Region offset") {
  Realigning device;
  const Image image = Image::load("low_heat_68_dim");
  CHECK(device.see(image.shifted(3, -3)) == RegionOffset{0, 0});
  CHECK(device.see(image.shifted(-8, 5)) == RegionOffset{0, 0});
  CHECK(device.see(image.shifted(-8, 5)) == RegionOffset{-8, 5});
}

TEST_CASE("A Region offset changed between two frames is used before the slide is looked for again") {
  Realigning device;
  const Image moved = Image::load("low_heat_68_dim").shifted(3, -3);
  device.see(moved);
  device.offset = {-10, 0};
  CHECK(device.see(moved) == RegionOffset{-10, 0});
  CHECK(device.see(moved) == RegionOffset{3, -3});
}

TEST_CASE("A slide outside the range records nothing") {
  Realigning device;
  const Image moved = Image::load("low_heat_68_dim").shifted(25, 0);
  device.see(moved);
  CHECK(device.see(moved) == RegionOffset{0, 0});
  CHECK_FALSE(device.controller.take_problem().has_value());
}

TEST_CASE("The Last Problem line for a realignment gives the Region offset, with a minus sign") {
  CHECK(realigned_message({6, -3}) == "Realigned: offset +6, \u22123");
  CHECK(realigned_message({0, 0}) == "Realigned: offset +0, +0");
}
