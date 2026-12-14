#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>

#include "display_decoder.h"

namespace esphome {
namespace vornado_heater {

// Decodes a camera JPEG to the grayscale frame the Display decoder reads. The
// approach is nliaudat/esphome_ai_component's: espressif/esp_new_jpeg decodes to
// RGB888 (it has no grayscale output), and the luma is worked out from that.
class JpegGrayscaleDecoder {
 public:
  JpegGrayscaleDecoder() = default;
  JpegGrayscaleDecoder(const JpegGrayscaleDecoder &) = delete;
  JpegGrayscaleDecoder &operator=(const JpegGrayscaleDecoder &) = delete;
  ~JpegGrayscaleDecoder();

  // Empty if the frame can't be decoded. The frame borrows this decoder's
  // buffer, so it lasts until the next call.
  std::optional<Frame> decode(uint8_t *jpeg, size_t length);

 private:
  bool reserve_(size_t size);

  // Holds the RGB888 image, then the grayscale one in its first third
  uint8_t *buffer_{nullptr};
  size_t capacity_{0};
};

}  // namespace vornado_heater
}  // namespace esphome
