#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest.h"

#include "display_decoder.h"
#include "fixture.h"
#include "mount_region_map.h"

using namespace esphome::vornado_heater;

static DisplayReading decode(const Image &image) { return decode_display(image.frame(), MOUNT_REGION_MAP); }

// What each mount snapshot shows. "bright" is within 20 s of a press, "dim" after
// the Heater has dimmed its backlight to about half.
struct Fixture {
  const char *name;
  int display_temperature;
  std::optional<int> set_temperature;  // empty in Fan Only, which shows FA
  Mode mode;
  std::optional<int> heater_timer;
};

static const Fixture LIT_FIXTURES[] = {
    {"low_heat_68_bright", 63, 68, Mode::LOW_HEAT, {}},
    {"low_heat_68_dim", 65, 68, Mode::LOW_HEAT, {}},
    {"high_heat_68_bright", 65, 68, Mode::HIGH_HEAT, {}},
    {"high_heat_68_dim", 65, 68, Mode::HIGH_HEAT, {}},
    {"fan_only_bright", 65, {}, Mode::FAN_ONLY, {}},
    {"fan_only_dim", 66, {}, Mode::FAN_ONLY, {}},
    {"low_heat_72_bright", 65, 72, Mode::LOW_HEAT, {}},
    {"low_heat_72_dim", 66, 72, Mode::LOW_HEAT, {}},
    {"low_heat_68_timer_3_bright", 66, 68, Mode::LOW_HEAT, 3},
    {"low_heat_68_timer_3_dim", 66, 68, Mode::LOW_HEAT, 3},
    {"low_heat_68_timer_10_bright", 68, 68, Mode::LOW_HEAT, 10},
    {"low_heat_68_timer_10_dim", 68, 68, Mode::LOW_HEAT, 10},
    {"low_heat_68_timer_12_bright", 67, 68, Mode::LOW_HEAT, 12},
    {"low_heat_68_timer_12_dim", 67, 68, Mode::LOW_HEAT, 12},
    {"high_heat_68_timer_12_bright", 67, 68, Mode::HIGH_HEAT, 12},
    {"high_heat_68_timer_12_dim", 68, 68, Mode::HIGH_HEAT, 12},
    {"high_heat_75_timer_2_bright", 66, 75, Mode::HIGH_HEAT, 2},
    {"high_heat_75_timer_2_dim", 67, 75, Mode::HIGH_HEAT, 2},
};

static const char *const COUNTDOWN_FIXTURES[] = {"countdown_8", "countdown_7", "countdown_6", "countdown_5",
                                                 "countdown_4", "countdown_3", "countdown_2", "countdown_1"};

TEST_CASE("Every lit mount snapshot reads as the Display shows, bright or dimmed") {
  for (const Fixture &fixture : LIT_FIXTURES) {
    CAPTURE(std::string(fixture.name));
    const DisplayReading reading = decode(Image::load(fixture.name));
    CHECK(reading.readable);
    CHECK(reading.lit);
    CHECK_FALSE(reading.counting_down);
    CHECK(reading.display_temperature == fixture.display_temperature);
    CHECK(reading.set_temperature == fixture.set_temperature);
    CHECK(reading.mode == fixture.mode);
    CHECK(reading.heater_timer == fixture.heater_timer);
  }
}

TEST_CASE("A blank Display is not lit, and readable") {
  const DisplayReading reading = decode(Image::load("off"));
  CHECK(reading.readable);
  CHECK_FALSE(reading.lit);
  CHECK_FALSE(reading.counting_down);
  CHECK_FALSE(reading.display_temperature.has_value());
  CHECK_FALSE(reading.set_temperature.has_value());
  CHECK_FALSE(reading.mode.has_value());
  CHECK_FALSE(reading.heater_timer.has_value());
}

TEST_CASE("The Countdown after an Off is lit, counting down, and shows nothing else") {
  for (const char *name : COUNTDOWN_FIXTURES) {
    CAPTURE(std::string(name));
    const DisplayReading reading = decode(Image::load(name));
    CHECK(reading.readable);
    CHECK(reading.lit);
    CHECK(reading.counting_down);
    CHECK_FALSE(reading.display_temperature.has_value());
    CHECK_FALSE(reading.set_temperature.has_value());
    CHECK_FALSE(reading.mode.has_value());
    CHECK_FALSE(reading.heater_timer.has_value());
  }
}

TEST_CASE("A frame caught as the backlight goes out reads as the Countdown or not at all") {
  // The bottom of the frame was read after the backlight had started to fade
  const DisplayReading reading = decode(Image::load("countdown_fading"));
  CHECK((reading.counting_down || !reading.readable));
  CHECK_FALSE(reading.display_temperature.has_value());
}

TEST_CASE("Countdown frames agree with each other, so the stabiliser can confirm them") {
  CHECK(decode(Image::load("countdown_7")) == decode(Image::load("countdown_3")));
}

// The segment indices, in DigitRegions order
enum Segment { A, B, C, D, E, F, G };
static const uint8_t GLARE = 255;

// The unlit LCD around a region, as a frame shows it
static uint8_t background(const Image &image) {
  const Region &patch = MOUNT_REGION_MAP.backlight[1];
  Image copy = image;
  return static_cast<uint8_t>(copy.at(patch.x + patch.width / 2, patch.y + patch.height / 2));
}

// Darker than any segment threshold, as a lit segment is
static uint8_t dark(const Image &image) { return static_cast<uint8_t>(background(image) / 2); }

TEST_CASE("Glare that would turn one digit into another is not believed") {
  Image image = Image::load("low_heat_68_dim");
  // Without the middle segment, 68 looks like 60
  image.fill(MOUNT_REGION_MAP.set_temperature[1][G], GLARE);
  const DisplayReading reading = decode(image);
  CHECK_FALSE(reading.readable);
  CHECK_FALSE(reading.set_temperature.has_value());
}

TEST_CASE("A segment pattern that is no digit") {
  Image image = Image::load("high_heat_75_timer_2_dim");
  image.fill(MOUNT_REGION_MAP.display_temperature[1][B], background(image));  // 7 loses b: a and c are no digit
  const DisplayReading reading = decode(image);
  CHECK_FALSE(reading.readable);
  CHECK_FALSE(reading.display_temperature.has_value());
}

TEST_CASE("A Set Temperature outside 60 to 90") {
  Image image = Image::load("low_heat_68_dim");
  image.fill(MOUNT_REGION_MAP.set_temperature[0][B], dark(image));  // 68 -> 98
  image.fill(MOUNT_REGION_MAP.set_temperature[0][E], background(image));
  const DisplayReading reading = decode(image);
  CHECK_FALSE(reading.readable);
  CHECK_FALSE(reading.set_temperature.has_value());
}

TEST_CASE("No Mode label, or two") {
  Image none = Image::load("low_heat_68_dim");
  none.fill(MOUNT_REGION_MAP.low_heat, background(none));
  CHECK_FALSE(decode(none).readable);
  CHECK_FALSE(decode(none).mode.has_value());

  Image two = Image::load("low_heat_68_dim");
  two.fill(MOUNT_REGION_MAP.high_heat, dark(two));
  CHECK_FALSE(decode(two).readable);
  CHECK_FALSE(decode(two).mode.has_value());
}

TEST_CASE("FA and Fan Only only come together") {
  Image image = Image::load("low_heat_68_dim");
  image.fill(MOUNT_REGION_MAP.low_heat, background(image));
  image.fill(MOUNT_REGION_MAP.fan_only, dark(image));
  CHECK_FALSE(decode(image).readable);
}

TEST_CASE("A Countdown digit with anything else lit is no countdown") {
  Image image = Image::load("countdown_4");
  image.fill(MOUNT_REGION_MAP.low_heat, dark(image));
  const DisplayReading reading = decode(image);
  CHECK_FALSE(reading.readable);
  CHECK_FALSE(reading.counting_down);
}

TEST_CASE("A lit Display with nothing on it is unreadable") {
  Image image = Image::load("countdown_7");
  for (const Region &segment : MOUNT_REGION_MAP.display_temperature[1])
    image.fill(segment, background(image));
  const DisplayReading reading = decode(image);
  CHECK(reading.lit);
  CHECK_FALSE(reading.readable);
  CHECK_FALSE(reading.counting_down);
}

TEST_CASE("The Heater Timer showing 0") {
  Image image = Image::load("low_heat_68_timer_12_dim");
  const RegionMap &map = MOUNT_REGION_MAP;
  image.fill(map.heater_timer_tens[0], background(image));
  image.fill(map.heater_timer_tens[1], background(image));
  image.fill(map.heater_timer_ones[F], dark(image));  // 2 -> 0 needs c and f, not g
  image.fill(map.heater_timer_ones[C], dark(image));
  image.fill(map.heater_timer_ones[G], background(image));
  const DisplayReading reading = decode(image);
  CHECK(reading.readable);
  CHECK(reading.heater_timer == 0);
}

TEST_CASE("A misaligned frame") {
  const Image image = Image::load("low_heat_68_dim");
  CHECK_FALSE(decode(image.shifted(12, 0)).readable);
  CHECK_FALSE(decode(image.shifted(-12, 0)).readable);
  CHECK_FALSE(decode(image.shifted(0, 12)).readable);
  CHECK_FALSE(decode(image.shifted(0, -12)).readable);
}

TEST_CASE("Each edge check catches a slide of 3 px its own way, bright or dimmed") {
  for (const char *name : {"low_heat_68_dim", "low_heat_68_bright"}) {
    CAPTURE(std::string(name));
    const Image image = Image::load(name);
    // The LCD's left edge over the left bezel strip
    CHECK_FALSE(decode(image.shifted(-3, 0)).readable);
    // The bezel over the strip just inside the left edge
    CHECK_FALSE(decode(image.shifted(3, 0)).readable);
    // The top edge over the top bezel strip, the bottom edge over the bottom one
    CHECK_FALSE(decode(image.shifted(0, -3)).readable);
    CHECK_FALSE(decode(image.shifted(0, 3)).readable);
  }
}

TEST_CASE("A camera moved by up to 2 px still reads every segment right") {
  const Image image = Image::load("high_heat_68_timer_12_dim");
  const DisplayReading at_rest = decode(image);
  for (int dy = -2; dy <= 2; dy++)
    for (int dx = -2; dx <= 2; dx++) {
      CAPTURE(dx);
      CAPTURE(dy);
      CHECK(decode(image.shifted(dx, dy)) == at_rest);
    }
}

// One of each kind of frame: the knock sweeps are slow
static const char *const KNOCK_FIXTURES[] = {"low_heat_68_dim", "low_heat_68_bright", "fan_only_dim",
                                             "low_heat_68_timer_12_bright", "low_heat_68_timer_10_dim",
                                             "high_heat_68_dim", "countdown_7", "countdown_3"};

// Every shift within 6 px of rest, then every third out to 40
static std::vector<int> knock_steps() {
  std::vector<int> steps;
  for (int d = -40; d <= 40; d++)
    if (d >= -6 && d <= 6 ? true : d % 3 == 0)
      steps.push_back(d);
  return steps;
}

TEST_CASE("A knocked camera never reads a lit Display as off") {
  for (const char *name : KNOCK_FIXTURES) {
    CAPTURE(std::string(name));
    const Image image = Image::load(name);
    for (int dy : knock_steps())
      for (int dx : knock_steps()) {
        const DisplayReading moved = decode(image.shifted(dx, dy));
        if (!moved.lit && moved.readable) {
          CAPTURE(dx);
          CAPTURE(dy);
          FAIL("lit Display read as off");
        }
      }
  }
}

// A wrong value that passes as readable would be acted on; unreadable is safe
TEST_CASE("A camera knocked any distance never reads wrong values") {
  for (const char *name : KNOCK_FIXTURES) {
    CAPTURE(std::string(name));
    const Image image = Image::load(name);
    const DisplayReading at_rest = decode(image);
    for (int dy : knock_steps())
      for (int dx : knock_steps()) {
        const DisplayReading moved = decode(image.shifted(dx, dy));
        if (!moved.readable || moved == at_rest)
          continue;
        CAPTURE(dx);
        CAPTURE(dy);
        FAIL("a knocked camera read different values");
      }
  }
}

TEST_CASE("A lit Display exposed brighter or darker reads the same, or not at all") {
  std::vector<std::string> names(std::begin(COUNTDOWN_FIXTURES), std::end(COUNTDOWN_FIXTURES));
  for (const Fixture &fixture : LIT_FIXTURES)
    names.push_back(fixture.name);
  for (const std::string &name : names) {
    CAPTURE(name);
    const Image image = Image::load(name);
    const DisplayReading at_rest = decode(image);
    for (int percent : {60, 70, 80, 90, 110, 115}) {
      CAPTURE(percent);
      const DisplayReading reading = decode(image.exposed(percent));
      CHECK((reading == at_rest || !reading.readable));
    }
  }
}

TEST_CASE("Thresholds follow the backlight: a dimmed Display reads as well as a bright one") {
  // Taken a few seconds apart, before and after the Heater dimmed
  const DisplayReading bright = decode(Image::load("high_heat_68_bright"));
  const DisplayReading dimmed = decode(Image::load("high_heat_68_dim"));
  CHECK(bright.readable);
  CHECK(bright == dimmed);
}

TEST_CASE("A black frame is a Display that is off") {
  const DisplayReading reading = decode(Image::load("off").exposed(0));
  CHECK_FALSE(reading.lit);
  CHECK(reading.readable);
}

TEST_CASE("A frame smaller than the region map") {
  Image image = Image::load("low_heat_68_dim");
  image.height = 100;
  image.pixels.resize(static_cast<size_t>(image.width) * image.height);
  const DisplayReading reading = decode(image);
  CHECK_FALSE(reading.readable);
  CHECK_FALSE(reading.set_temperature.has_value());
}

TEST_CASE("Nothing is remembered between frames") {
  const Image lit = Image::load("low_heat_68_dim");
  const Image off = Image::load("off");
  CHECK(decode(lit).set_temperature == 68);
  CHECK_FALSE(decode(off).set_temperature.has_value());
  CHECK(decode(lit).set_temperature == 68);
}

TEST_CASE("A camera slid by (dx, dy) reads as at rest once the Region offset is (dx, dy)") {
  const Image image = Image::load("high_heat_68_timer_12_dim");
  const DisplayReading at_rest = decode(image);
  for (int dy : {-20, -7, -3, 0, 4, 11, 20})
    for (int dx : {-20, -5, -3, 0, 2, 9, 20}) {
      CAPTURE(dx);
      CAPTURE(dy);
      const RegionMap moved = shifted_region_map(MOUNT_REGION_MAP, {dx, dy});
      CHECK(decode_display(image.shifted(dx, dy).frame(), moved) == at_rest);
    }
}

TEST_CASE("The edge check passes at rest and at 2 px, and fails at 3 px") {
  const Image image = Image::load("low_heat_68_dim");
  CHECK(edges_aligned(image.frame(), MOUNT_REGION_MAP));
  CHECK(edges_aligned(image.shifted(2, 0).frame(), MOUNT_REGION_MAP));
  CHECK(edges_aligned(image.shifted(0, -2).frame(), MOUNT_REGION_MAP));
  CHECK_FALSE(edges_aligned(image.shifted(3, 0).frame(), MOUNT_REGION_MAP));
  CHECK_FALSE(edges_aligned(image.shifted(-3, 0).frame(), MOUNT_REGION_MAP));
  CHECK_FALSE(edges_aligned(image.shifted(0, 3).frame(), MOUNT_REGION_MAP));
  CHECK_FALSE(edges_aligned(image.shifted(0, -3).frame(), MOUNT_REGION_MAP));
}
