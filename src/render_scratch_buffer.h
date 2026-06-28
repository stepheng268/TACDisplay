#pragma once

#include <Arduino.h>

class RenderScratchBuffer {
 public:
  static constexpr uint8_t kTileCount = 3;
  static constexpr int16_t kTileSize = 64;

  uint16_t* tile(uint8_t index) {
    return index < kTileCount ? tiles_[index] : nullptr;
  }

  const uint16_t* tile(uint8_t index) const {
    return index < kTileCount ? tiles_[index] : nullptr;
  }

 private:
  uint16_t tiles_[kTileCount][kTileSize * kTileSize] = {};
};
