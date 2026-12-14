#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest.h"

#include "display_decoder.h"
#include "fixture.h"
#include "phone_photo_region_map.h"

using namespace esphome::vornado_heater;

static DisplayReading decode(const Image &image) {
  return decode_display(image.frame(), PHONE_PHOTO_REGION_MAP);
}

TEST_CASE("Low Heat at Set Temperature 68, no Heater Timer") {
  const DisplayReading reading = decode(Image::load("low_heat_set_68"));
  CHECK(reading.readable);
  CHECK(reading.lit);
  CHECK(reading.display_temperature == 67);
  CHECK(reading.set_temperature == 68);
  CHECK(reading.mode == Mode::LOW_HEAT);
  CHECK_FALSE(reading.heater_timer.has_value());
}

TEST_CASE("A blank Display is not lit, and readable") {
  const DisplayReading reading = decode(Image::load("off"));
  CHECK(reading.readable);
  CHECK_FALSE(reading.lit);
  CHECK_FALSE(reading.display_temperature.has_value());
  CHECK_FALSE(reading.set_temperature.has_value());
  CHECK_FALSE(reading.mode.has_value());
  CHECK_FALSE(reading.heater_timer.has_value());
}

TEST_CASE("Set Temperature 72") {
  const DisplayReading reading = decode(Image::load("low_heat_set_72"));
  CHECK(reading.readable);
  CHECK(reading.display_temperature == 71);
  CHECK(reading.set_temperature == 72);
  CHECK(reading.mode == Mode::LOW_HEAT);
  CHECK_FALSE(reading.heater_timer.has_value());
}

TEST_CASE("Heater Timer set to 10") {
  const DisplayReading reading = decode(Image::load("low_heat_set_72_timer_10"));
  CHECK(reading.readable);
  CHECK(reading.display_temperature == 69);
  CHECK(reading.set_temperature == 72);
  CHECK(reading.mode == Mode::LOW_HEAT);
  CHECK(reading.heater_timer == 10);
}

// In the High Heat and Fan Only photos, glare washes out the top segment of the
// Heater Timer's "0" completely (see "Real glare" below). The set-72 photo shows
// the same 10 clearly, so these two borrow its digit to read a whole clean frame.
static const Area HEATER_TIMER_DIGITS = {70, 112, 48, 68};

static Image with_clean_timer(const std::string &name) {
  Image image = Image::load(name);
  image.copy_from(Image::load("low_heat_set_72_timer_10"), HEATER_TIMER_DIGITS);
  return image;
}

TEST_CASE("High Heat") {
  const DisplayReading reading = decode(with_clean_timer("high_heat_timer_10"));
  CHECK(reading.readable);
  CHECK(reading.display_temperature == 69);
  CHECK(reading.set_temperature == 68);
  CHECK(reading.mode == Mode::HIGH_HEAT);
  CHECK(reading.heater_timer == 10);
}

TEST_CASE("Fan Only shows FA, so there is no Set Temperature") {
  const DisplayReading reading = decode(with_clean_timer("fan_only_timer_10"));
  CHECK(reading.readable);
  CHECK(reading.display_temperature == 69);
  CHECK_FALSE(reading.set_temperature.has_value());
  CHECK(reading.mode == Mode::FAN_ONLY);
  CHECK(reading.heater_timer == 10);
}

// The segment indices, in DigitRegions order
enum Segment { A, B, C, D, E, F, G };
static const uint8_t BACKGROUND = 175;
static const uint8_t DARK = 100;
static const uint8_t GLARE = 255;

TEST_CASE("Real glare over a Heater Timer segment") {
  struct Photo {
    const char *name;
    Mode mode;
    std::optional<int> set_temperature;
  };
  const Photo photos[] = {{"low_heat_set_68_timer_10", Mode::LOW_HEAT, 68},
                          {"high_heat_timer_10", Mode::HIGH_HEAT, 68},
                          {"fan_only_timer_10", Mode::FAN_ONLY, std::nullopt}};
  for (const Photo &photo : photos) {
    CAPTURE(std::string(photo.name));
    const DisplayReading reading = decode(Image::load(photo.name));
    CHECK_FALSE(reading.readable);
    CHECK_FALSE(reading.heater_timer.has_value());
    // The fields clear of the glare still read
    CHECK(reading.display_temperature == 69);
    CHECK(reading.set_temperature == photo.set_temperature);
    CHECK(reading.mode == photo.mode);
  }
}

TEST_CASE("Glare that would turn one digit into another is not believed") {
  Image image = Image::load("low_heat_set_68");
  // Without the middle segment, 68 looks like 60
  image.fill(PHONE_PHOTO_REGION_MAP.set_temperature[1][G], GLARE);
  const DisplayReading reading = decode(image);
  CHECK_FALSE(reading.readable);
  CHECK_FALSE(reading.set_temperature.has_value());
}

TEST_CASE("A segment pattern that is no digit") {
  Image image = Image::load("low_heat_set_68");
  image.fill(PHONE_PHOTO_REGION_MAP.display_temperature[0][A], BACKGROUND);
  const DisplayReading reading = decode(image);
  CHECK_FALSE(reading.readable);
  CHECK_FALSE(reading.display_temperature.has_value());
}

TEST_CASE("A Set Temperature outside 60 to 90") {
  Image image = Image::load("low_heat_set_68");
  image.fill(PHONE_PHOTO_REGION_MAP.set_temperature[0][B], DARK);  // 68 -> 98
  image.fill(PHONE_PHOTO_REGION_MAP.set_temperature[0][E], BACKGROUND);
  const DisplayReading reading = decode(image);
  CHECK_FALSE(reading.readable);
  CHECK_FALSE(reading.set_temperature.has_value());
}

TEST_CASE("No Mode label, or two") {
  Image none = Image::load("low_heat_set_68");
  none.fill(PHONE_PHOTO_REGION_MAP.low_heat, BACKGROUND);
  CHECK_FALSE(decode(none).readable);
  CHECK_FALSE(decode(none).mode.has_value());

  Image two = Image::load("low_heat_set_68");
  two.fill(PHONE_PHOTO_REGION_MAP.high_heat, DARK);
  CHECK_FALSE(decode(two).readable);
  CHECK_FALSE(decode(two).mode.has_value());
}

TEST_CASE("FA and Fan Only only come together") {
  Image image = Image::load("low_heat_set_68");
  image.fill(PHONE_PHOTO_REGION_MAP.low_heat, BACKGROUND);
  image.fill(PHONE_PHOTO_REGION_MAP.fan_only, DARK);
  CHECK_FALSE(decode(image).readable);
}

TEST_CASE("A misaligned frame") {
  const Image image = Image::load("low_heat_set_68");
  CHECK_FALSE(decode(image.shifted(12, 0)).readable);
  CHECK_FALSE(decode(image.shifted(-12, 0)).readable);
  CHECK_FALSE(decode(image.shifted(0, 12)).readable);
  CHECK_FALSE(decode(image.shifted(0, -12)).readable);
}

static const char *const CLEAN_LIT_FIXTURES[] = {"low_heat_set_68", "low_heat_set_72", "low_heat_set_72_timer_10"};

TEST_CASE("A knocked camera never reads a lit Display as off") {
  for (const char *name : CLEAN_LIT_FIXTURES) {
    CAPTURE(std::string(name));
    const Image image = Image::load(name);
    for (int dy = -40; dy <= 40; dy++)
      for (int dx = -40; dx <= 40; dx++) {
        const DisplayReading moved = decode(image.shifted(dx, dy));
        if (!moved.lit) {
          CAPTURE(dx);
          CAPTURE(dy);
          FAIL("lit Display read as off");
        }
      }
  }
}

TEST_CASE("A sideways knock that would turn 68 into 62") {
  const DisplayReading reading = decode(Image::load("low_heat_set_68").shifted(-4, -1));
  CHECK(reading.lit);
  CHECK_FALSE(reading.readable);
  CHECK_FALSE(reading.set_temperature.has_value());
}

// A wrong value that passes as readable would be acted on; unreadable is safe
TEST_CASE("A camera knocked any distance never reads wrong values") {
  for (const char *name : CLEAN_LIT_FIXTURES) {
    CAPTURE(std::string(name));
    const Image image = Image::load(name);
    const DisplayReading at_rest = decode(image);
    for (int dy = -40; dy <= 40; dy++)
      for (int dx = -40; dx <= 40; dx++) {
        const DisplayReading moved = decode(image.shifted(dx, dy));
        if (!moved.readable)
          continue;
        CAPTURE(dx);
        CAPTURE(dy);
        CHECK(moved.display_temperature == at_rest.display_temperature);
        CHECK(moved.set_temperature == at_rest.set_temperature);
        CHECK(moved.mode == at_rest.mode);
        CHECK(moved.heater_timer == at_rest.heater_timer);
      }
  }
}

TEST_CASE("A dimly exposed lit Display is never read as off") {
  for (const char *name : CLEAN_LIT_FIXTURES) {
    CAPTURE(std::string(name));
    for (int percent : {70, 75}) {
      CAPTURE(percent);
      const DisplayReading reading = decode(Image::load(name).exposed(percent));
      // Lit, or else not readable
      CHECK((reading.lit || !reading.readable));
    }
  }
}

TEST_CASE("A black frame is a Display that is off") {
  const DisplayReading reading = decode(Image::load("off").exposed(0));
  CHECK_FALSE(reading.lit);
  CHECK(reading.readable);
}

TEST_CASE("The Heater Timer showing 0") {
  Image image = Image::load("low_heat_set_72_timer_10");
  const RegionMap &map = PHONE_PHOTO_REGION_MAP;
  image.fill(map.heater_timer_tens[0], BACKGROUND);
  image.fill(map.heater_timer_tens[1], BACKGROUND);
  const DisplayReading reading = decode(image);
  CHECK(reading.readable);
  CHECK(reading.heater_timer == 0);
}

TEST_CASE("A frame smaller than the region map") {
  Image image = Image::load("low_heat_set_68");
  image.height = 100;
  image.pixels.resize(static_cast<size_t>(image.width) * image.height);
  const DisplayReading reading = decode(image);
  CHECK_FALSE(reading.readable);
  CHECK_FALSE(reading.set_temperature.has_value());
}

TEST_CASE("Nothing is remembered between frames") {
  const Image lit = Image::load("low_heat_set_68");
  const Image off = Image::load("off");
  CHECK(decode(lit).set_temperature == 68);
  CHECK_FALSE(decode(off).set_temperature.has_value());
  CHECK(decode(lit).set_temperature == 68);
}
