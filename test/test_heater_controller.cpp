#include "doctest.h"

#include "controller_rig.h"

using namespace esphome::vornado_heater;

// ---------------------------------------------------------------------------
// What Home Assistant is shown
// ---------------------------------------------------------------------------

TEST_CASE("Nothing is shown until the Display has been read") {
  Rig rig;
  CHECK_FALSE(rig.controller.climate_state().has_value());
}

TEST_CASE("Off: current temperature is the Shed Sensor Temperature") {
  Rig rig = off_rig();
  CHECK(rig.shown().hvac_mode == HvacMode::OFF);
  CHECK_FALSE(rig.shown().preset.has_value());
  // Nothing has been read yet to show
  CHECK_FALSE(rig.shown().target_temperature.has_value());
  CHECK(rig.shown().current_temperature == 41.5f);
}

TEST_CASE("Heat: the preset, Set Temperature and Display Temperature") {
  Rig rig = on_rig(Mode::HIGH_HEAT, 72);
  CHECK(rig.shown().hvac_mode == HvacMode::HEAT);
  CHECK(rig.shown().preset == Mode::HIGH_HEAT);
  CHECK(rig.shown().target_temperature == 72);
  CHECK(rig.shown().current_temperature == 55);
}

TEST_CASE("Fan Only has no preset and no target") {
  Rig rig = on_rig(Mode::FAN_ONLY);
  CHECK(rig.shown().hvac_mode == HvacMode::FAN_ONLY);
  CHECK_FALSE(rig.shown().preset.has_value());
  CHECK_FALSE(rig.shown().target_temperature.has_value());
}

TEST_CASE("The last Set Temperature read stays as the target while off") {
  Rig rig = on_rig(Mode::LOW_HEAT, 72);
  rig.heater.press_at_heater(Button::MODE, rig.now);
  rig.heater.press_at_heater(Button::MODE, rig.now);  // Fan Only
  rig.run(3000);
  rig.heater.press_at_heater(Button::POWER, rig.now);
  rig.settle();
  CHECK(rig.shown().hvac_mode == HvacMode::OFF);
  CHECK(rig.shown().target_temperature == 72);
}

// ---------------------------------------------------------------------------
// Reaching a target
// ---------------------------------------------------------------------------

TEST_CASE("Off to heat, High Heat, 72: Power, then Mode, then Set Temperature") {
  Rig rig = off_rig();
  rig.command({HvacMode::HEAT, Mode::HIGH_HEAT, 72});
  rig.settle();

  CHECK(rig.heater.on());
  CHECK(rig.heater.mode() == Mode::HIGH_HEAT);
  CHECK(rig.heater.set_temperature() == 72);
  std::vector<Button> buttons;
  for (const auto &press : rig.heater.sent())
    buttons.push_back(press.button);
  CHECK(buttons == std::vector<Button>{Button::POWER, Button::MODE, Button::UP, Button::UP, Button::UP, Button::UP});
  CHECK(rig.problems.empty());
  CHECK(rig.shown().target_temperature == 72);
}

TEST_CASE("Heat to Fan Only takes one Mode press at a time") {
  Rig rig = on_rig(Mode::LOW_HEAT);
  rig.command(set_hvac(HvacMode::FAN_ONLY));
  rig.settle();
  CHECK(rig.heater.mode() == Mode::FAN_ONLY);
  CHECK(rig.heater.presses(Button::MODE) == 2);
  CHECK(rig.heater.sent().size() == 2);
  // The second press waits for the first to show up
  CHECK(rig.heater.sent()[1].ms - rig.heater.sent()[0].ms >= 1000);
}

TEST_CASE("Fan Only to off takes one Power press") {
  Rig rig = on_rig(Mode::FAN_ONLY);
  rig.command(set_hvac(HvacMode::OFF));
  rig.settle();
  CHECK_FALSE(rig.heater.on());
  CHECK(rig.heater.sent().size() == 1);
  CHECK(rig.shown().hvac_mode == HvacMode::OFF);
  CHECK(rig.problems.empty());
}

TEST_CASE("Off to Fan Only turns on, then changes Mode") {
  Rig rig = off_rig();
  rig.command(set_hvac(HvacMode::FAN_ONLY));
  rig.settle();
  CHECK(rig.heater.mode() == Mode::FAN_ONLY);
  CHECK(rig.heater.presses(Button::POWER) == 1);
  CHECK(rig.heater.presses(Button::MODE) == 2);
}

TEST_CASE("A target the Display already shows sends nothing") {
  Rig rig = on_rig(Mode::HIGH_HEAT, 70);
  rig.command({HvacMode::HEAT, Mode::HIGH_HEAT, 70});
  rig.settle();
  CHECK(rig.heater.sent().empty());
  CHECK(rig.problems.empty());
}

TEST_CASE("Heat with no preset keeps the Mode the Heater restores") {
  Rig rig = off_rig();
  rig.command(set_hvac(HvacMode::HEAT));
  rig.settle();
  CHECK(rig.heater.on());
  CHECK(rig.heater.mode() == Mode::LOW_HEAT);
  CHECK(rig.heater.sent().size() == 1);
}

TEST_CASE("Heat with no preset from Fan Only returns to the last heat Mode") {
  Rig rig = on_rig(Mode::HIGH_HEAT);
  rig.heater.press_at_heater(Button::MODE, rig.now);  // Fan Only
  rig.run(3000);
  rig.command(set_hvac(HvacMode::HEAT));
  rig.settle();
  CHECK(rig.heater.mode() == Mode::HIGH_HEAT);
  CHECK(rig.heater.presses(Button::MODE) == 2);
}

TEST_CASE("Heat with no preset, no heat Mode ever read, picks High Heat") {
  Rig rig = on_rig(Mode::FAN_ONLY);
  rig.command(set_hvac(HvacMode::HEAT));
  rig.settle();
  CHECK(rig.heater.mode() == Mode::HIGH_HEAT);
}

TEST_CASE("Set Temperature changes are a burst of presses about 300 ms apart") {
  Rig rig = on_rig(Mode::LOW_HEAT, 80);
  rig.command(set_temperature(74));
  rig.settle();
  CHECK(rig.heater.set_temperature() == 74);
  REQUIRE(rig.heater.presses(Button::DOWN) == 6);
  REQUIRE(rig.heater.sent().size() == 6);
  for (size_t i = 1; i < 6; i++) {
    CAPTURE(i);
    CHECK(rig.heater.sent()[i].ms - rig.heater.sent()[i - 1].ms == 300);
  }
}

TEST_CASE("Set Temperature reaches both ends of its range and no further") {
  Rig rig = on_rig(Mode::LOW_HEAT, 68);
  rig.command(set_temperature(95));
  rig.settle();
  CHECK(rig.heater.set_temperature() == 90);
  CHECK(rig.heater.presses(Button::UP) == 22);

  rig.command(set_temperature(40));
  rig.settle();
  CHECK(rig.heater.set_temperature() == 60);
  CHECK(rig.heater.presses(Button::DOWN) == 30);
  CHECK(rig.problems.empty());
}

TEST_CASE("The longest change pauses to be read, so the Display never counts as unreadable") {
  Rig rig = on_rig(Mode::LOW_HEAT, 60);
  rig.command(set_temperature(90));
  rig.settle();
  CHECK(rig.heater.set_temperature() == 90);
  CHECK(rig.heater.presses(Button::UP) == 30);
  // Well inside the 10 s at which the stabiliser gives up on the Display
  CHECK(rig.longest_unread_ms <= 8000);
}

TEST_CASE("Home Assistant's separate calls add up to one target") {
  Rig rig = off_rig();
  rig.command(set_hvac(HvacMode::HEAT));
  rig.command(set_preset(Mode::HIGH_HEAT));
  rig.command(set_temperature(72));
  rig.settle();
  CHECK(rig.heater.mode() == Mode::HIGH_HEAT);
  CHECK(rig.heater.set_temperature() == 72);
  CHECK(rig.problems.empty());
}

TEST_CASE("A new target in the middle of a burst is reached") {
  Rig rig = on_rig(Mode::LOW_HEAT, 68);
  rig.command(set_temperature(78));
  rig.run(1000);
  REQUIRE(rig.heater.set_temperature() > 68);
  rig.command(set_temperature(70));
  rig.settle();
  CHECK(rig.heater.set_temperature() == 70);
  CHECK(rig.problems.empty());
}

TEST_CASE("Turning back the way it came in the middle of a burst is reached") {
  Rig rig = on_rig(Mode::LOW_HEAT, 68);
  rig.command(set_temperature(78));
  rig.run(1000);
  rig.command(set_temperature(68));
  rig.settle();
  CHECK(rig.heater.set_temperature() == 68);
  CHECK(rig.problems.empty());
}

TEST_CASE("The target is reached wherever a command falls between frames") {
  for (uint32_t phase = 0; phase < 1000; phase += 100) {
    CAPTURE(phase);
    Rig rig = off_rig();
    rig.run(phase);
    rig.command({HvacMode::HEAT, Mode::HIGH_HEAT, 72});
    rig.settle();
    CHECK(rig.heater.set_temperature() == 72);
    CHECK(rig.heater.sent().size() == 6);
    rig.command(set_hvac(HvacMode::OFF));
    rig.settle();
    CHECK_FALSE(rig.heater.on());
    CHECK(rig.heater.sent().size() == 7);
    CHECK(rig.problems.empty());
  }
}

TEST_CASE("The target is reached while the millisecond clock wraps") {
  Rig rig;
  rig.now = UINT32_MAX - 7999;
  // The last reading is taken to be as old as the clock
  rig.confirmed_ms = rig.now;
  rig.run(3000);
  rig.command({HvacMode::HEAT, Mode::HIGH_HEAT, 90});
  rig.settle();
  CHECK(rig.heater.set_temperature() == 90);
  CHECK(rig.heater.sent().size() == 24);
  CHECK(rig.problems.empty());
}

// ---------------------------------------------------------------------------
// Dropped presses
// ---------------------------------------------------------------------------

TEST_CASE("A dropped press is retried") {
  Rig rig = off_rig();
  rig.heater.drop_next(Button::POWER, 2);
  rig.command(set_hvac(HvacMode::HEAT));
  rig.settle();
  CHECK(rig.heater.on());
  CHECK(rig.heater.presses(Button::POWER) == 3);
  CHECK(rig.problems.empty());
}

TEST_CASE("A press dropped from a burst is made up") {
  Rig rig = on_rig(Mode::LOW_HEAT, 68);
  rig.heater.drop_next(Button::UP);
  rig.command(set_temperature(72));
  rig.settle();
  CHECK(rig.heater.set_temperature() == 72);
  CHECK(rig.heater.presses(Button::UP) == 5);
  CHECK(rig.problems.empty());
}

TEST_CASE("Turn-on is abandoned after 2 retries") {
  Rig rig = off_rig();
  rig.heater.drop_next(Button::POWER, 100);
  rig.command({HvacMode::HEAT, Mode::HIGH_HEAT, 72});
  rig.settle();
  CHECK(rig.heater.sent().size() == 3);
  CHECK(rig.problems == std::vector<std::string>{"Turn-on abandoned: Power not confirmed (07:00)"});
  CHECK(rig.shown().hvac_mode == HvacMode::OFF);
}

TEST_CASE("Turn-off is abandoned after 2 retries") {
  Rig rig = on_rig();
  rig.heater.drop_next(Button::POWER, 100);
  rig.command(set_hvac(HvacMode::OFF));
  rig.settle();
  CHECK(rig.heater.sent().size() == 3);
  CHECK(rig.problems == std::vector<std::string>{"Turn-off abandoned: Power not confirmed (07:00)"});
  CHECK(rig.shown().hvac_mode == HvacMode::HEAT);
}

TEST_CASE("Mode change is abandoned after 2 retries") {
  Rig rig = on_rig(Mode::LOW_HEAT);
  rig.heater.drop_next(Button::MODE, 100);
  rig.command(set_preset(Mode::HIGH_HEAT));
  rig.settle();
  CHECK(rig.heater.sent().size() == 3);
  CHECK(rig.problems == std::vector<std::string>{"Mode change abandoned: Mode not confirmed (07:00)"});
  CHECK(rig.shown().preset == Mode::LOW_HEAT);
}

TEST_CASE("Temperature change is abandoned after 2 retries") {
  Rig rig = on_rig(Mode::LOW_HEAT, 68);
  rig.heater.drop_next(Button::UP, 100);
  rig.command(set_temperature(70));
  rig.settle();
  CHECK(rig.heater.presses(Button::UP) == 6);
  CHECK(rig.problems ==
        std::vector<std::string>{"Temperature change abandoned: Set Temperature not confirmed (07:00)"});
  CHECK(rig.shown().target_temperature == 68);
}

TEST_CASE("Calls made while a step is failing don't put off its abandonment") {
  Rig rig = on_rig(Mode::LOW_HEAT);
  rig.heater.drop_next(Button::MODE, 100);
  rig.command(set_preset(Mode::HIGH_HEAT));
  for (int i = 0; i < 4; i++) {
    rig.run(2000);
    rig.command(set_preset(Mode::HIGH_HEAT));
  }
  rig.settle();
  CHECK(rig.heater.presses(Button::MODE) == 3);
  CHECK(rig.problems == std::vector<std::string>{"Mode change abandoned: Mode not confirmed (07:00)"});
}

TEST_CASE("A turn-on that stops at the Mode step says so") {
  Rig rig = off_rig();
  rig.heater.drop_next(Button::MODE, 100);
  rig.command({HvacMode::HEAT, Mode::HIGH_HEAT, 72});
  rig.settle();
  CHECK(rig.problems == std::vector<std::string>{"Turn-on abandoned: Mode not confirmed (07:00)"});
  // Nothing after the step that failed
  CHECK(rig.heater.presses(Button::UP) == 0);
  CHECK(rig.shown().preset == Mode::LOW_HEAT);
}

TEST_CASE("A turn-on asked for twice is still a turn-on when abandoned") {
  Rig rig = off_rig();
  rig.heater.drop_next(Button::POWER, 100);
  rig.command(set_hvac(HvacMode::HEAT));
  rig.run(1000);
  rig.command(set_hvac(HvacMode::HEAT));
  rig.settle();
  CHECK(rig.problems == std::vector<std::string>{"Turn-on abandoned: Power not confirmed (07:00)"});
}

TEST_CASE("Asking for heat again after the Heater has come on is still the same turn-on") {
  Rig rig = off_rig();
  rig.heater.drop_next(Button::MODE, 100);
  rig.command({HvacMode::HEAT, Mode::HIGH_HEAT, {}});
  rig.run(10000);  // the third Mode press is on its way
  REQUIRE(rig.heater.presses(Button::MODE) == 3);
  rig.command(set_hvac(HvacMode::HEAT));
  rig.settle();
  CHECK(rig.problems == std::vector<std::string>{"Turn-on abandoned: Mode not confirmed (07:00)"});
}

TEST_CASE("An abandoned command is never picked up again") {
  Rig rig = on_rig(Mode::LOW_HEAT);
  rig.heater.drop_next(Button::MODE, 3);
  rig.command(set_preset(Mode::HIGH_HEAT));
  rig.settle();
  rig.settle();
  CHECK(rig.heater.mode() == Mode::LOW_HEAT);
  CHECK(rig.heater.sent().size() == 3);
}

TEST_CASE("Last Problem says when the clock isn't known") {
  Rig rig = off_rig();
  rig.controller.set_clock({});
  rig.heater.drop_next(Button::POWER, 100);
  rig.command(set_hvac(HvacMode::HEAT));
  rig.settle();
  CHECK(rig.problems == std::vector<std::string>{"Turn-on abandoned: Power not confirmed (time unknown)"});
}

// ---------------------------------------------------------------------------
// The off countdown
// ---------------------------------------------------------------------------

TEST_CASE("An Off isn't retried during its countdown") {
  Rig rig = on_rig();
  rig.command(set_hvac(HvacMode::OFF));
  rig.run(7000);
  CHECK(rig.shown().hvac_mode == HvacMode::HEAT);
  rig.settle();
  CHECK(rig.heater.sent().size() == 1);
  CHECK(rig.problems.empty());
}

TEST_CASE("A turn-on during the countdown waits for the Off to be confirmed") {
  Rig rig = on_rig();
  rig.command(set_hvac(HvacMode::OFF));
  rig.run(2000);
  rig.command(set_hvac(HvacMode::HEAT));
  rig.settle();
  CHECK(rig.heater.on());
  REQUIRE(rig.heater.sent().size() == 2);
  CHECK(rig.heater.sent()[1].ms - rig.heater.sent()[0].ms >= 12000);
  CHECK(rig.problems.empty());
}

TEST_CASE("A turn-off during a turn-on waits for the turn-on to show up") {
  Rig rig = off_rig();
  rig.command(set_hvac(HvacMode::HEAT));
  rig.run(100);
  rig.command(set_hvac(HvacMode::OFF));
  rig.settle();
  CHECK_FALSE(rig.heater.on());
  REQUIRE(rig.heater.sent().size() == 2);
  CHECK(rig.heater.sent()[1].ms - rig.heater.sent()[0].ms >= 1000);
  CHECK(rig.problems.empty());
}

// ---------------------------------------------------------------------------
// The Display always wins
// ---------------------------------------------------------------------------

TEST_CASE("A change at the Heater after a command is followed, not undone") {
  Rig rig = off_rig();
  rig.command({HvacMode::HEAT, Mode::HIGH_HEAT, 72});
  rig.settle();
  const size_t sent = rig.heater.sent().size();

  rig.heater.press_at_heater(Button::MODE, rig.now);  // Fan Only
  rig.settle();
  CHECK(rig.shown().hvac_mode == HvacMode::FAN_ONLY);
  rig.heater.press_at_heater(Button::POWER, rig.now);
  rig.settle();
  CHECK(rig.shown().hvac_mode == HvacMode::OFF);
  CHECK(rig.heater.sent().size() == sent);
  CHECK(rig.problems.empty());
}

TEST_CASE("Turning off at the Heater during a burst ends the command") {
  Rig rig = on_rig(Mode::LOW_HEAT, 68);
  rig.command(set_temperature(85));
  rig.run(1000);
  rig.heater.press_at_heater(Button::POWER, rig.now);
  rig.settle();
  CHECK_FALSE(rig.heater.on());
  CHECK(rig.heater.presses(Button::POWER) == 0);
  CHECK(rig.problems ==
        std::vector<std::string>{"Temperature change abandoned: Display changed at the Heater (07:00)"});
  CHECK(rig.shown().hvac_mode == HvacMode::OFF);
}

TEST_CASE("Turning off at the Heater during a turn-on ends the command") {
  Rig rig = off_rig();
  rig.command({HvacMode::HEAT, Mode::HIGH_HEAT, 72});
  rig.run(2500);  // lit, and now on the Mode step
  rig.heater.press_at_heater(Button::POWER, rig.now);
  rig.settle();
  CHECK_FALSE(rig.heater.on());
  CHECK(rig.heater.presses(Button::POWER) == 1);
  CHECK(rig.problems == std::vector<std::string>{"Turn-on abandoned: Display changed at the Heater (07:00)"});
}

TEST_CASE("A different Mode chosen at the Heater during a command is left alone") {
  Rig rig = on_rig(Mode::LOW_HEAT);
  rig.command(set_preset(Mode::HIGH_HEAT));
  rig.run(200);  // the press is on its way
  rig.heater.press_at_heater(Button::MODE, rig.now);  // on to Fan Only
  rig.settle();
  CHECK(rig.heater.mode() == Mode::FAN_ONLY);
  CHECK(rig.heater.presses(Button::MODE) == 1);
  CHECK(rig.problems == std::vector<std::string>{"Mode change abandoned: Display changed at the Heater (07:00)"});
}

TEST_CASE("A Set Temperature changed at the Heater during a burst is left alone") {
  Rig rig = on_rig(Mode::LOW_HEAT, 68);
  rig.command(set_temperature(72));
  rig.run(200);
  for (int i = 0; i < 10; i++)
    rig.heater.press_at_heater(Button::UP, rig.now);
  rig.settle();
  CHECK(rig.heater.set_temperature() > 72);
  CHECK(rig.heater.presses(Button::DOWN) == 0);
  CHECK(rig.problems ==
        std::vector<std::string>{"Temperature change abandoned: Display changed at the Heater (07:00)"});
}

TEST_CASE("A Mode changed at the Heater during a burst ends the command") {
  Rig rig = on_rig(Mode::LOW_HEAT, 68);
  rig.command(set_temperature(85));
  rig.run(1000);
  rig.heater.press_at_heater(Button::MODE, rig.now);
  rig.settle();
  CHECK(rig.heater.mode() == Mode::HIGH_HEAT);
  CHECK(rig.heater.set_temperature() < 85);
  CHECK(rig.problems ==
        std::vector<std::string>{"Temperature change abandoned: Display changed at the Heater (07:00)"});
}

TEST_CASE("A Set Temperature changed at the Heater during a Mode step ends the command") {
  Rig rig = on_rig(Mode::LOW_HEAT, 68);
  rig.command(set_hvac(HvacMode::FAN_ONLY));
  rig.run(200);
  rig.heater.press_at_heater(Button::UP, rig.now);
  rig.settle();
  CHECK(rig.heater.presses(Button::MODE) == 1);
  CHECK(rig.problems == std::vector<std::string>{"Mode change abandoned: Display changed at the Heater (07:00)"});
}

TEST_CASE("A Mode changed at the Heater during an Off's countdown ends the command") {
  Rig rig = on_rig(Mode::LOW_HEAT);
  rig.command(set_hvac(HvacMode::OFF));
  rig.run(3000);
  // Turned back on, then a different Mode, before the countdown is over
  rig.heater.press_at_heater(Button::POWER, rig.now);
  rig.heater.press_at_heater(Button::MODE, rig.now);
  rig.settle();
  CHECK(rig.heater.on());
  CHECK(rig.heater.presses(Button::POWER) == 1);
  CHECK(rig.problems == std::vector<std::string>{"Turn-off abandoned: Display changed at the Heater (07:00)"});
  CHECK(rig.shown().preset == Mode::HIGH_HEAT);
}

TEST_CASE("Turned back on at the Heater after our Off blanked the Display") {
  Rig rig = on_rig();
  rig.command(set_hvac(HvacMode::OFF));
  rig.run(10000);  // the countdown is over, the Off not yet confirmed
  REQUIRE_FALSE(rig.heater.display(rig.now).lit);
  rig.heater.press_at_heater(Button::POWER, rig.now);
  rig.settle();
  CHECK(rig.heater.on());
  CHECK(rig.heater.presses(Button::POWER) == 1);
  CHECK(rig.problems == std::vector<std::string>{"Turn-off abandoned: Display changed at the Heater (07:00)"});
}

// ---------------------------------------------------------------------------
// A Display that stops being read
// ---------------------------------------------------------------------------

TEST_CASE("A press is never retried without a reading taken since") {
  Rig rig = off_rig();
  rig.command(set_hvac(HvacMode::HEAT));
  rig.camera = false;
  rig.settle();
  CHECK(rig.heater.sent().size() == 1);
  CHECK(rig.problems == std::vector<std::string>{"Turn-on abandoned: Display not read (07:00)"});
}

TEST_CASE("No second Power press while the first one's result is unknown") {
  Rig rig = off_rig();
  rig.command(set_hvac(HvacMode::HEAT));
  rig.camera = false;
  rig.settle();
  // The last reading still says off
  rig.command(set_hvac(HvacMode::HEAT));
  rig.settle();
  CHECK(rig.heater.sent().size() == 1);

  // Once the Display is read again, commands work
  rig.camera = true;
  rig.run(3000);
  rig.command(set_hvac(HvacMode::OFF));
  rig.settle();
  CHECK_FALSE(rig.heater.on());
}

// ---------------------------------------------------------------------------
// Refusals and blocks
// ---------------------------------------------------------------------------

TEST_CASE("A command before the Display has been read is blocked") {
  Rig rig;
  rig.command(set_hvac(HvacMode::HEAT));
  rig.settle();
  CHECK(rig.heater.sent().empty());
  CHECK(rig.problems == std::vector<std::string>{"Command blocked: Display unreadable (07:00)"});
}

TEST_CASE("A call that sets none of the entity's settings does nothing") {
  Rig rig = off_rig();
  rig.command({});
  rig.settle();
  CHECK(rig.heater.sent().empty());
  CHECK(rig.problems.empty());
}

TEST_CASE("A preset or temperature while off is refused, and turns nothing on") {
  Rig rig = off_rig();
  rig.command(set_preset(Mode::HIGH_HEAT));
  rig.command(set_temperature(72));
  rig.settle();
  CHECK(rig.heater.sent().empty());
  CHECK(rig.problems == std::vector<std::string>{"Preset refused: Heater is off (07:00)",
                                                 "Temperature change refused: Heater is off (07:00)"});
}

TEST_CASE("A preset or temperature in Fan Only is refused") {
  Rig rig = on_rig(Mode::FAN_ONLY);
  rig.command(set_preset(Mode::HIGH_HEAT));
  rig.command(set_temperature(72));
  rig.settle();
  CHECK(rig.heater.sent().empty());
  CHECK(rig.problems == std::vector<std::string>{"Preset refused: Heater is in Fan Only (07:00)",
                                                 "Temperature change refused: Heater is in Fan Only (07:00)"});
}

TEST_CASE("Off or Fan Only sent with a temperature ignores the temperature") {
  Rig rig = on_rig(Mode::LOW_HEAT, 68);
  rig.command({HvacMode::FAN_ONLY, {}, 72});
  rig.settle();
  CHECK(rig.heater.mode() == Mode::FAN_ONLY);
  rig.command({HvacMode::OFF, {}, 72});
  rig.settle();
  CHECK_FALSE(rig.heater.on());
  CHECK(rig.heater.presses(Button::UP) == 0);
  CHECK(rig.problems.empty());
}
