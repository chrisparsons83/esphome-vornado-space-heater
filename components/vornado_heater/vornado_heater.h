#pragma once

// The ESPHome side of the component: camera frames and climate calls in, IR
// presses and entities out. The logic lives in the parts that don't need
// ESPHome.

#include <memory>

#include "esphome/components/binary_sensor/binary_sensor.h"
#include "esphome/components/button/button.h"
#include "esphome/components/camera/camera.h"
#include "esphome/components/datetime/time_entity.h"
#include "esphome/components/number/number.h"
#include "esphome/components/sensor/sensor.h"
#include "esphome/components/text_sensor/text_sensor.h"
#include "esphome/components/time/real_time_clock.h"
#include "esphome/core/component.h"

#include "display_decoder.h"
#include "display_realigner.h"
#include "display_stabiliser.h"
#include "heater_controller.h"
#include "jpeg_grayscale.h"
#include "vornado_climate.h"

namespace esphome {
namespace vornado_heater {

class VornadoHeater : public Component, public camera::CameraListener {
  SUB_BINARY_SENSOR(display_lit)
  SUB_BINARY_SENSOR(display_readable)
  SUB_SENSOR(display_temperature)
  SUB_SENSOR(heater_timer)
  SUB_TEXT_SENSOR(last_problem)
  SUB_BUTTON(power)
  SUB_BUTTON(mode)
  SUB_BUTTON(up)
  SUB_BUTTON(down)
  SUB_BUTTON(timer)

 public:
  void set_region_map(const RegionMap &region_map) { this->region_map_ = region_map; }
  void set_time(time::RealTimeClock *time) { this->time_ = time; }
  void set_earliest_on(datetime::TimeEntity *time) { this->earliest_on_ = time; }
  void set_latest_off(datetime::TimeEntity *time) { this->latest_off_ = time; }
  void set_climate(VornadoClimate *climate) { this->climate_ = climate; }
  // The Region offset entities, in pixels: they hold the offset, kept across reboots
  void set_region_offset_x(number::Number *number) { this->region_offset_x_ = number; }
  void set_region_offset_y(number::Number *number) { this->region_offset_y_ = number; }
  void set_shed_sensor_temperature_sensor(sensor::Sensor *sensor) { this->shed_sensor_temperature_sensor_ = sensor; }

  // A call to the climate entity
  void control(const ClimateCommand &command);

  void setup() override;
  void loop() override;
  void dump_config() override;
  // After the camera
  float get_setup_priority() const override { return setup_priority::LATE; }

  void on_camera_image(const std::shared_ptr<camera::CameraImage> &image) override;

 protected:
  void read_frame_(camera::CameraImage &image, uint32_t now);
  void publish_(const DisplayChanges &changes);
  // Gives the controller the time of day and the window
  void update_times_();
  void press_(Button button);
  void report_problem_();
  // The Region offset the entities hold
  RegionOffset region_offset_() const;
  // Writes a Region offset to the entities, which keep it
  void write_region_offset_(RegionOffset offset);

  RegionMap region_map_{};
  JpegGrayscaleDecoder jpeg_decoder_;
  DisplayRealigner realigner_;
  DisplayStabiliser stabiliser_;
  HeaterController controller_;
  time::RealTimeClock *time_{nullptr};
  datetime::TimeEntity *earliest_on_{nullptr};
  datetime::TimeEntity *latest_off_{nullptr};
  VornadoClimate *climate_{nullptr};
  number::Number *region_offset_x_{nullptr};
  number::Number *region_offset_y_{nullptr};
  sensor::Sensor *shed_sensor_temperature_sensor_{nullptr};
  // The frame waiting to be read. The camera can't take another until it's let go.
  std::shared_ptr<camera::CameraImage> image_;
};

}  // namespace vornado_heater
}  // namespace esphome
