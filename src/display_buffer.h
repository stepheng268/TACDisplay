#pragma once

#include <Adafruit_GFX.h>
#include <Adafruit_GC9A01A.h>
#include <Arduino.h>

class StaticCanvas16 : public GFXcanvas16 {
 public:
  StaticCanvas16(uint16_t width, uint16_t height, uint16_t* frameBuffer)
      : GFXcanvas16(width, height, false) {
    buffer = frameBuffer;
  }
};

class DisplayBuffer {
 public:
  static constexpr int16_t kWidth = 240;
  static constexpr int16_t kHeight = 240;

  DisplayBuffer() : canvas_(kWidth, kHeight, pixels_) {}

  StaticCanvas16& canvas() {
    return canvas_;
  }

  uint16_t* pixels() {
    return pixels_;
  }

  const uint16_t* pixels() const {
    return pixels_;
  }

  void flushTo(Adafruit_GC9A01A& display) {
    flushRectTo(display, 0, 0, kWidth, kHeight);
  }

  void flushRectTo(Adafruit_GC9A01A& display, int16_t x, int16_t y, int16_t width,
                   int16_t height) {
    const int16_t clippedX = max<int16_t>(0, x);
    const int16_t clippedY = max<int16_t>(0, y);
    const int16_t clippedRight = min<int16_t>(kWidth, x + width);
    const int16_t clippedBottom = min<int16_t>(kHeight, y + height);

    if (clippedRight <= clippedX || clippedBottom <= clippedY) {
      return;
    }

    display.startWrite();
    for (int16_t row = clippedY; row < clippedBottom; ++row) {
      display.setAddrWindow(clippedX, row, clippedRight - clippedX, 1);
      display.writePixels(&pixels_[row * kWidth + clippedX], clippedRight - clippedX);
    }
    display.endWrite();
  }

 private:
  uint16_t pixels_[kWidth * kHeight] = {};
  StaticCanvas16 canvas_;
};
