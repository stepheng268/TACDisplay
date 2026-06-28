#pragma once

#include <Adafruit_GC9A01A.h>
#include <Arduino.h>

#include "display_buffer.h"

class ChargeCoreMode {
 public:
  ChargeCoreMode(Adafruit_GC9A01A& display, DisplayBuffer& displayBuffer);

  void begin(uint32_t now, bool demoEnabled = true);
  void tick(uint32_t now);
  void setState(uint8_t state);

 private:
  static constexpr uint32_t kFrameIntervalMs = 33;
  static constexpr uint32_t kDemoStateMs = 10000;
  static constexpr uint32_t kFaultDemoMs = 8000;

  static uint16_t scaleColor(uint16_t color, uint8_t amount);
  static uint16_t blendColor(uint16_t from, uint16_t to, uint8_t amount);
  static uint8_t triWave(uint32_t value, uint32_t period);
  static float degreesToRadians(int16_t degrees);

  void updateDemoState(uint32_t now);
  void applyState(uint8_t state);
  void draw(uint32_t now);
  void drawCore(uint32_t now);
  void drawRing(uint32_t now, int16_t radius, int16_t halfWidth, int16_t segmentCount,
                int16_t segmentLength, int16_t degreesOffset, int8_t direction,
                uint16_t color);
  void drawOuterTicks(uint32_t now);
  void drawFaultOverlay(uint32_t now);
  uint32_t noise(uint32_t x) const;

  Adafruit_GC9A01A& display_;
  DisplayBuffer& displayBuffer_;
  StaticCanvas16& canvas_;
  uint32_t lastFrameMs_ = 0;
  uint32_t demoStartMs_ = 0;
  uint8_t state_ = 0;
  uint8_t demoIndex_ = 0;
  bool demoEnabled_ = true;
};
