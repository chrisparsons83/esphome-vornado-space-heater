#include "vornado_heater.h"

#include <algorithm>
#include <cmath>

#include "esphome/core/application.h"
#include "esphome/core/log.h"

namespace esphome {
namespace vornado_heater {

static const char *const TAG = "vornado_heater";

static constexpr uint32_t FRAME_INTERVAL_MS = 1000;
// Marks the frames asked for here. The API and the web server ignore this
// requester, so these frames aren't sent anywhere.
static constexpr camera::CameraRequester FRAME_REQUESTER = camera::RTSP_REQUESTER;

static const char *mode_name(const std::optional<Mode> &mode) {
  if (!mode)
    return "none";
  switch (*mode) {
    case Mode::HIGH_HEAT:
      return "High Heat";
    case Mode::LOW_HEAT:
      return "Low Heat";
    case Mode::FAN_ONLY:
      return "Fan Only";
  }
  return "none";
}

static float to_state(const std::optional<int> &value) { return value ? static_cast<float>(*value) : NAN; }

// The DHT22 reads in °C, and the controller works in the Heater's °F
static std::optional<float> to_fahrenheit(float celsius) {
  if (std::isnan(celsius))
    return {};
  return celsius * 9.0f / 5.0f + 32.0f;
}

static const char *button_name(Button button) {
  switch (button) {
    case Button::POWER:
      return "Power";
    case Button::MODE:
      return "Mode";
    case Button::UP:
      return "+";
    case Button::DOWN:
      return "-";
    case Button::TIMER:
      return "Timer";
  }
  return "?";
}

void VornadoHeater::setup() {
  camera::Camera::instance()->add_listener(this);
  this->set_interval(FRAME_INTERVAL_MS, [this]() {
    camera::Camera::instance()->request_image(FRAME_REQUESTER);
    this->update_times_();
  });
  if (this->shed_sensor_temperature_sensor_ != nullptr) {
    this->shed_sensor_temperature_sensor_->add_on_state_callback(
        [this](float celsius) { this->controller_.set_shed_sensor_temperature(to_fahrenheit(celsius)); });
  }
}

void VornadoHeater::dump_config() {
  ESP_LOGCONFIG(TAG, "Vornado Heater:");
  LOG_BINARY_SENSOR("  ", "Display lit", this->display_lit_binary_sensor_);
  LOG_BINARY_SENSOR("  ", "Display readable", this->display_readable_binary_sensor_);
  LOG_SENSOR("  ", "Display Temperature", this->display_temperature_sensor_);
  LOG_SENSOR("  ", "Heater Timer", this->heater_timer_sensor_);
  LOG_TEXT_SENSOR("  ", "Last Problem", this->last_problem_text_sensor_);
  LOG_CLIMATE("  ", "Heater", this->climate_);
}

void VornadoHeater::on_camera_image(const std::shared_ptr<camera::CameraImage> &image) {
  // A stream delivers many more frames than the Display needs
  if (image->was_requested_by(FRAME_REQUESTER))
    this->image_ = image;
}

void VornadoHeater::loop() {
  // One time for both calls below, so the tick is never earlier than the frame
  const uint32_t now = App.get_loop_component_start_time();
  if (this->image_) {
    this->read_frame_(*this->image_, now);
    this->image_.reset();
  }
  this->publish_(this->stabiliser_.tick(now));
  this->controller_.set_display_readable(this->stabiliser_.readable() == true);

  if (const auto button = this->controller_.tick(now))
    this->press_(*button);
  this->report_problem_();
  if (this->climate_ != nullptr) {
    if (const auto state = this->controller_.climate_state())
      this->climate_->show(*state);
  }
}

void VornadoHeater::control(const ClimateCommand &command) {
  this->update_times_();
  this->controller_.command(command);
  this->report_problem_();
}

// Of the clock or of a time entity
template<typename T> static int minute_of_day(const T &time) { return time.hour * 60 + time.minute; }

void VornadoHeater::update_times_() {
  // Restored or default by now: they're set up before this component
  this->controller_.set_earliest_on(minute_of_day(*this->earliest_on_));
  this->controller_.set_latest_off(minute_of_day(*this->latest_off_));
  const auto time = this->time_->now();
  std::optional<int> now;
  if (time.is_valid())
    now = minute_of_day(time);
  this->controller_.set_clock(now);
}

// Through the raw IR buttons, which hold the Pronto codes
void VornadoHeater::press_(Button button) {
  ESP_LOGD(TAG, "Pressing %s", button_name(button));
  button::Button *ir = button == Button::POWER  ? this->power_button_
                       : button == Button::MODE ? this->mode_button_
                       : button == Button::UP   ? this->up_button_
                       : button == Button::DOWN ? this->down_button_
                                                : this->timer_button_;
  if (ir != nullptr)
    ir->press();
}

void VornadoHeater::report_problem_() {
  const auto problem = this->controller_.take_problem();
  if (!problem)
    return;
  ESP_LOGW(TAG, "%s", problem->c_str());
  if (this->last_problem_text_sensor_ != nullptr)
    this->last_problem_text_sensor_->publish_state(*problem);
}

// A Region offset entity's value in whole pixels, kept to the range the search uses
static int offset_pixels(const number::Number *number) {
  if (number == nullptr || !number->has_state() || std::isnan(number->state))
    return 0;
  return std::clamp(static_cast<int>(std::lround(number->state)), -REALIGN_RANGE, REALIGN_RANGE);
}

RegionOffset VornadoHeater::region_offset_() const {
  return {offset_pixels(this->region_offset_x_), offset_pixels(this->region_offset_y_)};
}

void VornadoHeater::set_region_offset_(RegionOffset offset) {
  if (this->region_offset_x_ != nullptr)
    this->region_offset_x_->make_call().set_value(static_cast<float>(offset.x)).perform();
  if (this->region_offset_y_ != nullptr)
    this->region_offset_y_->make_call().set_value(static_cast<float>(offset.y)).perform();
}

void VornadoHeater::read_frame_(camera::CameraImage &image, uint32_t now) {
  const auto frame = this->jpeg_decoder_.decode(image.get_data_buffer(), image.get_data_length());
  // tick() turns Display readable false if this goes on
  if (!frame)
    return;
  // A camera that has slid is realigned before the frame is read (ADR 0001)
  RegionOffset offset = this->region_offset_();
  const Realignment realignment = realign(*frame, this->region_map_, offset);
  if (realignment.outcome == RealignOutcome::FOUND) {
    offset = realignment.offset;
    this->set_region_offset_(offset);
    const std::string message = realigned_message(offset);
    ESP_LOGI(TAG, "%s", message.c_str());
    this->controller_.note_problem(message);
  }
  const DisplayReading reading = decode_display(*frame, shifted_region_map(this->region_map_, offset));
  ESP_LOGV(TAG, "Frame %dx%d: readable %s, lit %s", frame->width, frame->height, YESNO(reading.readable),
           YESNO(reading.lit));

  const auto before = this->stabiliser_.reading();
  const DisplayChanges changes = this->stabiliser_.add_frame(reading, now);
  const auto &after = this->stabiliser_.reading();
  if (this->stabiliser_.matched())
    this->controller_.on_reading(*after, now);
  // Logs Mode and Set Temperature too, which have no entity of their own. -1 is none.
  if (after && !(before == after)) {
    ESP_LOGD(TAG, "Display: lit %s, Display Temperature %d, Set Temperature %d, Mode %s, Heater Timer %d", YESNO(after->lit),
             after->display_temperature.value_or(-1), after->set_temperature.value_or(-1), mode_name(after->mode),
             after->heater_timer.value_or(-1));
  }
  this->publish_(changes);
}

void VornadoHeater::publish_(const DisplayChanges &changes) {
  const auto &reading = this->stabiliser_.reading();
  const bool readable = this->stabiliser_.readable() == true;
  if (changes.readable) {
    if (!readable)
      ESP_LOGW(TAG, "The Display can't be read");
    if (this->display_readable_binary_sensor_ != nullptr)
      this->display_readable_binary_sensor_->publish_state(readable);
  }
  if (changes.lit && this->display_lit_binary_sensor_ != nullptr)
    this->display_lit_binary_sensor_->publish_state(reading->lit);
  // Unknown while the Display can't be read, rather than stale values shown as current
  if (changes.display_temperature && this->display_temperature_sensor_ != nullptr)
    this->display_temperature_sensor_->publish_state(readable ? to_state(reading->display_temperature) : NAN);
  if (changes.heater_timer && this->heater_timer_sensor_ != nullptr)
    this->heater_timer_sensor_->publish_state(readable ? to_state(reading->heater_timer) : NAN);
}

}  // namespace vornado_heater
}  // namespace esphome
