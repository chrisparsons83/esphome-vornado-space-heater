#pragma once

// The ESPHome side of the component: camera frames in, entities out. The logic
// lives in the parts that don't need ESPHome.

#include <memory>

#include "esphome/components/binary_sensor/binary_sensor.h"
#include "esphome/components/camera/camera.h"
#include "esphome/components/sensor/sensor.h"
#include "esphome/core/component.h"

#include "display_decoder.h"
#include "display_stabiliser.h"
#include "jpeg_grayscale.h"

namespace esphome {
namespace vornado_heater {

class VornadoHeater : public Component, public camera::CameraListener {
  SUB_BINARY_SENSOR(display_lit)
  SUB_BINARY_SENSOR(display_readable)
  SUB_SENSOR(display_temperature)
  SUB_SENSOR(heater_timer)

 public:
  void set_region_map(const RegionMap &region_map) { this->region_map_ = region_map; }

  void setup() override;
  void loop() override;
  void dump_config() override;
  // After the camera
  float get_setup_priority() const override { return setup_priority::LATE; }

  void on_camera_image(const std::shared_ptr<camera::CameraImage> &image) override;

 protected:
  void read_frame_(camera::CameraImage &image, uint32_t now);
  void publish_(const DisplayChanges &changes);

  RegionMap region_map_{};
  JpegGrayscaleDecoder jpeg_decoder_;
  DisplayStabiliser stabiliser_;
  // The frame waiting to be read. The camera can't take another until it's let go.
  std::shared_ptr<camera::CameraImage> image_;
};

}  // namespace vornado_heater
}  // namespace esphome
