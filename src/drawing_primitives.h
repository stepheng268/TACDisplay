#pragma once

#include <Arduino.h>

#include "display_buffer.h"

namespace drawing {

void drawAACircle(StaticCanvas16& canvas, int16_t centerX, int16_t centerY, int16_t radius,
                  int16_t halfWidth, uint16_t color);

void drawAALine(StaticCanvas16& canvas, int16_t x0, int16_t y0, int16_t x1, int16_t y1,
                int16_t halfWidth, uint16_t color);

void drawAAArc(StaticCanvas16& canvas, int16_t centerX, int16_t centerY, int16_t radius,
               int16_t halfWidth, int16_t startDeg, int16_t endDeg, uint16_t color);

}  // namespace drawing
