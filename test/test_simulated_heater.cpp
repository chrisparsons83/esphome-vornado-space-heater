#include "doctest.h"

#include "simulated_heater.h"

using namespace esphome::vornado_heater;

// A Heater that has just been turned on, in Low Heat at 68
static SimulatedHeater turned_on() {
  SimulatedHeater heater;
  heater.press(Button::POWER, 0);
  return heater;
}

TEST_CASE("Simulated heater: Power toggles") {
  SimulatedHeater heater;
  CHECK_FALSE(heater.display(0).lit);
  heater.press(Button::POWER, 1000);
  CHECK(heater.on());
  CHECK(heater.display(1000).lit);
  heater.press(Button::POWER, 2000);
  CHECK_FALSE(heater.on());
}

TEST_CASE("Simulated heater: Mode cycles Low Heat, High Heat, Fan Only") {
  SimulatedHeater heater = turned_on();
  CHECK(heater.display(0).mode == Mode::LOW_HEAT);
  heater.press(Button::MODE, 1000);
  CHECK(heater.display(1000).mode == Mode::HIGH_HEAT);
  heater.press(Button::MODE, 2000);
  CHECK(heater.display(2000).mode == Mode::FAN_ONLY);
  CHECK_FALSE(heater.display(2000).set_temperature.has_value());
  heater.press(Button::MODE, 3000);
  CHECK(heater.display(3000).mode == Mode::LOW_HEAT);
  CHECK(heater.display(3000).set_temperature == 68);
}

TEST_CASE("Simulated heater: + and − step the Set Temperature between 60 and 90") {
  SimulatedHeater heater = turned_on();
  heater.press(Button::UP, 0);
  CHECK(heater.display(0).set_temperature == 69);
  heater.press(Button::DOWN, 0);
  CHECK(heater.display(0).set_temperature == 68);
  for (int i = 0; i < 40; i++)
    heater.press(Button::UP, 0);
  CHECK(heater.display(0).set_temperature == 90);
  for (int i = 0; i < 40; i++)
    heater.press(Button::DOWN, 0);
  CHECK(heater.display(0).set_temperature == 60);
}

TEST_CASE("Simulated heater: the Display shows only a Countdown for 10 s after Off") {
  SimulatedHeater heater = turned_on();
  heater.press(Button::POWER, 10000);
  const DisplayReading counting = heater.display(19999);
  CHECK(counting.lit);
  CHECK(counting.counting_down);
  CHECK_FALSE(counting.display_temperature.has_value());
  CHECK_FALSE(counting.set_temperature.has_value());
  CHECK_FALSE(counting.mode.has_value());
  CHECK_FALSE(counting.heater_timer.has_value());
  CHECK_FALSE(heater.display(20000).lit);
  CHECK_FALSE(heater.display(20000).counting_down);
}

TEST_CASE("Simulated heater: a Heater that is on is not counting down") {
  CHECK_FALSE(turned_on().display(0).counting_down);
}

TEST_CASE("Simulated heater: turning on restores the last Mode and Set Temperature") {
  SimulatedHeater heater = turned_on();
  heater.press(Button::MODE, 0);
  heater.press(Button::UP, 0);
  heater.press(Button::POWER, 1000);
  // Nothing but Power works once it's off
  heater.press(Button::MODE, 20000);
  heater.press(Button::UP, 20000);
  heater.press(Button::POWER, 30000);
  CHECK(heater.display(30000).mode == Mode::HIGH_HEAT);
  CHECK(heater.display(30000).set_temperature == 69);
}

TEST_CASE("Simulated heater: a dropped press does nothing") {
  SimulatedHeater heater = turned_on();
  heater.drop_next(Button::UP);
  heater.press(Button::UP, 0);
  CHECK(heater.display(0).set_temperature == 68);
  heater.press(Button::UP, 0);
  CHECK(heater.display(0).set_temperature == 69);
}

TEST_CASE("Simulated heater: a press at the heater works like one over IR") {
  SimulatedHeater heater = turned_on();
  heater.press_at_heater(Button::MODE, 0);
  CHECK(heater.display(0).mode == Mode::HIGH_HEAT);
  // Only the device's presses are counted
  CHECK(heater.presses(Button::MODE) == 0);
  CHECK(heater.presses(Button::POWER) == 1);
}

// Presses Timer, then + once per hour
static void set_timer(SimulatedHeater &heater, int hours, uint32_t now_ms) {
  heater.press(Button::TIMER, now_ms);
  for (int i = 0; i < hours; i++)
    heater.press(Button::UP, now_ms);
}

TEST_CASE("Simulated heater: Timer shows a flashing 0, and + and − adjust it") {
  SimulatedHeater heater = turned_on();
  CHECK_FALSE(heater.display(0).heater_timer.has_value());
  heater.press(Button::TIMER, 1000);
  CHECK(heater.display(1000).heater_timer == 0);
  CHECK_FALSE(heater.display(1500).heater_timer.has_value());
  CHECK(heater.display(2000).heater_timer == 0);
  heater.press(Button::UP, 2000);
  heater.press(Button::UP, 2000);
  heater.press(Button::DOWN, 2000);
  CHECK(heater.display(2000).heater_timer == 1);
  // They adjust the timer, not the Set Temperature
  CHECK(heater.display(2000).set_temperature == 68);
}

TEST_CASE("Simulated heater: the Heater Timer locks in 5 s after the last press") {
  SimulatedHeater heater = turned_on();
  set_timer(heater, 9, 1000);
  CHECK_FALSE(heater.timer(5999).has_value());
  CHECK(heater.timer(6000) == 9);
  // Steady from then on, and + changes the Set Temperature again
  CHECK(heater.display(6500).heater_timer == 9);
  heater.press(Button::UP, 7000);
  CHECK(heater.display(7000).set_temperature == 69);
  CHECK(heater.display(7000).heater_timer == 9);
}

TEST_CASE("Simulated heater: a Heater Timer left at 0 isn't set") {
  SimulatedHeater heater = turned_on();
  heater.press(Button::TIMER, 0);
  CHECK_FALSE(heater.display(5000).heater_timer.has_value());
  CHECK_FALSE(heater.timer(5000).has_value());
}

TEST_CASE("Simulated heater: with no Heater Timer, each Timer press adds an hour, wrapping at 12") {
  SimulatedHeater heater = turned_on();
  heater.press(Button::TIMER, 1000);
  CHECK(heater.display(1000).heater_timer == 0);
  heater.press(Button::TIMER, 2000);
  CHECK(heater.display(2000).heater_timer == 1);
  heater.press(Button::TIMER, 3000);
  CHECK(heater.display(3000).heater_timer == 2);
  heater.press(Button::TIMER, 4000);
  CHECK(heater.display(4000).heater_timer == 3);
  for (int i = 0; i < 9; i++)
    heater.press(Button::TIMER, 4000);
  CHECK(heater.display(4000).heater_timer == 12);
  heater.press(Button::TIMER, 4000);
  CHECK(heater.display(4000).heater_timer == 0);
  // At 0 it locks in as no Heater Timer
  CHECK_FALSE(heater.timer(9000).has_value());
}

TEST_CASE("Simulated heater: + and − on a Heater Timer being set wrap at 0 and 12") {
  SimulatedHeater heater = turned_on();
  heater.press(Button::TIMER, 1000);
  heater.press(Button::DOWN, 1000);
  CHECK(heater.display(1000).heater_timer == 12);
  heater.press(Button::UP, 1000);
  CHECK(heater.display(1000).heater_timer == 0);
  heater.press(Button::DOWN, 1000);
  heater.press(Button::TIMER, 1000);
  CHECK(heater.display(1000).heater_timer == 0);
  CHECK(heater.display(1000).set_temperature == 68);
}

TEST_CASE("Simulated heater: Timer while one runs opens it for changing, and left alone it stays") {
  SimulatedHeater heater = turned_on();
  set_timer(heater, 3, 0);
  heater.press(Button::TIMER, 10000);
  // It opens with the current hours flashing
  CHECK(heater.display(10000).heater_timer == 3);
  CHECK_FALSE(heater.display(10500).heater_timer.has_value());
  // Left alone it locks in again as it was
  CHECK(heater.timer(15000) == 3);
  CHECK(heater.display(15000).heater_timer == 3);
  // The countdown carries on unchanged (assumed)
  const uint32_t hour = SimulatedHeater::HOUR_MS;
  heater.advance(5000 + 3 * hour - 1);
  CHECK(heater.on());
  heater.advance(5000 + 3 * hour);
  CHECK_FALSE(heater.on());
}

TEST_CASE("Simulated heater: + and − adjust a running Heater Timer opened for changing") {
  SimulatedHeater heater = turned_on();
  set_timer(heater, 3, 0);
  heater.press(Button::TIMER, 10000);
  heater.press(Button::UP, 10000);
  heater.press(Button::UP, 10000);
  heater.press(Button::DOWN, 10000);
  CHECK(heater.display(10000).heater_timer == 4);
  CHECK(heater.display(10000).set_temperature == 68);
  CHECK(heater.timer(15000) == 4);
}

TEST_CASE("Simulated heater: a second Timer press cancels a running Heater Timer opened for changing") {
  SimulatedHeater heater = turned_on();
  set_timer(heater, 3, 0);
  heater.press(Button::TIMER, 10000);
  heater.press(Button::UP, 10000);
  heater.press(Button::TIMER, 10300);
  CHECK_FALSE(heater.display(10300).heater_timer.has_value());
  CHECK_FALSE(heater.display(20000).heater_timer.has_value());
  CHECK_FALSE(heater.timer(20000).has_value());
  CHECK(heater.display(20000).set_temperature == 68);
}

TEST_CASE("Simulated heater: it turns itself off when the Heater Timer runs out") {
  SimulatedHeater heater = turned_on();
  set_timer(heater, 2, 0);
  const uint32_t hour = SimulatedHeater::HOUR_MS;
  // The hours left, rounded up
  CHECK(heater.display(5000 + hour - 1).heater_timer == 2);
  CHECK(heater.display(5000 + hour).heater_timer == 1);
  heater.advance(5000 + 2 * hour - 1);
  CHECK(heater.on());
  heater.advance(5000 + 2 * hour);
  CHECK_FALSE(heater.on());
  // With the same Countdown as any Off
  CHECK(heater.display(5000 + 2 * hour + 9999).counting_down);
  CHECK_FALSE(heater.display(5000 + 2 * hour + 10000).lit);
}

TEST_CASE("Simulated heater: turning off forgets the Heater Timer") {
  SimulatedHeater heater = turned_on();
  set_timer(heater, 3, 0);
  heater.press(Button::POWER, 10000);
  heater.press(Button::POWER, 30000);
  CHECK_FALSE(heater.display(30000).heater_timer.has_value());
}
