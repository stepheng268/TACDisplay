#pragma once

#include <Arduino.h>

namespace display_pins {
constexpr uint8_t kLcdDc = 8;
constexpr uint8_t kLcdCs = 9;
constexpr uint8_t kLcdClk = 10;
constexpr uint8_t kLcdDin = 11;
constexpr uint8_t kLcdRst = 12;
constexpr uint8_t kLcdBacklight = 25;
constexpr uint8_t kBodyControllerUartTx = 0;
constexpr uint8_t kBodyControllerUartRx = 1;
}  // namespace display_pins
