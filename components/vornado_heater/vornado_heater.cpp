#include "vornado_heater.h"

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

void VornadoHeater::setup() {
  camera::Camera::instance()->add_listener(this);
  this->set_interval(FRAME_INTERVAL_MS, []() { camera::Camera::instance()->request_image(FRAME_REQUESTER); });
}

void VornadoHeater::dump_config() {
  ESP_LOGCONFIG(TAG, "Vornado Heater:");
  LOG_BINARY_SENSOR("  ", "Display lit", this->display_lit_binary_sensor_);
  LOG_BINARY_SENSOR("  ", "Display readable", this->display_readable_binary_sensor_);
  LOG_SENSOR("  ", "Display Temperature", this->display_temperature_sensor_);
  LOG_SENSOR("  ", "Heater Timer", this->heater_timer_sensor_);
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
}

void VornadoHeater::read_frame_(camera::CameraImage &image, uint32_t now) {
  const auto frame = this->jpeg_decoder_.decode(image.get_data_buffer(), image.get_data_length());
  // tick() turns Display readable false if this goes on
  if (!frame)
    return;
  const DisplayReading reading = decode_display(*frame, this->region_map_);
  ESP_LOGV(TAG, "Frame %dx%d: readable %s, lit %s", frame->width, frame->height, YESNO(reading.readable),
           YESNO(reading.lit));

  const auto before = this->stabiliser_.reading();
  const DisplayChanges changes = this->stabiliser_.add_frame(reading, now);
  const auto &after = this->stabiliser_.reading();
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
