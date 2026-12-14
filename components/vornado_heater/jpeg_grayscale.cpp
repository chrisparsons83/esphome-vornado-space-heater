#include "jpeg_grayscale.h"

#include <esp_heap_caps.h>
#include <esp_jpeg_dec.h>

#include "esphome/core/log.h"

namespace esphome {
namespace vornado_heater {

static const char *const TAG = "vornado_heater.jpeg";

// esp_new_jpeg needs its output buffer aligned to this
static constexpr size_t OUTPUT_ALIGNMENT = 16;

JpegGrayscaleDecoder::~JpegGrayscaleDecoder() { heap_caps_free(this->buffer_); }

bool JpegGrayscaleDecoder::reserve_(size_t size) {
  if (size <= this->capacity_)
    return true;
  heap_caps_free(this->buffer_);
  this->buffer_ = static_cast<uint8_t *>(heap_caps_aligned_alloc(OUTPUT_ALIGNMENT, size, MALLOC_CAP_SPIRAM));
  this->capacity_ = this->buffer_ != nullptr ? size : 0;
  return this->buffer_ != nullptr;
}

std::optional<Frame> JpegGrayscaleDecoder::decode(uint8_t *jpeg, size_t length) {
  jpeg_dec_config_t config = DEFAULT_JPEG_DEC_CONFIG();
  config.output_type = JPEG_PIXEL_FORMAT_RGB888;
  jpeg_dec_handle_t decoder = nullptr;
  jpeg_error_t error = jpeg_dec_open(&config, &decoder);
  if (error != JPEG_ERR_OK) {
    ESP_LOGW(TAG, "Could not open the JPEG decoder: %d", error);
    return std::nullopt;
  }

  jpeg_dec_io_t io{};
  io.inbuf = jpeg;
  io.inbuf_len = length;
  jpeg_dec_header_info_t header{};
  std::optional<Frame> frame;
  error = jpeg_dec_parse_header(decoder, &io, &header);
  if (error == JPEG_ERR_OK) {
    const size_t pixels = static_cast<size_t>(header.width) * header.height;
    if (!this->reserve_(pixels * 3)) {
      ESP_LOGW(TAG, "No memory for a %dx%d frame", header.width, header.height);
    } else {
      io.outbuf = this->buffer_;
      error = jpeg_dec_process(decoder, &io);
      if (error == JPEG_ERR_OK) {
        // BT.601 luma, written over the RGB it came from: it never catches up
        for (size_t i = 0; i < pixels; i++) {
          const uint8_t *rgb = this->buffer_ + i * 3;
          this->buffer_[i] = (rgb[0] * 77 + rgb[1] * 150 + rgb[2] * 29) >> 8;
        }
        frame = Frame{this->buffer_, header.width, header.height};
      }
    }
  }
  jpeg_dec_close(decoder);
  if (error != JPEG_ERR_OK)
    ESP_LOGW(TAG, "Could not decode the frame: %d", error);
  return frame;
}

}  // namespace vornado_heater
}  // namespace esphome
