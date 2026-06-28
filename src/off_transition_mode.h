#pragma once

#include <Adafruit_GC9A01A.h>
#include <Arduino.h>

#include "display_buffer.h"

class OffTransitionMode {
 public:
  OffTransitionMode(Adafruit_GC9A01A& display, DisplayBuffer& displayBuffer);

  void begin(uint32_t now, uint8_t state);
  void tick(uint32_t now);
  bool finished() const;
  bool shouldTurnBacklightOff() const;

 private:
  static constexpr uint32_t kFrameIntervalMs = 33;
  static constexpr uint32_t kWakeDurationMs = 1700;
  static constexpr uint32_t kSleepDurationMs = 1900;

  static uint16_t scaleColor(uint16_t color, uint8_t amount);
  static uint16_t blendColor(uint16_t from, uint16_t to, uint8_t amount);
  static uint8_t easeInOut(uint8_t value);

  void draw(uint32_t now);
  void drawStandby(uint32_t now);
  void drawWake(uint32_t elapsed);
  void drawSleep(uint32_t elapsed);
  void drawShutter(int16_t aperture, uint16_t color);
  void drawIris(uint8_t level, uint16_t color, bool antialiasRings);

  Adafruit_GC9A01A& display_;
  DisplayBuffer& displayBuffer_;
  StaticCanvas16& canvas_;
  uint32_t startedMs_ = 0;
  uint32_t lastFrameMs_ = 0;
  uint8_t state_ = 0;
  bool finished_ = false;
  bool backlightOff_ = false;
};
