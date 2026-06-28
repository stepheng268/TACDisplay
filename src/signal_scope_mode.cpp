#include "signal_scope_mode.h"

#include <math.h>

namespace {
constexpr float kPi = 3.14159265358979323846f;
constexpr int16_t kCenter = 120;

constexpr uint16_t rgb565(uint8_t red, uint8_t green, uint8_t blue) {
  return ((red & 0xF8) << 8) | ((green & 0xFC) << 3) | (blue >> 3);
}

constexpr uint16_t kBlack = rgb565(0, 0, 0);
constexpr uint16_t kDeepBlue = rgb565(0, 18, 70);
constexpr uint16_t kBlue = rgb565(0, 84, 255);
constexpr uint16_t kCyan = rgb565(0, 215, 255);
constexpr uint16_t kWhite = rgb565(255, 255, 255);
constexpr uint16_t kAmber = rgb565(255, 155, 0);
constexpr uint16_t kFaultRed = rgb565(255, 0, 0);
constexpr uint16_t kDimRed = rgb565(85, 0, 0);

int16_t cosQ8[360];
int16_t sinQ8[360];
bool trigTableReady = false;

uint8_t activityLevel(uint8_t state) {
  return state & 0x03;
}

bool interferenceActive(uint8_t state) {
  return (state & 0x04) != 0;
}

int16_t normalizeDegrees(int16_t degrees) {
  degrees %= 360;
  return degrees < 0 ? degrees + 360 : degrees;
}

void ensureTrigTable() {
  if (trigTableReady) {
    return;
  }

  for (int16_t degrees = 0; degrees < 360; ++degrees) {
    const float radians = static_cast<float>(degrees) * kPi / 180.0f;
    cosQ8[degrees] = static_cast<int16_t>(cosf(radians) * 256.0f);
    sinQ8[degrees] = static_cast<int16_t>(sinf(radians) * 256.0f);
  }

  trigTableReady = true;
}

int16_t radialX(int16_t radius, int16_t degrees) {
  return kCenter + static_cast<int16_t>((cosQ8[normalizeDegrees(degrees)] * radius) / 256);
}

int16_t radialY(int16_t radius, int16_t degrees) {
  return kCenter + static_cast<int16_t>((sinQ8[normalizeDegrees(degrees)] * radius) / 256);
}
}  // namespace

SignalScopeMode::SignalScopeMode(Adafruit_GC9A01A& display, DisplayBuffer& displayBuffer)
    : display_(display), displayBuffer_(displayBuffer), canvas_(displayBuffer.canvas()) {}

void SignalScopeMode::begin(uint32_t now, uint8_t state) {
  ensureTrigTable();
  lastFrameMs_ = 0;
  setState(state);
  draw(now);
}

void SignalScopeMode::tick(uint32_t now) {
  if (now - lastFrameMs_ < kFrameIntervalMs) {
    return;
  }
  lastFrameMs_ = now;
  draw(now);
}

void SignalScopeMode::setState(uint8_t state) {
  state_ = state & 0x07;
}

uint16_t SignalScopeMode::scaleColor(uint16_t color, uint8_t amount) {
  const uint8_t red = ((color >> 11) & 0x1F) * 255 / 31;
  const uint8_t green = ((color >> 5) & 0x3F) * 255 / 63;
  const uint8_t blue = (color & 0x1F) * 255 / 31;
  return rgb565((red * amount) / 255, (green * amount) / 255, (blue * amount) / 255);
}

uint16_t SignalScopeMode::blendColor(uint16_t from, uint16_t to, uint8_t amount) {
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

uint8_t SignalScopeMode::triWave(uint32_t value, uint32_t period) {
  const uint32_t position = value % period;
  const uint32_t halfPeriod = period / 2;
  const uint32_t level = position <= halfPeriod ? position : (period - position);
  return static_cast<uint8_t>((level * 255) / halfPeriod);
}

void SignalScopeMode::draw(uint32_t now) {
  canvas_.fillScreen(kBlack);
  drawGraticule(now);
  drawSignalBars(now);
  drawTrace(now);
  if (interferenceActive(state_)) {
    drawInterference(now);
  }
  displayBuffer_.flushTo(display_);
}

void SignalScopeMode::drawGraticule(uint32_t now) {
  const uint8_t activity = activityLevel(state_);
  const bool interference = interferenceActive(state_);
  const uint16_t grid = interference ? scaleColor(kDimRed, 145)
                                     : blendColor(kDeepBlue, kBlue, 80 + activity * 34);
  const uint16_t sweep = interference ? kFaultRed : blendColor(kBlue, kCyan, activity * 55);

  canvas_.drawCircle(kCenter, kCenter, 105, scaleColor(grid, 105));
  canvas_.drawCircle(kCenter, kCenter, 106, scaleColor(grid, 70));
  canvas_.drawCircle(kCenter, kCenter, 78, scaleColor(grid, 80));
  canvas_.drawCircle(kCenter, kCenter, 52, scaleColor(grid, 70));
  canvas_.drawCircle(kCenter, kCenter, 26, scaleColor(grid, 65));

  for (uint8_t i = 0; i < 12; ++i) {
    const int16_t angle = i * 30;
    const uint8_t amount = (i % 3 == 0) ? 100 : 55;
    drawRadialLine(angle, 20, 104, scaleColor(grid, amount));
  }

  const int16_t sweepAngle = static_cast<int16_t>((now / (interference ? 9 : 18)) % 360);
  drawRadialLine(sweepAngle, 8, 106, scaleColor(sweep, interference ? 180 : 140));
  drawArc(106, 2, sweepAngle - 8, sweepAngle + 8, scaleColor(sweep, interference ? 220 : 170));

  const int16_t gateAngle = static_cast<int16_t>((now / (45 - activity * 5)) % 360);
  drawArc(90, 1, gateAngle + 35, gateAngle + 108, scaleColor(grid, 150));
  drawArc(64, 1, -gateAngle + 190, -gateAngle + 252, scaleColor(sweep, 105));
}

void SignalScopeMode::drawTrace(uint32_t now) {
  const uint8_t activity = activityLevel(state_);
  const bool interference = interferenceActive(state_);
  const uint16_t trace = interference ? kFaultRed : blendColor(kCyan, kWhite, activity * 38);
  const uint16_t echo = interference ? kDimRed : blendColor(kBlue, kCyan, 50 + activity * 35);
  const int16_t phase = static_cast<int16_t>(now / (interference ? 5 : (16 - activity * 2)));
  const int16_t amplitude = 9 + activity * 5 + (interference ? 12 : 0);

  int16_t prevX = 0;
  int16_t prevY = 0;
  bool havePrev = false;
  for (int16_t degree = 0; degree <= 360; degree += 3) {
    const uint8_t waveA = triWave((degree * 7) + phase * 11, 360);
    const uint8_t waveB = triWave((degree * 5) - phase * 7 + 143, 300);
    const uint8_t ripple = triWave((degree * 19) + phase * (17 + activity * 3), 180);
    const uint8_t shimmer = triWave((degree * 31) - phase * (9 + activity * 2), 120);
    int16_t displacement = ((static_cast<int16_t>(waveA) - 128) * amplitude) / 128;
    displacement += ((static_cast<int16_t>(waveB) - 128) * (4 + activity)) / 128;
    displacement += ((static_cast<int16_t>(ripple) - 128) * (2 + activity * 2)) / 128;
    displacement += ((static_cast<int16_t>(shimmer) - 128) * activity) / 128;
    if (!interference && activity > 0 && (degree + phase) % (63 - activity * 9) < activity + 1) {
      displacement += static_cast<int16_t>((noise(now + degree) % (4 + activity * 3)) -
                                           (2 + activity));
    }
    if (interference && (degree + phase) % 47 < 9) {
      displacement += static_cast<int16_t>((noise(now + degree) % 31) - 15);
    }

    const int16_t radius = 62 + displacement;
    const int16_t x = radialX(radius, degree);
    const int16_t y = radialY(radius, degree);
    if (havePrev) {
      canvas_.drawLine(prevX, prevY, x, y, trace);
    }
    prevX = x;
    prevY = y;
    havePrev = true;
  }

  for (uint8_t i = 0; i < 3 + activity; ++i) {
    const int16_t angle = static_cast<int16_t>((phase * (2 + i) + i * 87) % 360);
    drawArc(40 + i * 13, 0, angle, angle + 28 + activity * 4, scaleColor(echo, 125));
  }
}

void SignalScopeMode::drawSignalBars(uint32_t now) {
  const uint8_t activity = activityLevel(state_);
  const bool interference = interferenceActive(state_);
  const uint8_t barCount = 18 + activity * 6;
  const uint16_t barColor = interference ? blendColor(kFaultRed, kAmber, 70)
                                         : blendColor(kBlue, kWhite, activity * 42);

  for (uint8_t i = 0; i < barCount; ++i) {
    const uint32_t n = noise(i * 53U + (now / (120 - activity * 18)));
    const int16_t angle = (i * 360) / barCount;
    const uint8_t pulse = triWave(now + i * 95 + (n & 0xFF), 700 + ((n >> 10) & 0x1FF));
    const int16_t outer = 95 + ((pulse * (interference ? 15 : 9)) / 255);
    const int16_t inner = 84 - ((n >> 16) & 0x07);
    const uint16_t color = scaleColor(barColor, 75 + ((pulse * 165) / 255));
    drawRadialLine(angle, inner, outer, color);
  }
}

void SignalScopeMode::drawInterference(uint32_t now) {
  const int16_t tear = static_cast<int16_t>((now / 28) % 34) - 17;
  drawArc(82, 2, 18 + tear, 68 + tear, scaleColor(kFaultRed, 210));
  drawArc(48, 1, 216 - tear, 304 - tear, scaleColor(kFaultRed, 160));
  canvas_.drawLine(42 + tear, 71, 194 + tear, 166, scaleColor(kFaultRed, 135));
  canvas_.drawLine(57 - tear, 188, 184 - tear, 47, scaleColor(kDimRed, 180));

  for (uint8_t i = 0; i < 8; ++i) {
    const int16_t y = 44 + i * 18 + static_cast<int16_t>((noise(now / 45 + i) % 7) - 3);
    const int16_t x1 = 38 + static_cast<int16_t>(noise(i + now / 120) % 24);
    const int16_t x2 = 202 - static_cast<int16_t>(noise(i + now / 90) % 30);
    canvas_.drawFastHLine(x1, y, x2 - x1, scaleColor(kFaultRed, 70 + i * 18));
  }
}

void SignalScopeMode::drawArc(int16_t radius, int16_t halfWidth, int16_t startDeg,
                              int16_t endDeg, uint16_t color) {
  for (int16_t width = -halfWidth; width <= halfWidth; ++width) {
    const int16_t drawRadius = radius + width;
    for (int16_t degree = startDeg; degree <= endDeg; ++degree) {
      canvas_.drawPixel(radialX(drawRadius, degree), radialY(drawRadius, degree), color);
    }
  }
}

void SignalScopeMode::drawRadialLine(int16_t angleDeg, int16_t innerRadius, int16_t outerRadius,
                                     uint16_t color) {
  const int16_t degrees = normalizeDegrees(angleDeg);
  const int32_t centerQ = static_cast<int32_t>(kCenter) << 8;
  const int32_t cosValue = cosQ8[degrees];
  const int32_t sinValue = sinQ8[degrees];

  for (int16_t radius = innerRadius; radius <= outerRadius; ++radius) {
    const int32_t xQ = centerQ + (cosValue * radius);
    const int32_t yQ = centerQ + (sinValue * radius);
    const int16_t x = static_cast<int16_t>(xQ >> 8);
    const int16_t y = static_cast<int16_t>(yQ >> 8);
    const uint8_t fx = static_cast<uint8_t>(xQ & 0xFF);
    const uint8_t fy = static_cast<uint8_t>(yQ & 0xFF);
    const uint16_t invFx = 255 - fx;
    const uint16_t invFy = 255 - fy;

    drawAAPixelMax(x, y, color, ((invFx * invFy) + 127) / 255);
    drawAAPixelMax(x + 1, y, color, ((fx * invFy) + 127) / 255);
    drawAAPixelMax(x, y + 1, color, ((invFx * fy) + 127) / 255);
    drawAAPixelMax(x + 1, y + 1, color, ((fx * fy) + 127) / 255);
  }
}

void SignalScopeMode::drawAAPixelMax(int16_t x, int16_t y, uint16_t color, uint8_t amount) {
  if (amount == 0 || x < 0 || x >= DisplayBuffer::kWidth || y < 0 ||
      y >= DisplayBuffer::kHeight) {
    return;
  }

  const uint16_t scaled = amount >= 254 ? color : scaleColor(color, amount);
  uint16_t* pixels = displayBuffer_.pixels();
  const uint16_t existing = pixels[(y * DisplayBuffer::kWidth) + x];
  const uint8_t red = max<uint8_t>((existing >> 11) & 0x1F, (scaled >> 11) & 0x1F);
  const uint8_t green = max<uint8_t>((existing >> 5) & 0x3F, (scaled >> 5) & 0x3F);
  const uint8_t blue = max<uint8_t>(existing & 0x1F, scaled & 0x1F);
  pixels[(y * DisplayBuffer::kWidth) + x] = (red << 11) | (green << 5) | blue;
}

uint32_t SignalScopeMode::noise(uint32_t value) const {
  value ^= value << 13;
  value ^= value >> 17;
  value ^= value << 5;
  return value + (state_ * 0x7F4A7C15UL);
}
