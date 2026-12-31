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

TEST_CASE("While the Display is unreadable, the last state stays and the Shed Sensor Temperature is current") {
  Rig rig = on_rig(Mode::HIGH_HEAT, 72);
  rig.camera = false;
  rig.settle();
  CHECK(rig.shown().hvac_mode == HvacMode::HEAT);
  CHECK(rig.shown().preset == Mode::HIGH_HEAT);
  CHECK(rig.shown().target_temperature == 72);
  CHECK(rig.shown().current_temperature == 41.5f);
  // Changed at the Heater meanwhile: followed once the Display is readable again
  rig.heater.press_at_heater(Button::UP, rig.now);
  rig.settle();
  CHECK(rig.shown().target_temperature == 72);
  rig.camera = true;
  rig.settle();
  CHECK(rig.shown().target_temperature == 73);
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

TEST_CASE("Off to heat, High Heat, 72: Power, then the Heater Timer, then Mode, then Set Temperature") {
  Rig rig = off_rig();
  rig.command({HvacMode::HEAT, Mode::HIGH_HEAT, 72});
  rig.settle();

  CHECK(rig.heater.on());
  CHECK(rig.heater.mode() == Mode::HIGH_HEAT);
  CHECK(rig.heater.set_temperature() == 72);
  std::vector<Button> buttons;
  for (const auto &press : rig.heater.sent())
    buttons.push_back(press.button);
  // 10 h from 07:00 to Latest Off
  std::vector<Button> expected{Button::POWER, Button::TIMER};
  expected.insert(expected.end(), 10, Button::UP);
  expected.push_back(Button::MODE);
  expected.insert(expected.end(), 4, Button::UP);
  CHECK(buttons == expected);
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
  CHECK(rig.heater.presses(Button::POWER) == 1);
  CHECK(rig.heater.presses(Button::MODE) == 0);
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
    CHECK(rig.heater.sent().size() == 17);
    rig.command(set_hvac(HvacMode::OFF));
    rig.settle();
    CHECK_FALSE(rig.heater.on());
    CHECK(rig.heater.sent().size() == 18);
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
  CHECK(rig.heater.sent().size() == 35);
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
  // Nothing after the step that failed: only the Heater Timer's + presses
  CHECK(rig.heater.presses(Button::UP) == 10);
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
  rig.run(20000);  // the third Mode press is on its way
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
  Rig rig = on_rig();
  rig.controller.set_clock({});
  rig.heater.drop_next(Button::POWER, 100);
  rig.command(set_hvac(HvacMode::OFF));
  rig.settle();
  CHECK(rig.problems == std::vector<std::string>{"Turn-off abandoned: Power not confirmed (time unknown)"});
}

// ---------------------------------------------------------------------------
// The off Countdown
// ---------------------------------------------------------------------------

TEST_CASE("An Off isn't retried during its countdown") {
  Rig rig = on_rig();
  rig.command(set_hvac(HvacMode::OFF));
  rig.run(9000);
  REQUIRE(rig.heater.display(rig.now).counting_down);
  rig.settle();
  CHECK(rig.heater.sent().size() == 1);
  CHECK(rig.problems.empty());
}

TEST_CASE("A Heater counting down after an Off shows as off, keeping its Set Temperature") {
  Rig rig = on_rig(Mode::HIGH_HEAT, 72);
  rig.command(set_hvac(HvacMode::OFF));
  rig.run(5000);
  REQUIRE(rig.heater.display(rig.now).counting_down);
  CHECK(rig.shown().hvac_mode == HvacMode::OFF);
  CHECK_FALSE(rig.shown().preset.has_value());
  CHECK(rig.shown().target_temperature == 72);
}

TEST_CASE("A Heater switched off at the Heater shows as off during its countdown") {
  Rig rig = on_rig();
  rig.heater.press_at_heater(Button::POWER, rig.now);
  rig.run(4000);
  REQUIRE(rig.heater.display(rig.now).counting_down);
  CHECK(rig.shown().hvac_mode == HvacMode::OFF);
  rig.settle();
  CHECK(rig.heater.sent().empty());
  CHECK(rig.problems.empty());
}

TEST_CASE("A turn-on during the Countdown waits for the Off to be confirmed") {
  Rig rig = on_rig();
  rig.command(set_hvac(HvacMode::OFF));
  rig.run(2000);
  rig.command(set_hvac(HvacMode::HEAT));
  rig.settle();
  CHECK(rig.heater.on());
  REQUIRE(rig.heater.presses(Button::POWER) == 2);
  CHECK(rig.heater.sent()[1].button == Button::POWER);
  CHECK(rig.heater.sent()[1].ms - rig.heater.sent()[0].ms >= HeaterController::OFF_CONFIRM_MS);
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

TEST_CASE("A Mode changed at the Heater during an Off's Countdown ends the command") {
  Rig rig = on_rig(Mode::LOW_HEAT);
  rig.command(set_hvac(HvacMode::OFF));
  rig.run(3000);
  // Turned back on, then a different Mode, before the Countdown is over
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
  // The Countdown is over and 2 blank frames have been read, but the Off is not yet confirmed
  rig.run(SimulatedHeater::COUNTDOWN_MS + 3000);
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
// Blind Off
// ---------------------------------------------------------------------------

// The Heater on, and the Display lit but unreadable, as when the camera has moved
static Rig unreadable_on_rig(Mode mode = Mode::HIGH_HEAT, int set_temperature = 72) {
  Rig rig = on_rig(mode, set_temperature);
  rig.camera = false;
  rig.settle();
  return rig;
}

TEST_CASE("Blind Off: an Off while the Display is unreadable and lit presses Power once and goes dark") {
  Rig rig = unreadable_on_rig();
  const uint32_t requested_ms = rig.now;
  rig.command(set_hvac(HvacMode::OFF));
  rig.settle();
  REQUIRE(rig.heater.sent().size() == 1);
  CHECK(rig.heater.sent()[0].button == Button::POWER);
  CHECK(rig.heater.sent()[0].ms - requested_ms >= HeaterController::BLIND_OFF_WAIT_MS);
  CHECK_FALSE(rig.heater.on());
  CHECK(rig.shown().hvac_mode == HvacMode::OFF);
  CHECK_FALSE(rig.shown().preset.has_value());
  CHECK(rig.problems.empty());
  // Once the Display is readable again, the entity follows it
  rig.camera = true;
  rig.settle();
  CHECK(rig.shown().hvac_mode == HvacMode::OFF);
  CHECK(rig.problems.empty());
}

TEST_CASE("Blind Off: a Display already counting down goes dark during the wait, so nothing is pressed") {
  Rig rig = unreadable_on_rig();
  rig.heater.press_at_heater(Button::POWER, rig.now);
  REQUIRE(rig.heater.display(rig.now).lit);
  rig.command(set_hvac(HvacMode::OFF));
  rig.settle();
  CHECK(rig.heater.sent().empty());
  CHECK_FALSE(rig.heater.on());
  CHECK(rig.shown().hvac_mode == HvacMode::OFF);
  CHECK(rig.problems.empty());
}

TEST_CASE("Blind Off: a Display still lit after the press abandons the Off, with no second press") {
  Rig rig = unreadable_on_rig();
  rig.heater.drop_next(Button::POWER, 100);
  rig.command(set_hvac(HvacMode::OFF));
  rig.settle();
  CHECK(rig.heater.presses(Button::POWER) == 1);
  CHECK(rig.heater.on());
  CHECK(rig.shown().hvac_mode == HvacMode::HEAT);
  CHECK(rig.problems == std::vector<std::string>{"Turn-off abandoned: Display stayed lit after the press (07:00)"});
}

TEST_CASE("Blind Off: with the Display not known to be lit, an Off is blocked") {
  Rig rig = unreadable_on_rig();
  rig.unclear_frames = 1000;
  rig.settle();
  REQUIRE(rig.stabiliser.readable() == false);
  REQUIRE_FALSE(rig.stabiliser.current_lit().has_value());
  rig.command(set_hvac(HvacMode::OFF));
  rig.settle();
  CHECK(rig.heater.sent().empty());
  CHECK(rig.problems == std::vector<std::string>{"Command blocked: Display unreadable (07:00)"});
}

TEST_CASE("Blind Off: when the last state read was off, an Off is blocked") {
  Rig rig = off_rig();
  rig.camera = false;
  rig.settle();
  rig.heater.press_at_heater(Button::POWER, rig.now);
  rig.settle();
  REQUIRE(rig.stabiliser.readable() == false);
  REQUIRE(rig.stabiliser.lit() == true);
  rig.command(set_hvac(HvacMode::OFF));
  rig.settle();
  CHECK(rig.heater.sent().empty());
  CHECK(rig.heater.on());
  CHECK(rig.problems == std::vector<std::string>{"Command blocked: Display unreadable (07:00)"});
}

TEST_CASE("Blind Off: a frame whose backlight can't be told doesn't count as the Display going dark") {
  Rig rig = unreadable_on_rig();
  rig.command(set_hvac(HvacMode::OFF));
  rig.run(3000);
  rig.unclear_frames = 2;
  rig.settle();
  CHECK(rig.heater.presses(Button::POWER) == 1);
  CHECK_FALSE(rig.heater.on());
}

TEST_CASE("Blind Off: with no frames arriving, nothing is pressed") {
  Rig rig = unreadable_on_rig();
  rig.frames = false;
  rig.settle();
  rig.command(set_hvac(HvacMode::OFF));
  rig.settle();
  CHECK(rig.heater.sent().empty());
  CHECK(rig.problems == std::vector<std::string>{"Command blocked: Display unreadable (07:00)"});
}

TEST_CASE("Blind Off: frames stopping during the wait abandon the Off with no press") {
  Rig rig = unreadable_on_rig();
  rig.command(set_hvac(HvacMode::OFF));
  rig.run(3000);
  rig.frames = false;
  rig.settle();
  CHECK(rig.heater.sent().empty());
  CHECK(rig.problems == std::vector<std::string>{"Turn-off abandoned: Display not read (07:00)"});
}

TEST_CASE("Blind Off: a Mode press still unconfirmed is dropped") {
  Rig rig = on_rig(Mode::HIGH_HEAT, 72);
  rig.command(set_preset(Mode::LOW_HEAT));
  rig.run(100);
  REQUIRE(rig.heater.presses(Button::MODE) == 1);
  rig.camera = false;
  rig.command(set_hvac(HvacMode::OFF));
  rig.settle();
  CHECK_FALSE(rig.heater.on());
  CHECK(rig.shown().hvac_mode == HvacMode::OFF);
  CHECK(rig.problems.empty());
}

TEST_CASE("Blind Off: Heat asked for after the press, once readable, is carried out after the Off") {
  Rig rig = unreadable_on_rig();
  rig.command(set_hvac(HvacMode::OFF));
  rig.run(HeaterController::BLIND_OFF_WAIT_MS + 1000);
  REQUIRE(rig.heater.presses(Button::POWER) == 1);
  rig.camera = true;
  rig.run(2000);
  rig.command(set_hvac(HvacMode::HEAT));
  rig.settle();
  CHECK(rig.heater.presses(Button::POWER) == 2);
  CHECK(rig.heater.on());
  CHECK(rig.shown().hvac_mode == HvacMode::HEAT);
  CHECK(rig.problems.empty());
}

TEST_CASE("Blind Off: a failed Off is reported as one, even with a later command waiting") {
  Rig rig = unreadable_on_rig();
  rig.heater.drop_next(Button::POWER, 100);
  rig.command(set_hvac(HvacMode::OFF));
  rig.run(HeaterController::BLIND_OFF_WAIT_MS + 1000);
  rig.camera = true;
  rig.run(2000);
  rig.command({HvacMode::HEAT, Mode::LOW_HEAT, {}});
  rig.settle();
  CHECK(rig.heater.presses(Button::POWER) == 1);
  CHECK(rig.heater.mode() == Mode::LOW_HEAT);
  CHECK(rig.problems == std::vector<std::string>{"Turn-off abandoned: Display stayed lit after the press (07:00)"});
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

TEST_CASE("While the Display is unreadable, a turn-on is blocked") {
  Rig rig = off_rig();
  rig.unclear_frames = 1000;
  rig.settle();
  rig.command(set_hvac(HvacMode::HEAT));
  rig.settle();
  CHECK(rig.heater.sent().empty());
  CHECK(rig.problems == std::vector<std::string>{"Command blocked: Display unreadable (07:00)"});
}

TEST_CASE("While the Display is unreadable, Mode, preset and Set Temperature are all still blocked") {
  Rig rig = on_rig(Mode::HIGH_HEAT, 72);
  rig.camera = false;
  rig.settle();
  const auto sent = rig.heater.sent().size();
  rig.command(set_preset(Mode::LOW_HEAT));
  rig.command(set_temperature(70));
  rig.command(set_hvac(HvacMode::FAN_ONLY));
  rig.command(set_hvac(HvacMode::HEAT));
  rig.settle();
  CHECK(rig.heater.sent().size() == sent);
  CHECK(rig.heater.on());
  CHECK(rig.problems == std::vector<std::string>{"Command blocked: Display unreadable (07:00)",
                                                 "Command blocked: Display unreadable (07:00)",
                                                 "Command blocked: Display unreadable (07:00)",
                                                 "Command blocked: Display unreadable (07:00)"});
}

TEST_CASE("A burst under way presses nothing once the Display is unreadable") {
  Rig rig = on_rig(Mode::LOW_HEAT, 68);
  // The last frame is about 6 s old, so the Display turns unreadable mid-burst
  rig.camera = false;
  rig.run(6000);
  rig.command(set_temperature(90));
  while (rig.stabiliser.readable() == true)
    rig.run(Rig::STEP_MS);
  const auto presses = rig.heater.presses(Button::UP);
  rig.settle();
  CHECK(rig.heater.presses(Button::UP) == presses);
  CHECK(rig.problems == std::vector<std::string>{"Temperature change abandoned: Display not read (07:00)"});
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

// ---------------------------------------------------------------------------
// The Heater Timer on a remote turn-on
// ---------------------------------------------------------------------------

static void at(Rig &rig, int hour, int minute) { rig.controller.set_clock(hour * 60 + minute); }

// Off, at this time of day
static Rig off_rig_at(int hour, int minute) {
  Rig rig = off_rig();
  at(rig, hour, minute);
  return rig;
}

TEST_CASE("A turn-on at 07:15 with Latest Off 17:00 sets a 9 h Heater Timer and confirms it") {
  Rig rig = off_rig_at(7, 15);
  rig.command(set_hvac(HvacMode::HEAT));
  rig.settle();
  CHECK(rig.heater.timer(rig.now) == 9);
  CHECK(rig.stabiliser.reading()->heater_timer == 9);
  CHECK(rig.heater.presses(Button::TIMER) == 1);
  CHECK(rig.heater.presses(Button::UP) == 9);
  CHECK(rig.heater.set_temperature() == 68);
  CHECK(rig.problems.empty());
  // Once confirmed, nothing more is sent
  const size_t sent = rig.heater.sent().size();
  rig.run(600000);
  CHECK(rig.heater.sent().size() == sent);
}

static const char *const TIMER_NOT_SET = "Turned off: Heater Timer could not be set (07:00)";

TEST_CASE("A Heater Timer that can't be confirmed after 2 retries switches the Heater off") {
  Rig rig = off_rig();
  // The Timer is started, but no + ever arrives to set it
  rig.heater.drop_next(Button::UP, 100);
  rig.command(set_hvac(HvacMode::HEAT));
  rig.settle();
  CHECK_FALSE(rig.heater.on());
  CHECK(rig.heater.presses(Button::TIMER) == 3);
  CHECK(rig.heater.presses(Button::POWER) == 2);
  CHECK(rig.shown().hvac_mode == HvacMode::OFF);
  CHECK(rig.problems == std::vector<std::string>{TIMER_NOT_SET});
}

TEST_CASE("A lost Timer press leaves the Set Temperature as it was") {
  Rig rig = off_rig();
  // So the + presses raise the Set Temperature instead
  rig.heater.drop_next(Button::TIMER, 100);
  rig.command(set_hvac(HvacMode::HEAT));
  rig.settle();
  CHECK_FALSE(rig.heater.on());
  CHECK(rig.heater.set_temperature() == 68);
  CHECK(rig.problems == std::vector<std::string>{TIMER_NOT_SET});
}

TEST_CASE("A lost Timer press leaves the Set Temperature as it was, whatever was asked for") {
  Rig rig = off_rig();
  rig.heater.drop_next(Button::TIMER, 100);
  rig.command({HvacMode::HEAT, Mode::HIGH_HEAT, 72});
  rig.settle();
  CHECK_FALSE(rig.heater.on());
  // Not left high for the next turn-on to restore
  CHECK(rig.heater.set_temperature() == 68);
}

TEST_CASE("A lost Timer press leaves the Set Temperature as it was, however the turn-on ends") {
  Rig rig = off_rig();
  rig.heater.drop_next(Button::TIMER);
  SUBCASE("The Mode step fails") {
    rig.heater.drop_next(Button::MODE, 100);
    rig.command({HvacMode::HEAT, Mode::HIGH_HEAT, 72});
    rig.settle();
    REQUIRE(rig.problems == std::vector<std::string>{"Turn-on abandoned: Mode not confirmed (07:00)"});
  }
  SUBCASE("A person changes the Mode") {
    rig.command(set_hvac(HvacMode::HEAT));
    while (rig.heater.presses(Button::UP) < 10)
      rig.run(100);
    rig.heater.press_at_heater(Button::MODE, rig.now);
    rig.settle();
    CHECK(rig.heater.mode() == Mode::HIGH_HEAT);
  }
  SUBCASE("Home Assistant turns it off, then on again") {
    rig.command(set_hvac(HvacMode::HEAT));
    while (rig.heater.presses(Button::UP) < 10)
      rig.run(100);
    rig.command(set_hvac(HvacMode::OFF));
    rig.settle();
    CHECK_FALSE(rig.heater.on());
    CHECK(rig.problems.empty());
    rig.command(set_hvac(HvacMode::HEAT));
    rig.settle();
  }
  CHECK(rig.heater.on());
  CHECK(rig.heater.timer(rig.now) == 10);
  CHECK(rig.heater.set_temperature() == 68);
}

TEST_CASE("A Set Temperature chosen after a lost Timer press is kept") {
  Rig rig = off_rig();
  rig.heater.drop_next(Button::TIMER);
  rig.command(set_hvac(HvacMode::HEAT));
  while (rig.heater.presses(Button::UP) < 10)
    rig.run(100);
  // Hands over to the person at the Heater
  rig.heater.press_at_heater(Button::MODE, rig.now);
  rig.run(4000);
  REQUIRE(rig.heater.set_temperature() == 78);
  SUBCASE("At the Heater") {
    for (int i = 0; i < 4; i++)
      rig.heater.press_at_heater(Button::DOWN, rig.now);
  }
  SUBCASE("In Home Assistant") { rig.command(set_temperature(74)); }
  rig.settle();
  CHECK(rig.heater.timer(rig.now) == 10);
  CHECK(rig.heater.set_temperature() == 74);
}

TEST_CASE("A Heater Timer set too short is cancelled and set again") {
  Rig rig = off_rig();
  rig.heater.drop_next(Button::UP);
  rig.command(set_hvac(HvacMode::HEAT));
  rig.settle();
  CHECK(rig.heater.on());
  CHECK(rig.heater.timer(rig.now) == 10);
  // Set, two to cancel, set
  CHECK(rig.heater.presses(Button::TIMER) == 4);
  CHECK(rig.heater.set_temperature() == 68);
  CHECK(rig.problems.empty());
}

TEST_CASE("A lost Timer press during a cancel is retried") {
  Rig rig = off_rig();
  rig.heater.drop_next(Button::UP);
  rig.command(set_hvac(HvacMode::HEAT));
  while (rig.heater.presses(Button::TIMER) < 1)
    rig.run(100);
  SUBCASE("The first cancel press is lost") { rig.heater.drop_next(Button::TIMER); }
  SUBCASE("The second cancel press is lost") {
    while (rig.heater.presses(Button::TIMER) < 2)
      rig.run(100);
    rig.heater.drop_next(Button::TIMER);
  }
  SUBCASE("Both cancel presses are lost") { rig.heater.drop_next(Button::TIMER, 2); }
  rig.settle();
  CHECK(rig.heater.on());
  CHECK(rig.heater.timer(rig.now) == 10);
  // Set, a cancel that failed, a cancel that worked, set
  CHECK(rig.heater.presses(Button::TIMER) == 6);
  CHECK(rig.heater.set_temperature() == 68);
  CHECK(rig.problems.empty());
}

TEST_CASE("A Set Temperature change made at the Heater during a cancel is kept") {
  Rig rig = off_rig();
  rig.heater.drop_next(Button::UP);
  rig.command(set_hvac(HvacMode::HEAT));
  // Wait for the two Timer presses that cancel the too-short Heater Timer
  while (rig.heater.presses(Button::TIMER) < 3)
    rig.run(100);
  rig.heater.press_at_heater(Button::UP, rig.now);
  rig.settle();
  CHECK(rig.heater.on());
  CHECK(rig.heater.timer(rig.now) == 10);
  CHECK(rig.heater.set_temperature() == 69);
}

TEST_CASE("A turn-off while the Heater Timer is being set is sent at once") {
  Rig rig = off_rig();
  rig.command(set_hvac(HvacMode::HEAT));
  rig.run(2500);
  REQUIRE(rig.heater.presses(Button::TIMER) == 1);
  rig.command(set_hvac(HvacMode::OFF));
  rig.run(100);
  CHECK(rig.heater.presses(Button::POWER) == 2);
  rig.settle();
  CHECK_FALSE(rig.heater.on());
  CHECK(rig.heater.presses(Button::TIMER) == 1);
  CHECK(rig.problems.empty());
}

TEST_CASE("Heat asked for while the device is switching off for want of a Heater Timer tries again") {
  Rig rig = off_rig();
  rig.heater.drop_next(Button::UP, 100);
  rig.command(set_hvac(HvacMode::HEAT));
  while (rig.problems.empty())
    rig.run(100);
  REQUIRE(rig.heater.presses(Button::TIMER) == 3);
  rig.command(set_hvac(HvacMode::HEAT));
  rig.settle();
  CHECK(rig.heater.presses(Button::TIMER) > 3);
  // It never runs without its Heater Timer
  CHECK_FALSE(rig.heater.on());
}

TEST_CASE("A Display not read while the Heater Timer is being set is waited for, not pressed at blind") {
  Rig rig = off_rig();
  rig.command(set_hvac(HvacMode::HEAT));
  rig.run(2500);
  REQUIRE(rig.heater.presses(Button::TIMER) == 1);
  rig.camera = false;
  rig.settle();
  CHECK(rig.heater.presses(Button::TIMER) == 1);
  CHECK(rig.problems == std::vector<std::string>{"Turn-on abandoned: Display not read (07:00)"});
  rig.camera = true;
  rig.settle();
  CHECK(rig.heater.timer(rig.now) == 10);
}

// ---------------------------------------------------------------------------
// Off at Latest Off
// ---------------------------------------------------------------------------

// Turned on by Home Assistant at 07:15, and settled
static Rig heating_rig() {
  Rig rig = off_rig_at(7, 15);
  rig.command(set_hvac(HvacMode::HEAT));
  rig.settle();
  return rig;
}

TEST_CASE("Off is sent at Latest Off, and not before") {
  Rig rig = heating_rig();
  at(rig, 16, 59);
  rig.settle();
  CHECK(rig.heater.on());
  at(rig, 17, 0);
  rig.settle();
  CHECK_FALSE(rig.heater.on());
  CHECK(rig.heater.presses(Button::POWER) == 2);
  CHECK(rig.shown().hvac_mode == HvacMode::OFF);
  // It's what was meant to happen
  CHECK(rig.problems.empty());
}

TEST_CASE("A Latest Off changed in Home Assistant is the one acted on") {
  Rig rig = heating_rig();
  rig.controller.set_latest_off(12 * 60 + 30);
  at(rig, 12, 30);
  rig.settle();
  CHECK_FALSE(rig.heater.on());
}

TEST_CASE("The Off at Latest Off takes over from a command in progress") {
  Rig rig = heating_rig();
  at(rig, 16, 59);
  rig.command(set_temperature(90));
  rig.run(1000);
  at(rig, 17, 0);
  rig.settle();
  CHECK_FALSE(rig.heater.on());
}

TEST_CASE("The Off at Latest Off is retried, then abandoned for good") {
  Rig rig = heating_rig();
  rig.heater.drop_next(Button::POWER, 100);
  at(rig, 17, 0);
  rig.run(300000);
  CHECK(rig.heater.presses(Button::POWER) == 4);
  CHECK(rig.problems == std::vector<std::string>{"Turn-off abandoned: Power not confirmed (17:00)"});
}

TEST_CASE("A change at the Heater doesn't stop the Off at Latest Off") {
  Rig rig = heating_rig();
  at(rig, 17, 0);
  rig.heater.drop_next(Button::POWER);
  rig.run(HeaterController::OFF_CONFIRM_MS + 1000);
  REQUIRE(rig.heater.presses(Button::POWER) == 2);
  rig.heater.press_at_heater(Button::MODE, rig.now);
  rig.settle();
  CHECK_FALSE(rig.heater.on());
  CHECK(rig.problems.empty());
}

TEST_CASE("A Heater switched off just before Latest Off isn't toggled back on") {
  // The Countdown is still lit
  Rig rig = heating_rig();
  at(rig, 16, 59);
  rig.run(3000);
  rig.heater.press_at_heater(Button::POWER, rig.now);
  at(rig, 17, 0);
  rig.settle();
  CHECK_FALSE(rig.heater.on());
  CHECK(rig.heater.presses(Button::POWER) == 1);
  CHECK(rig.problems.empty());
}

TEST_CASE("A Heater whose Heater Timer runs out around Latest Off isn't toggled back on") {
  // Turned on this long after 07:00, its 10 h end just after 17:00
  for (uint32_t second = 0; second < 60; second++) {
    CAPTURE(second);
    Rig rig = off_rig();
    const uint32_t latest_off_ms = rig.now - second * 1000 + 10 * SimulatedHeater::HOUR_MS;
    rig.command(set_hvac(HvacMode::HEAT));
    rig.settle();
    REQUIRE(rig.heater.timer(rig.now) == 10);
    // Nothing happens during the day, so skip to its last minute
    rig.now = latest_off_ms - 60000;
    at(rig, 16, 59);
    rig.run(60000);
    at(rig, 17, 0);
    bool went_off = false;
    bool came_back_on = false;
    for (int step = 0; step < 2000; step++) {
      rig.run(100);
      came_back_on |= went_off && rig.heater.on();
      went_off |= !rig.heater.on();
    }
    CHECK(went_off);
    CHECK_FALSE(came_back_on);
    CHECK(rig.problems.empty());
  }
}

TEST_CASE("Heater Timer digits that come and go don't hold up the Off at Latest Off") {
  Rig rig = heating_rig();
  at(rig, 17, 0);
  DisplayReading reading = *rig.stabiliser.reading();
  bool pressed = false;
  for (int second = 0; second < 200 && !pressed; second++) {
    rig.now += 1000;
    reading.heater_timer = second / 5 % 2 == 0 ? std::optional<int>(1) : std::nullopt;
    rig.controller.on_reading(reading, rig.now);
    pressed = rig.controller.tick(rig.now) == Button::POWER;
  }
  CHECK(pressed);
}

// ---------------------------------------------------------------------------
// Turn-ons at the Heater
// ---------------------------------------------------------------------------

TEST_CASE("At Latest Off, a Display unreadable and lit is switched off with a Blind Off") {
  Rig rig = heating_rig();
  rig.camera = false;
  rig.settle();
  REQUIRE(rig.stabiliser.readable() == false);
  const size_t sent = rig.heater.sent().size();
  at(rig, 17, 0);
  rig.run(HeaterController::LAST_HOUR_OFF_AFTER_MS);
  CHECK(rig.heater.sent().size() == sent);
  rig.settle();
  CHECK_FALSE(rig.heater.on());
  REQUIRE(rig.heater.sent().size() == sent + 1);
  CHECK(rig.heater.sent().back().button == Button::POWER);
  CHECK(rig.shown().hvac_mode == HvacMode::OFF);
  CHECK(rig.problems.empty());
  rig.camera = true;
  rig.settle();
  CHECK_FALSE(rig.heater.on());
  CHECK(rig.problems.empty());
}

TEST_CASE("At Latest Off, a Blind Off whose Display stays lit is abandoned with no retry") {
  Rig rig = heating_rig();
  rig.camera = false;
  rig.settle();
  const size_t sent = rig.heater.sent().size();
  rig.heater.drop_next(Button::POWER, 100);
  at(rig, 17, 0);
  rig.settle();
  rig.settle();
  REQUIRE(rig.heater.sent().size() == sent + 1);
  CHECK(rig.heater.sent().back().button == Button::POWER);
  CHECK(rig.heater.on());
  CHECK(rig.shown().hvac_mode == HvacMode::HEAT);
  CHECK(rig.problems == std::vector<std::string>{"Turn-off abandoned: Display stayed lit after the press (17:00)"});
}

TEST_CASE("An Off from Home Assistant during a Blind Off at Latest Off doesn't earn a second press") {
  Rig rig = heating_rig();
  rig.camera = false;
  rig.settle();
  const size_t sent = rig.heater.sent().size();
  rig.heater.drop_next(Button::POWER, 100);
  at(rig, 17, 0);
  // Into the device's own wait
  rig.run(HeaterController::LAST_HOUR_OFF_AFTER_MS + 3000);
  rig.command(set_hvac(HvacMode::OFF));
  rig.settle();
  rig.settle();
  CHECK(rig.heater.sent().size() == sent + 1);
  CHECK(rig.problems == std::vector<std::string>{"Turn-off abandoned: Display stayed lit after the press (17:00)"});
}

TEST_CASE("At Latest Off, a Blind Off that failed is tried again at the next day's Latest Off") {
  Rig rig = heating_rig();
  rig.camera = false;
  rig.settle();
  rig.heater.drop_next(Button::POWER, 1);
  at(rig, 17, 0);
  rig.settle();
  rig.settle();
  REQUIRE(rig.heater.on());
  at(rig, 6, 0);
  rig.settle();
  at(rig, 17, 0);
  rig.settle();
  rig.settle();
  CHECK_FALSE(rig.heater.on());
}

TEST_CASE("A Heater Timer running out around Latest Off isn't toggled back on by a Blind Off") {
  // Turned on this long after 07:00, its 10 h end just after 17:00
  for (uint32_t second = 0; second < 60; second++) {
    CAPTURE(second);
    Rig rig = off_rig();
    const uint32_t latest_off_ms = rig.now - second * 1000 + 10 * SimulatedHeater::HOUR_MS;
    rig.command(set_hvac(HvacMode::HEAT));
    rig.settle();
    REQUIRE(rig.heater.timer(rig.now) == 10);
    rig.camera = false;
    rig.settle();
    // Nothing happens during the day, so skip to its last minute
    rig.now = latest_off_ms - 60000;
    at(rig, 16, 59);
    rig.run(60000);
    at(rig, 17, 0);
    bool went_off = false;
    bool came_back_on = false;
    for (int step = 0; step < 2000; step++) {
      rig.run(100);
      came_back_on |= went_off && rig.heater.on();
      went_off |= !rig.heater.on();
    }
    CHECK(went_off);
    CHECK_FALSE(came_back_on);
    CHECK(rig.problems.empty());
  }
}

TEST_CASE("A turn-on at the Heater outside the window is switched off") {
  struct Time {
    int hour, minute;
    const char *shown;
  };
  for (const Time time : {Time{5, 59, "05:59"}, Time{17, 0, "17:00"}, Time{23, 30, "23:30"}}) {
    CAPTURE(time.shown);
    Rig rig = off_rig_at(time.hour, time.minute);
    rig.heater.press_at_heater(Button::POWER, rig.now);
    rig.settle();
    CHECK_FALSE(rig.heater.on());
    CHECK(rig.heater.presses(Button::POWER) == 1);
    CHECK(rig.heater.presses(Button::TIMER) == 0);
    CHECK(rig.problems == std::vector<std::string>{
                              std::string("Turned off: turned on at the Heater outside the window (") + time.shown +
                              ")"});
  }
}

TEST_CASE("A Heater switched off at the Heater outside the window isn't pressed on during its countdown") {
  for (uint32_t off_after_ms : {1000u, 5000u, 8000u, 12000u}) {
    CAPTURE(off_after_ms);
    Rig rig = off_rig_at(17, 30);
    rig.heater.press_at_heater(Button::POWER, rig.now);
    rig.run(off_after_ms);
    rig.heater.press_at_heater(Button::POWER, rig.now);
    rig.settle();
    CHECK_FALSE(rig.heater.on());
    CHECK(rig.heater.presses(Button::POWER) == 0);
  }
}

TEST_CASE("A Heater found on outside the window after a restart isn't blamed on a person") {
  Rig rig;
  at(rig, 17, 1);
  rig.heater.press_at_heater(Button::POWER, 0);
  rig.settle();
  CHECK_FALSE(rig.heater.on());
  CHECK(rig.problems ==
        std::vector<std::string>{"Turned off: found on outside the window after a restart (17:01)"});
}

TEST_CASE("The window starts at the Earliest On set in Home Assistant") {
  Rig rig = off_rig_at(7, 0);
  rig.controller.set_earliest_on(8 * 60);
  rig.heater.press_at_heater(Button::POWER, rig.now);
  rig.settle();
  CHECK_FALSE(rig.heater.on());
}

TEST_CASE("A turn-on at the Heater inside the window gets a Heater Timer up to Latest Off") {
  Rig rig = off_rig_at(13, 30);
  rig.heater.press_at_heater(Button::POWER, rig.now);
  rig.settle();
  CHECK(rig.heater.on());
  CHECK(rig.heater.timer(rig.now) == 3);
  CHECK(rig.problems.empty());
}

TEST_CASE("A Heater Timer set by a person is left alone") {
  Rig rig = off_rig();
  rig.heater.press_at_heater(Button::POWER, rig.now);
  rig.run(4000);
  // Set a few seconds after turning on
  rig.heater.press_at_heater(Button::TIMER, rig.now);
  for (int i = 0; i < 2; i++) {
    rig.run(2000);
    rig.heater.press_at_heater(Button::UP, rig.now);
  }
  rig.settle();
  CHECK(rig.heater.timer(rig.now) == 2);
  CHECK(rig.heater.sent().empty());
}

TEST_CASE("A Heater Timer isn't topped up once it has been set") {
  Rig rig = off_rig();
  rig.heater.press_at_heater(Button::POWER, rig.now);
  rig.settle();
  REQUIRE(rig.heater.timer(rig.now) == 10);
  // Cancelled by a person later on
  rig.heater.press_at_heater(Button::TIMER, rig.now);
  rig.heater.press_at_heater(Button::TIMER, rig.now + 300);
  rig.settle();
  CHECK_FALSE(rig.heater.timer(rig.now).has_value());
}

TEST_CASE("In the last hour, a turn-on at the Heater gets the shortest Heater Timer there is") {
  Rig rig = off_rig_at(16, 30);
  rig.heater.press_at_heater(Button::POWER, rig.now);
  rig.settle();
  CHECK(rig.heater.timer(rig.now) == 1);
}

TEST_CASE("A Heater that can't be given a Heater Timer at the Heater is switched off") {
  Rig rig = off_rig();
  rig.heater.drop_next(Button::UP, 100);
  rig.heater.press_at_heater(Button::POWER, rig.now);
  rig.run(200000);
  CHECK_FALSE(rig.heater.on());
  CHECK(rig.problems == std::vector<std::string>{TIMER_NOT_SET});
}

TEST_CASE("Switching off for want of a Heater Timer is retried, then abandoned for good") {
  Rig rig = off_rig();
  rig.heater.press_at_heater(Button::POWER, rig.now);
  rig.heater.drop_next(Button::UP, 100);
  rig.heater.drop_next(Button::POWER, 100);
  rig.run(400000);
  CHECK(rig.heater.presses(Button::TIMER) == 3);
  CHECK(rig.heater.presses(Button::POWER) == 3);
  CHECK(rig.problems == std::vector<std::string>{TIMER_NOT_SET, "Turn-off abandoned: Power not confirmed (07:00)"});
}

// ---------------------------------------------------------------------------
// Refused turn-ons
// ---------------------------------------------------------------------------

// A turn-on from Home Assistant that sends nothing and leaves the entity off
static void check_refused(Rig &rig, const std::string &problem) {
  rig.command({HvacMode::HEAT, Mode::HIGH_HEAT, 72});
  rig.settle();
  CHECK(rig.heater.sent().empty());
  CHECK(rig.shown().hvac_mode == HvacMode::OFF);
  CHECK(rig.problems == std::vector<std::string>{problem});
}

TEST_CASE("A turn-on before Earliest On is refused") {
  Rig rig = off_rig_at(5, 59);
  check_refused(rig, "Turn-on refused: before Earliest On (05:59)");
}

TEST_CASE("A turn-on after Latest Off is refused") {
  Rig rig = off_rig_at(17, 0);
  check_refused(rig, "Turn-on refused: after Latest Off (17:00)");
}

TEST_CASE("A turn-on within 1 h of Latest Off is refused") {
  Rig rig = off_rig_at(16, 1);
  check_refused(rig, "Turn-on refused: less than 1 h before Latest Off (16:01)");
}

TEST_CASE("Fan Only is a turn-on like any other") {
  Rig rig = off_rig_at(18, 0);
  rig.command(set_hvac(HvacMode::FAN_ONLY));
  rig.settle();
  CHECK(rig.heater.sent().empty());
  CHECK(rig.problems == std::vector<std::string>{"Turn-on refused: after Latest Off (18:00)"});
}

TEST_CASE("A turn-on is allowed at Earliest On, and 1 h before Latest Off") {
  for (const int minute : {6 * 60, 16 * 60}) {
    CAPTURE(minute);
    Rig rig = off_rig_at(0, minute);
    rig.command(set_hvac(HvacMode::HEAT));
    rig.settle();
    CHECK(rig.heater.on());
    CHECK(rig.problems.empty());
  }
}

TEST_CASE("No Heater Timer is set for more than 12 h") {
  Rig rig = off_rig_at(7, 0);
  rig.controller.set_latest_off(23 * 60);
  rig.command(set_hvac(HvacMode::HEAT));
  rig.settle();
  CHECK(rig.heater.timer(rig.now) == 12);
}

TEST_CASE("A turn-on before the clock has synced is refused") {
  Rig rig = off_rig();
  rig.controller.set_clock({});
  check_refused(rig, "Turn-on refused: Clock not synced (time unknown)");
}

TEST_CASE("The Display is followed before the clock syncs, and the window holds once it has") {
  Rig rig = off_rig();
  rig.controller.set_clock({});
  rig.heater.press_at_heater(Button::POWER, rig.now);
  rig.settle();
  CHECK(rig.shown().hvac_mode == HvacMode::HEAT);
  CHECK(rig.heater.sent().empty());
  at(rig, 20, 0);
  rig.settle();
  CHECK_FALSE(rig.heater.on());
  CHECK(rig.problems ==
        std::vector<std::string>{"Turned off: turned on at the Heater outside the window (20:00)"});
}

TEST_CASE("A Heater turned on at the Heater before the clock syncs gets its Heater Timer once it has") {
  Rig rig = off_rig();
  rig.controller.set_clock({});
  rig.heater.press_at_heater(Button::POWER, rig.now);
  rig.settle();
  at(rig, 9, 0);
  rig.settle();
  CHECK(rig.heater.timer(rig.now) == 8);
}

TEST_CASE("A turn-on during an Off's Countdown is still refused after Latest Off") {
  Rig rig = heating_rig();
  at(rig, 17, 30);
  rig.command(set_hvac(HvacMode::OFF));
  rig.run(2000);
  rig.command(set_hvac(HvacMode::HEAT));
  rig.settle();
  CHECK_FALSE(rig.heater.on());
  CHECK(rig.heater.presses(Button::POWER) == 2);
  CHECK(rig.problems == std::vector<std::string>{"Turn-on refused: after Latest Off (17:30)"});
}

TEST_CASE("A turn-on still waiting to be sent at Latest Off is refused") {
  Rig rig = heating_rig();
  at(rig, 15, 0);
  rig.command(set_hvac(HvacMode::OFF));
  rig.run(2000);
  rig.command(set_hvac(HvacMode::HEAT));
  at(rig, 17, 0);
  rig.settle();
  CHECK_FALSE(rig.heater.on());
  CHECK(rig.heater.presses(Button::POWER) == 2);
  CHECK(rig.problems == std::vector<std::string>{"Turn-on refused: after Latest Off (17:00)"});
}

TEST_CASE("Turn-off is never refused") {
  Rig rig = on_rig();
  rig.controller.set_clock({});
  rig.command(set_hvac(HvacMode::OFF));
  rig.settle();
  CHECK_FALSE(rig.heater.on());
  CHECK(rig.problems.empty());
}

TEST_CASE("A problem the device notes, such as a realignment, is recorded in Last Problem with its time") {
  HeaterController controller;
  controller.set_clock(14 * 60 + 2);
  controller.note_problem("Realigned: offset +6, \u22123");
  CHECK(controller.take_problem() == std::optional<std::string>("Realigned: offset +6, \u22123 (14:02)"));
  CHECK_FALSE(controller.take_problem().has_value());
}
