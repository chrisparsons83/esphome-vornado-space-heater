#include "doctest.h"

#include "display_stabiliser.h"

using namespace esphome::vornado_heater;

// A lit Display, as the decoder reports a good frame of it
static DisplayReading lit_reading(int display_temperature, int set_temperature = 68) {
  DisplayReading reading;
  reading.lit = true;
  reading.display_temperature = display_temperature;
  reading.set_temperature = set_temperature;
  reading.mode = Mode::LOW_HEAT;
  return reading;
}

TEST_CASE("Nothing is published until 2 frames in a row read the same") {
  DisplayStabiliser stabiliser;
  const DisplayChanges first = stabiliser.add_frame(lit_reading(67), 1000);
  CHECK_FALSE(first.any());
  CHECK_FALSE(stabiliser.reading().has_value());
  CHECK_FALSE(stabiliser.readable().has_value());

  const DisplayChanges second = stabiliser.add_frame(lit_reading(67), 2000);
  CHECK(second.readable);
  CHECK(second.lit);
  CHECK(second.display_temperature);
  CHECK(second.heater_timer);
  CHECK(stabiliser.readable() == true);
  REQUIRE(stabiliser.reading().has_value());
  CHECK(stabiliser.reading()->display_temperature == 67);
}

// A stabiliser that has published a Display Temperature of 67 at 2000 ms
static DisplayStabiliser showing_67() {
  DisplayStabiliser stabiliser;
  stabiliser.add_frame(lit_reading(67), 1000);
  stabiliser.add_frame(lit_reading(67), 2000);
  return stabiliser;
}

TEST_CASE("Each frame that agrees with the one before counts as matched, changed or not") {
  DisplayStabiliser stabiliser;
  CHECK_FALSE(stabiliser.matched());
  stabiliser.add_frame(lit_reading(67), 1000);
  CHECK_FALSE(stabiliser.matched());
  stabiliser.add_frame(lit_reading(67), 2000);
  CHECK(stabiliser.matched());
  stabiliser.add_frame(lit_reading(67), 3000);
  CHECK(stabiliser.matched());
  stabiliser.add_frame(lit_reading(68), 4000);
  CHECK_FALSE(stabiliser.matched());
  DisplayReading unreadable = lit_reading(68);
  unreadable.readable = false;
  stabiliser.add_frame(unreadable, 5000);
  stabiliser.add_frame(unreadable, 6000);
  CHECK_FALSE(stabiliser.matched());
}

TEST_CASE("Nothing is published while the Display is unchanged") {
  DisplayStabiliser stabiliser = showing_67();
  for (uint32_t now = 3000; now <= 30000; now += 1000) {
    CAPTURE(now);
    CHECK_FALSE(stabiliser.add_frame(lit_reading(67), now).any());
  }
}

TEST_CASE("Only the values that changed are published") {
  DisplayStabiliser stabiliser = showing_67();
  CHECK_FALSE(stabiliser.add_frame(lit_reading(68), 3000).any());
  CHECK(stabiliser.reading()->display_temperature == 67);

  const DisplayChanges changes = stabiliser.add_frame(lit_reading(68), 4000);
  CHECK(changes.display_temperature);
  CHECK_FALSE(changes.readable);
  CHECK_FALSE(changes.lit);
  CHECK_FALSE(changes.heater_timer);
  CHECK(stabiliser.reading()->display_temperature == 68);
}

TEST_CASE("A single odd frame is never published") {
  DisplayStabiliser stabiliser = showing_67();
  CHECK_FALSE(stabiliser.add_frame(lit_reading(61), 3000).any());
  CHECK_FALSE(stabiliser.add_frame(lit_reading(67), 4000).any());
  CHECK_FALSE(stabiliser.add_frame(lit_reading(67), 5000).any());
  CHECK(stabiliser.reading()->display_temperature == 67);
}

// Mode and Set Temperature have no entity of their own, but the reading has them
TEST_CASE("A new Set Temperature reaches the reading") {
  DisplayStabiliser stabiliser = showing_67();
  stabiliser.add_frame(lit_reading(67, 72), 3000);
  CHECK(stabiliser.reading()->set_temperature == 68);
  CHECK_FALSE(stabiliser.add_frame(lit_reading(67, 72), 4000).any());
  CHECK(stabiliser.reading()->set_temperature == 72);
}

// What the decoder reports when a frame can't be trusted
static DisplayReading unreadable_reading() {
  DisplayReading reading = lit_reading(67);
  reading.set_temperature.reset();
  reading.readable = false;
  return reading;
}

TEST_CASE("Unreadable frames are never published, however well they match") {
  DisplayStabiliser stabiliser = showing_67();
  CHECK_FALSE(stabiliser.add_frame(unreadable_reading(), 3000).any());
  CHECK_FALSE(stabiliser.add_frame(unreadable_reading(), 4000).any());
  CHECK(stabiliser.reading()->set_temperature == 68);
}

TEST_CASE("Display readable goes false after 10 s without 2 matching reads") {
  DisplayStabiliser stabiliser = showing_67();  // the last match is at 2000 ms
  for (uint32_t now = 3000; now < 12000; now += 1000) {
    CAPTURE(now);
    CHECK_FALSE(stabiliser.add_frame(unreadable_reading(), now).any());
    CHECK_FALSE(stabiliser.tick(now).any());
  }

  const DisplayChanges changes = stabiliser.tick(12000);
  CHECK(changes.readable);
  CHECK_FALSE(changes.lit);
  // Display Temperature and Heater Timer turn unknown
  CHECK(changes.display_temperature);
  CHECK(changes.heater_timer);
  CHECK(stabiliser.readable() == false);
  // The last values read are kept for Mode and Set Temperature
  CHECK(stabiliser.reading()->display_temperature == 67);

  CHECK_FALSE(stabiliser.tick(13000).any());
}

TEST_CASE("Frames that never agree don't keep the Display readable") {
  DisplayStabiliser stabiliser = showing_67();
  for (uint32_t now = 3000; now <= 12000; now += 1000) {
    stabiliser.add_frame(lit_reading(now % 2000 == 0 ? 67 : 68), now);
    stabiliser.tick(now);
  }
  CHECK(stabiliser.readable() == false);
}

TEST_CASE("No frames at all leaves the Display unreadable 10 s after boot") {
  DisplayStabiliser stabiliser;
  CHECK_FALSE(stabiliser.tick(9999).any());
  CHECK_FALSE(stabiliser.readable().has_value());

  CHECK(stabiliser.tick(10000).readable);
  CHECK(stabiliser.readable() == false);
}

TEST_CASE("The Display is readable again once 2 frames match") {
  DisplayStabiliser stabiliser = showing_67();
  stabiliser.tick(20000);

  CHECK_FALSE(stabiliser.add_frame(lit_reading(67), 21000).any());
  const DisplayChanges changes = stabiliser.add_frame(lit_reading(67), 22000);
  CHECK(changes.readable);
  CHECK_FALSE(changes.lit);
  // Unchanged, but republished so they're no longer unknown
  CHECK(changes.display_temperature);
  CHECK(changes.heater_timer);
  CHECK(stabiliser.readable() == true);
}

TEST_CASE("No frames at all after boot has no values to make unknown") {
  DisplayStabiliser stabiliser;
  const DisplayChanges changes = stabiliser.tick(10000);
  CHECK(changes.readable);
  CHECK_FALSE(changes.display_temperature);
  CHECK_FALSE(changes.heater_timer);
}

TEST_CASE("A frame from before a long gap doesn't count towards a match") {
  DisplayStabiliser stabiliser;
  stabiliser.add_frame(lit_reading(67), 1000);
  CHECK_FALSE(stabiliser.add_frame(lit_reading(67), 60000).any());
  CHECK(stabiliser.add_frame(lit_reading(67), 61000).readable);
}

// Lit, with nothing else to be made of it, as when the camera has moved
static DisplayReading moved_reading() {
  DisplayReading reading = lit_reading(67);
  reading.readable = false;
  return reading;
}

TEST_CASE("Display lit keeps updating while the Display can't be read") {
  DisplayStabiliser stabiliser = showing_67();
  CHECK(stabiliser.lit() == true);
  stabiliser.add_frame(moved_reading(), 11000);
  stabiliser.tick(12000);
  REQUIRE(stabiliser.readable() == false);
  CHECK(stabiliser.current_lit() == true);

  // A blank Display is a good reading, and takes 2 frames like any other
  CHECK_FALSE(stabiliser.add_frame(DisplayReading{}, 13000).lit);
  CHECK(stabiliser.add_frame(DisplayReading{}, 14000).lit);
  CHECK(stabiliser.lit() == false);

  CHECK_FALSE(stabiliser.add_frame(moved_reading(), 15000).any());
  const DisplayChanges came_back = stabiliser.add_frame(moved_reading(), 16000);
  CHECK(came_back.lit);
  CHECK(stabiliser.lit() == true);
  // The rest of the reading isn't taken from those frames
  CHECK(stabiliser.reading()->lit == false);
}

TEST_CASE("A backlight that can't be told doesn't count as dark") {
  DisplayStabiliser stabiliser = showing_67();
  DisplayReading unclear;
  unclear.readable = false;
  CHECK_FALSE(stabiliser.add_frame(unclear, 3000).any());
  CHECK_FALSE(stabiliser.add_frame(unclear, 4000).any());
  CHECK(stabiliser.lit() == true);
}

TEST_CASE("Whether the Display is lit stops being known 5 s after the backlight was last confirmed") {
  DisplayStabiliser stabiliser = showing_67();
  DisplayReading unclear;
  unclear.readable = false;
  for (uint32_t ms = 3000; ms < 7000; ms += 1000)
    stabiliser.add_frame(unclear, ms);
  stabiliser.tick(6999);
  CHECK(stabiliser.current_lit() == true);
  stabiliser.tick(7000);
  CHECK_FALSE(stabiliser.current_lit().has_value());
  // The sensor keeps the last value
  CHECK(stabiliser.lit() == true);
  stabiliser.add_frame(moved_reading(), 8000);
  stabiliser.add_frame(moved_reading(), 9000);
  CHECK(stabiliser.current_lit() == true);
}

TEST_CASE("The 10 s still holds when the millisecond clock wraps") {
  DisplayStabiliser stabiliser;
  const uint32_t before_wrap = UINT32_MAX - 2000;
  stabiliser.add_frame(lit_reading(67), before_wrap - 1000);
  stabiliser.add_frame(lit_reading(67), before_wrap);
  CHECK_FALSE(stabiliser.tick(before_wrap + 9999).any());
  CHECK(stabiliser.tick(before_wrap + 10000).readable);
}
