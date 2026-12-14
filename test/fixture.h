#pragma once

#include <algorithm>
#include <fstream>
#include <stdexcept>
#include <string>
#include <vector>

#include "display_decoder.h"

// A grayscale fixture, loaded from a binary PGM, that tests can damage
struct Image {
  int width{0};
  int height{0};
  std::vector<uint8_t> pixels;

  // Run from the repo root, as `make test` does
  static Image load(const std::string &name) {
    const std::string path = "test/fixtures/" + name + ".pgm";
    std::ifstream file(path, std::ios::binary);
    std::string magic;
    int max_value = 0;
    Image image;
    file >> magic >> image.width >> image.height >> max_value;
    file.get();  // the single whitespace before the pixels
    if (!file || magic != "P5" || max_value != 255)
      throw std::runtime_error("not an 8-bit binary PGM: " + path);
    image.pixels.resize(static_cast<size_t>(image.width) * image.height);
    file.read(reinterpret_cast<char *>(image.pixels.data()), image.pixels.size());
    if (!file)
      throw std::runtime_error("truncated PGM: " + path);
    return image;
  }

  esphome::vornado_heater::Frame frame() const { return {pixels.data(), width, height}; }

  uint8_t &at(int x, int y) { return pixels.at(static_cast<size_t>(y) * width + x); }

  void fill(const esphome::vornado_heater::Region &region, uint8_t value) {
    for (int y = region.y; y < region.y + region.height; y++)
      for (int x = region.x; x < region.x + region.width; x++)
        at(x, y) = value;
  }

  void copy_from(Image &source, int x0, int y0, int copy_width, int copy_height) {
    for (int y = y0; y < y0 + copy_height; y++)
      for (int x = x0; x < x0 + copy_width; x++)
        at(x, y) = source.at(x, y);
  }

  // The same picture as a camera knocked by (dx, dy) would see it
  Image shifted(int dx, int dy) const {
    Image moved = *this;
    for (int y = 0; y < height; y++)
      for (int x = 0; x < width; x++) {
        const int from_x = std::clamp(x - dx, 0, width - 1);
        const int from_y = std::clamp(y - dy, 0, height - 1);
        moved.at(x, y) = pixels[static_cast<size_t>(from_y) * width + from_x];
      }
    return moved;
  }
};
