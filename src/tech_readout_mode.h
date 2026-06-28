#pragma once

#include <Adafruit_GC9A01A.h>
#include <Arduino.h>

#include "display_buffer.h"

class TechReadoutMode {
 public:
  TechReadoutMode(Adafruit_GC9A01A& display, DisplayBuffer& displayBuffer);

  void begin(uint32_t now, uint8_t state);
  void tick(uint32_t now);
  void setState(uint8_t state);

 private:
  static constexpr uint32_t kFrameIntervalMs = 66;

  static uint16_t scaleColor(uint16_t color, uint8_t amount);
  static uint16_t blendColor(uint16_t from, uint16_t to, uint8_t amount);
  static uint8_t triWave(uint32_t value, uint32_t period);

  void draw(uint32_t now);
  void drawFrame(uint32_t now);
  void drawNumericCounter(uint32_t now);
  void drawBarGraph(int16_t x, int16_t y, uint8_t columns, uint8_t rows, uint32_t now,
                    uint16_t color);
  void drawIndicatorGrid(uint32_t now);
  void drawWaveform(uint32_t now);
  void drawMeters(uint32_t now);
  void drawFault(uint32_t now);
  uint32_t noise(uint32_t value) const;

  Adafruit_GC9A01A& display_;
  DisplayBuffer& displayBuffer_;
  StaticCanvas16& canvas_;
  uint32_t lastFrameMs_ = 0;
  uint8_t state_ = 0;
};
