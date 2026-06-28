#pragma once

#include <Adafruit_GC9A01A.h>
#include <Arduino.h>

#include "display_buffer.h"
#include "render_scratch_buffer.h"

class NavComputerMode {
 public:
  NavComputerMode(Adafruit_GC9A01A& display, DisplayBuffer& displayBuffer,
                  RenderScratchBuffer& scratchBuffer);

  void begin(uint32_t now, uint8_t state);
  void tick(uint32_t now);
  void setState(uint8_t state);

 private:
  static constexpr uint32_t kFrameIntervalMs = 33;
  static constexpr int16_t kDisplaySize = 240;
  static constexpr int16_t kCenter = kDisplaySize / 2;

  static uint16_t scaleColor(uint16_t color, uint8_t amount);
  static uint16_t blendColor(uint16_t from, uint16_t to, uint8_t amount);
  static uint8_t triWave(uint32_t value, uint32_t period);

  void draw(uint32_t now);
  void drawGrid(uint32_t now);
  void drawStars(uint32_t now);
  void drawSolution(uint32_t now);
  void drawFault(uint32_t now);
  void drawWaypointMarker(int16_t x, int16_t y, uint16_t color);
  void drawArc(int16_t radius, int16_t halfWidth, int16_t startDeg, int16_t endDeg,
               uint16_t color, bool antialias);
  void drawRadialLine(int16_t angleDeg, int16_t innerRadius, int16_t outerRadius,
                      uint16_t color);
  void drawAARadialLine(int16_t angleDeg, int16_t innerRadius, int16_t outerRadius,
                        uint16_t color);
  void drawAAPixelMax(int16_t x, int16_t y, uint16_t color, uint8_t amount);
  uint32_t noise(uint32_t value) const;

  Adafruit_GC9A01A& display_;
  DisplayBuffer& displayBuffer_;
  RenderScratchBuffer& scratchBuffer_;
  StaticCanvas16& canvas_;
  uint32_t lastFrameMs_ = 0;
  uint8_t state_ = 0;
};
