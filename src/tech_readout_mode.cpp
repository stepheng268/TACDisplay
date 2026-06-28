#include "tech_readout_mode.h"

namespace {
constexpr uint16_t rgb565(uint8_t red, uint8_t green, uint8_t blue) {
  return ((red & 0xF8) << 8) | ((green & 0xFC) << 3) | (blue >> 3);
}

constexpr uint16_t kBlack = rgb565(0, 0, 0);
constexpr uint16_t kDeepBlue = rgb565(0, 18, 70);
constexpr uint16_t kBlue = rgb565(0, 82, 255);
constexpr uint16_t kCyan = rgb565(0, 210, 255);
constexpr uint16_t kWhite = rgb565(255, 255, 255);
constexpr uint16_t kAmber = rgb565(255, 145, 0);
constexpr uint16_t kFaultRed = rgb565(255, 0, 0);
constexpr uint16_t kDimRed = rgb565(80, 0, 0);

uint8_t activityLevel(uint8_t state) {
  return state & 0x03;
}

bool warningActive(uint8_t state) {
  return (state & 0x04) != 0;
}
}  // namespace

TechReadoutMode::TechReadoutMode(Adafruit_GC9A01A& display, DisplayBuffer& displayBuffer)
    : display_(display), displayBuffer_(displayBuffer), canvas_(displayBuffer.canvas()) {}

void TechReadoutMode::begin(uint32_t now, uint8_t state) {
  lastFrameMs_ = 0;
  setState(state);
  draw(now);
}

void TechReadoutMode::tick(uint32_t now) {
  if (now - lastFrameMs_ < kFrameIntervalMs) {
    return;
  }
  lastFrameMs_ = now;
  draw(now);
}

void TechReadoutMode::setState(uint8_t state) {
  state_ = state & 0x07;
}

uint16_t TechReadoutMode::scaleColor(uint16_t color, uint8_t amount) {
  const uint8_t red = ((color >> 11) & 0x1F) * 255 / 31;
  const uint8_t green = ((color >> 5) & 0x3F) * 255 / 63;
  const uint8_t blue = (color & 0x1F) * 255 / 31;
  return rgb565((red * amount) / 255, (green * amount) / 255, (blue * amount) / 255);
}

uint16_t TechReadoutMode::blendColor(uint16_t from, uint16_t to, uint8_t amount) {
  const uint8_t fromRed = ((from >> 11) & 0x1F) * 255 / 31;
  const uint8_t fromGreen = ((from >> 5) & 0x3F) * 255 / 63;
  const uint8_t fromBlue = (from & 0x1F) * 255 / 31;
  const uint8_t toRed = ((to >> 11) & 0x1F) * 255 / 31;
  const uint8_t toGreen = ((to >> 5) & 0x3F) * 255 / 63;
  const uint8_t toBlue = (to & 0x1F) * 255 / 31;
  return rgb565(fromRed + (((toRed - fromRed) * amount) / 255),
                fromGreen + (((toGreen - fromGreen) * amount) / 255),
                fromBlue + (((toBlue - fromBlue) * amount) / 255));
}

uint8_t TechReadoutMode::triWave(uint32_t value, uint32_t period) {
  const uint32_t position = value % period;
  const uint32_t halfPeriod = period / 2;
  const uint32_t level = position <= halfPeriod ? position : (period - position);
  return static_cast<uint8_t>((level * 255) / halfPeriod);
}

void TechReadoutMode::draw(uint32_t now) {
  canvas_.fillScreen(kBlack);
  drawFrame(now);
  drawNumericCounter(now);
  drawBarGraph(39, 79, 7, 8, now + 13, blendColor(kBlue, kCyan, 75));
  drawBarGraph(155, 79, 7, 8, now + 211, warningActive(state_) ? kAmber : blendColor(kBlue, kWhite, 65));
  drawIndicatorGrid(now);
  drawWaveform(now);
  drawMeters(now);
  if (warningActive(state_)) {
    drawFault(now);
  }
  displayBuffer_.flushTo(display_);
}

void TechReadoutMode::drawFrame(uint32_t now) {
  const uint8_t activity = activityLevel(state_);
  const bool warning = warningActive(state_);
  const uint16_t frame = warning ? scaleColor(kDimRed, 155)
                                 : blendColor(kDeepBlue, kBlue, 88 + activity * 36);
  const uint16_t bright = warning ? kFaultRed : blendColor(kBlue, kCyan, 65 + activity * 45);

  canvas_.drawCircle(120, 120, 105, scaleColor(frame, 95));
  canvas_.drawCircle(120, 120, 106, scaleColor(frame, 55));
  canvas_.drawFastHLine(50, 62, 140, scaleColor(frame, 135));
  canvas_.drawFastHLine(34, 152, 172, scaleColor(frame, 120));
  canvas_.drawFastVLine(119, 38, 172, scaleColor(frame, 80));
  canvas_.drawFastVLine(120, 38, 172, scaleColor(frame, 70));

  for (uint8_t i = 0; i < 8; ++i) {
    const int16_t x = 54 + i * 19;
    const bool lit = ((i + now / (300 - activity * 45)) % 4) != 0;
    canvas_.fillRect(x, 49, 11, 5, lit ? scaleColor(bright, 170) : scaleColor(frame, 65));
  }

  canvas_.drawRect(65, 36, 110, 46, scaleColor(frame, 130));
  canvas_.drawRect(31, 72, 76, 73, scaleColor(frame, 110));
  canvas_.drawRect(133, 72, 76, 73, scaleColor(frame, 110));
  canvas_.drawRect(47, 158, 146, 37, scaleColor(frame, 120));
}

void TechReadoutMode::drawNumericCounter(uint32_t now) {
  const uint8_t activity = activityLevel(state_);
  const bool warning = warningActive(state_);
  const uint8_t value = warning ? (88 + ((now / 170) % 12)) : ((now / (900 - activity * 140)) % 100);
  const uint16_t textColor = warning ? kFaultRed : blendColor(kCyan, kWhite, activity * 42);
  const uint16_t dimColor = warning ? scaleColor(kDimRed, 95) : scaleColor(kDeepBlue, 120);
  const char tens = static_cast<char>('0' + (value / 10));
  const char ones = static_cast<char>('0' + (value % 10));

  canvas_.fillRect(70, 41, 100, 30, scaleColor(kBlack, 255));
  canvas_.drawFastHLine(77, 40, 86, dimColor);
  canvas_.drawFastHLine(77, 72, 86, dimColor);
  canvas_.drawFastVLine(77, 44, 24, dimColor);
  canvas_.drawFastVLine(162, 44, 24, dimColor);

  canvas_.setFont();
  canvas_.setTextSize(2);
  canvas_.setTextColor(textColor);
  canvas_.setCursor(86, 50);
  canvas_.print(tens);
  canvas_.setCursor(132, 50);
  canvas_.print(ones);

  const bool dot = ((now / (warning ? 120 : 420)) % 2) == 0;
  canvas_.fillRect(119, 49, 5, 5, dot ? scaleColor(textColor, 180) : dimColor);
  canvas_.fillRect(119, 61, 5, 5, dot ? scaleColor(textColor, 130) : dimColor);
}

void TechReadoutMode::drawBarGraph(int16_t x, int16_t y, uint8_t columns, uint8_t rows,
                                   uint32_t now, uint16_t color) {
  const uint8_t activity = activityLevel(state_);
  const bool warning = warningActive(state_);

  for (uint8_t column = 0; column < columns; ++column) {
    const uint32_t n = noise(column * 97U + (now / (180 - activity * 28)));
    uint8_t level = 1 + ((n + column * 3 + activity * 2) % rows);
    if (warning && column == ((now / 180) % columns)) {
      level = rows;
    }

    for (uint8_t row = 0; row < rows; ++row) {
      const bool lit = row >= rows - level;
      const uint16_t cellColor =
          lit ? scaleColor(color, 90 + row * 18) : scaleColor(kDeepBlue, 45);
      canvas_.fillRect(x + column * 9, y + row * 8, 6, 5, cellColor);
    }
  }
}

void TechReadoutMode::drawIndicatorGrid(uint32_t now) {
  const uint8_t activity = activityLevel(state_);
  const bool warning = warningActive(state_);
  const uint16_t normal = blendColor(kBlue, kCyan, 70 + activity * 40);
  const uint16_t accent = warning ? kFaultRed : kAmber;

  for (uint8_t row = 0; row < 4; ++row) {
    for (uint8_t col = 0; col < 9; ++col) {
      const uint32_t n = noise(row * 41U + col * 17U + now / (260 - activity * 35));
      const bool lit = (n & 0x07) < static_cast<uint32_t>(3 + activity);
      const bool alert = warning && ((row + col + now / 160) % 7 == 0);
      const uint16_t color = alert ? accent : (lit ? normal : scaleColor(kDeepBlue, 70));
      canvas_.fillRect(61 + col * 13, 164 + row * 7, 8, 4, color);
    }
  }
}

void TechReadoutMode::drawWaveform(uint32_t now) {
  const uint8_t activity = activityLevel(state_);
  const bool warning = warningActive(state_);
  const uint16_t trace = warning ? kFaultRed : blendColor(kCyan, kWhite, activity * 36);
  const int16_t left = 55;
  const int16_t top = 205;
  const int16_t width = 130;
  const int16_t mid = top + 9;

  canvas_.drawFastHLine(left, mid, width, scaleColor(kDeepBlue, 115));
  int16_t prevX = left;
  int16_t prevY = mid;
  for (int16_t i = 0; i < width; i += 3) {
    const uint8_t waveA = triWave(i * 13 + now / (warning ? 5 : 9), 96);
    const uint8_t waveB = triWave(i * 7 - now / (17 - activity * 3), 80);
    int16_t y = mid + ((static_cast<int16_t>(waveA) - 128) * (5 + activity * 2)) / 128;
    y += ((static_cast<int16_t>(waveB) - 128) * (2 + activity)) / 128;
    if (warning && (i + now / 12) % 31 < 6) {
      y += static_cast<int16_t>((noise(now + i) % 15) - 7);
    }
    canvas_.drawLine(prevX, prevY, left + i, y, trace);
    prevX = left + i;
    prevY = y;
  }
}

void TechReadoutMode::drawMeters(uint32_t now) {
  const uint8_t activity = activityLevel(state_);
  const bool warning = warningActive(state_);
  const uint16_t meter = warning ? kFaultRed : blendColor(kBlue, kCyan, 75 + activity * 35);

  for (uint8_t i = 0; i < 3; ++i) {
    const int16_t x = 75 + i * 45;
    const uint8_t level = triWave(now + i * 260, 1400 - activity * 180);
    canvas_.drawRect(x, 116, 28, 22, scaleColor(kDeepBlue, 150));
    canvas_.fillRect(x + 4, 132 - ((level * 14) / 255), 20, 4, scaleColor(meter, 175));
    canvas_.drawFastVLine(x + 14, 119, 16, scaleColor(meter, 85));
  }
}

void TechReadoutMode::drawFault(uint32_t now) {
  const int16_t skew = static_cast<int16_t>((now / 65) % 18) - 9;
  canvas_.drawRect(52 + skew, 91, 136, 32, scaleColor(kFaultRed, 150));
  canvas_.drawFastHLine(58, 101 + (now / 70) % 14, 124, scaleColor(kFaultRed, 155));
  canvas_.fillRect(93, 188, 54, 6, ((now / 130) % 2) ? kFaultRed : scaleColor(kDimRed, 120));
}

uint32_t TechReadoutMode::noise(uint32_t value) const {
  value ^= value << 13;
  value ^= value >> 17;
  value ^= value << 5;
  return value + (state_ * 0x6D2B79F5UL);
}
