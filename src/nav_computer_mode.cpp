#include "nav_computer_mode.h"

#include "drawing_primitives.h"

#include <math.h>

namespace {
constexpr float kPi = 3.14159265358979323846f;

constexpr uint16_t rgb565(uint8_t red, uint8_t green, uint8_t blue) {
  return ((red & 0xF8) << 8) | ((green & 0xFC) << 3) | (blue >> 3);
}

constexpr uint16_t kBlack = rgb565(0, 0, 0);
constexpr uint16_t kDeepBlue = rgb565(0, 15, 62);
constexpr uint16_t kBlue = rgb565(0, 76, 255);
constexpr uint16_t kCyan = rgb565(0, 210, 255);
constexpr uint16_t kWhite = rgb565(255, 255, 255);
constexpr uint16_t kFaultRed = rgb565(255, 0, 0);
constexpr uint16_t kDimFaultRed = rgb565(85, 0, 0);
constexpr int16_t kNavCenter = 120;
constexpr int16_t kWaypointStampSize = 13;
constexpr int16_t kWaypointStampCenter = kWaypointStampSize / 2;

int16_t cosQ8[360];
int16_t sinQ8[360];
uint8_t waypointCoverage[kWaypointStampSize * kWaypointStampSize];
bool trigTableReady = false;
bool waypointCoverageReady = false;

uint8_t activityLevel(uint8_t state) {
  return state & 0x03;
}

bool faultActive(uint8_t state) {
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

void prepareWaypointCoverage() {
  if (waypointCoverageReady) {
    return;
  }

  constexpr int16_t kScale = 16;
  constexpr int16_t kSampleOffsets[4][2] = {{-4, -4}, {4, -4}, {-4, 4}, {4, 4}};
  constexpr int32_t kInnerSquared = 3 * kScale * 3 * kScale;
  constexpr int32_t kOuterSquared = 5 * kScale * 5 * kScale;

  for (int16_t y = 0; y < kWaypointStampSize; ++y) {
    for (int16_t x = 0; x < kWaypointStampSize; ++x) {
      uint8_t coverage = 0;
      for (const auto& sample : kSampleOffsets) {
        const int32_t dx = ((x - kWaypointStampCenter) * kScale) + sample[0];
        const int32_t dy = ((y - kWaypointStampCenter) * kScale) + sample[1];
        const int32_t distanceSquared = dx * dx + dy * dy;
        if (distanceSquared >= kInnerSquared && distanceSquared <= kOuterSquared) {
          ++coverage;
        }
      }
      waypointCoverage[(y * kWaypointStampSize) + x] = coverage;
    }
  }

  waypointCoverageReady = true;
}

int16_t radialX(int16_t radius, int16_t degrees) {
  return kNavCenter + static_cast<int16_t>((cosQ8[normalizeDegrees(degrees)] * radius) / 256);
}

int16_t radialY(int16_t radius, int16_t degrees) {
  return kNavCenter + static_cast<int16_t>((sinQ8[normalizeDegrees(degrees)] * radius) / 256);
}
}  // namespace

NavComputerMode::NavComputerMode(Adafruit_GC9A01A& display, DisplayBuffer& displayBuffer,
                                 RenderScratchBuffer& scratchBuffer)
    : display_(display),
      displayBuffer_(displayBuffer),
      scratchBuffer_(scratchBuffer),
      canvas_(displayBuffer.canvas()) {}

void NavComputerMode::begin(uint32_t now, uint8_t state) {
  ensureTrigTable();
  prepareWaypointCoverage();
  lastFrameMs_ = 0;
  setState(state);
  draw(now);
}

void NavComputerMode::tick(uint32_t now) {
  if (now - lastFrameMs_ < kFrameIntervalMs) {
    return;
  }
  lastFrameMs_ = now;
  draw(now);
}

void NavComputerMode::setState(uint8_t state) {
  state_ = state & 0x07;
}

uint16_t NavComputerMode::scaleColor(uint16_t color, uint8_t amount) {
  const uint8_t red = ((color >> 11) & 0x1F) * 255 / 31;
  const uint8_t green = ((color >> 5) & 0x3F) * 255 / 63;
  const uint8_t blue = (color & 0x1F) * 255 / 31;
  return rgb565((red * amount) / 255, (green * amount) / 255, (blue * amount) / 255);
}

uint16_t NavComputerMode::blendColor(uint16_t from, uint16_t to, uint8_t amount) {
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

uint8_t NavComputerMode::triWave(uint32_t value, uint32_t period) {
  const uint32_t position = value % period;
  const uint32_t halfPeriod = period / 2;
  const uint32_t level = position <= halfPeriod ? position : (period - position);
  return static_cast<uint8_t>((level * 255) / halfPeriod);
}

void NavComputerMode::draw(uint32_t now) {
  canvas_.fillScreen(kBlack);
  drawGrid(now);
  drawStars(now);
  drawSolution(now);
  if (faultActive(state_)) {
    drawFault(now);
  }
  displayBuffer_.flushTo(display_);
}

void NavComputerMode::drawGrid(uint32_t now) {
  const uint8_t activity = activityLevel(state_);
  const bool fault = faultActive(state_);
  const uint16_t gridColor = fault ? scaleColor(kDimFaultRed, 150)
                                   : blendColor(kDeepBlue, kBlue, 90 + (activity * 36));
  const uint16_t brightColor = fault ? kFaultRed : blendColor(kBlue, kCyan, activity * 50);

  canvas_.drawCircle(kCenter, kCenter, 104, scaleColor(gridColor, 125));
  canvas_.drawCircle(kCenter, kCenter, 105, scaleColor(gridColor, 80));
  canvas_.drawCircle(kCenter, kCenter, 74, scaleColor(gridColor, 95));
  canvas_.drawCircle(kCenter, kCenter, 45, scaleColor(gridColor, 80));
  canvas_.drawCircle(kCenter, kCenter, 14, scaleColor(gridColor, 90));

  const int16_t drift = static_cast<int16_t>((now / (58 - (activity * 8))) % 360);
  drawArc(91, 1, drift + 12, drift + 86, scaleColor(brightColor, 145), false);
  drawArc(91, 1, drift + 184, drift + 230, scaleColor(gridColor, 135), false);
  drawArc(61, 1, -drift + 30, -drift + 96, scaleColor(gridColor, 155), false);
  drawArc(32, 0, drift * 2 + 210, drift * 2 + 280, scaleColor(brightColor, 125), false);

  for (uint8_t i = 0; i < 6; ++i) {
    const int16_t angle = (i * 60) + (fault ? static_cast<int16_t>((now / 90) % 12) - 6 : 0);
    drawRadialLine(angle, 18, 101, scaleColor(gridColor, i % 2 == 0 ? 80 : 55));
  }
}

void NavComputerMode::drawStars(uint32_t now) {
  const uint8_t activity = activityLevel(state_);
  const bool fault = faultActive(state_);
  const uint8_t starCount = 24 + (activity * 10) + (fault ? 8 : 0);
  const int16_t swirl = static_cast<int16_t>(now / (fault ? 11 : (34 - activity * 5)));

  for (uint8_t i = 0; i < starCount; ++i) {
    const uint32_t n = noise(i * 37U + 0x91U);
    const int16_t baseAngle = n % 360;
    const int16_t radius = 18 + ((n >> 9) % 84);
    const int16_t angle = baseAngle + swirl + (i * (activity + 1));
    const uint8_t pulse = triWave(now + (n & 0x1FF), 900 + ((n >> 12) & 0x1FF));
    const uint8_t amount =
        static_cast<uint8_t>((fault ? 80 : 45) + ((pulse * (fault ? 160 : 135)) / 255));
    const uint16_t color = fault && (i % 5 == 0) ? scaleColor(kFaultRed, amount)
                                                 : scaleColor(kWhite, amount);
    const int16_t x = radialX(radius, angle);
    const int16_t y = radialY(radius, angle);
    canvas_.drawPixel(x, y, color);
    if ((activity > 1 && pulse > 220) || (fault && pulse > 180)) {
      canvas_.drawPixel(x + 1, y, scaleColor(color, 110));
    }
  }
}

void NavComputerMode::drawSolution(uint32_t now) {
  const uint8_t activity = activityLevel(state_);
  const bool fault = faultActive(state_);
  const uint16_t cursorColor = fault ? kFaultRed : blendColor(kCyan, kWhite, activity * 42);
  const uint16_t lockColor = fault ? kDimFaultRed : blendColor(kBlue, kWhite, 45 + activity * 40);
  const int16_t speedDivisor = fault ? 7 : (28 - (activity * 5));
  int16_t cursorAngle = static_cast<int16_t>((now / speedDivisor) % 360);
  if (fault) {
    cursorAngle += static_cast<int16_t>((noise(now / 120) % 31) - 15);
  }

  drawAARadialLine(cursorAngle, 8, 105, scaleColor(cursorColor, fault ? 185 : 150));
  drawArc(104, 3, cursorAngle - 7, cursorAngle + 7, cursorColor, false);
  canvas_.fillCircle(radialX(54, cursorAngle + 180), radialY(54, cursorAngle + 180), 2,
                     scaleColor(cursorColor, 180));

  const uint8_t waypointCount = 2 + activity + (fault ? 1 : 0);
  for (uint8_t i = 0; i < waypointCount; ++i) {
    const uint32_t n = noise(0x5100U + i * 109U);
    const int16_t angle = (n % 360) + static_cast<int16_t>(now / (210 + i * 35));
    const int16_t radius = 30 + ((n >> 8) % 66);
    const int16_t x = radialX(radius, angle);
    const int16_t y = radialY(radius, angle);
    const uint8_t pulse = triWave(now + i * 180, fault ? 470 : 1200);
    const uint16_t color = scaleColor(lockColor, 85 + ((pulse * 150) / 255));
    drawWaypointMarker(x, y, color);
    canvas_.drawFastHLine(x - 6, y, 13, scaleColor(color, 135));
    canvas_.drawFastVLine(x, y - 6, 13, scaleColor(color, 135));
  }
}

void NavComputerMode::drawFault(uint32_t now) {
  const int16_t offset = static_cast<int16_t>((now / 35) % 28) - 14;
  drawArc(76, 2, 205 + offset, 310 + offset, scaleColor(kFaultRed, 170), false);
  drawArc(102, 1, 28 - offset, 80 - offset, scaleColor(kFaultRed, 210), false);
  drawRadialLine(135 + offset, 22, 101, scaleColor(kFaultRed, 150));
  drawRadialLine(318 - offset, 34, 95, scaleColor(kDimFaultRed, 190));
}

void NavComputerMode::drawWaypointMarker(int16_t x, int16_t y, uint16_t color) {
  uint16_t* stamp = scratchBuffer_.tile(0);
  if (stamp == nullptr) {
    canvas_.drawCircle(x, y, 4, color);
    return;
  }

  for (int16_t row = 0; row < kWaypointStampSize; ++row) {
    for (int16_t col = 0; col < kWaypointStampSize; ++col) {
      const uint8_t coverage = waypointCoverage[(row * kWaypointStampSize) + col];
      stamp[(row * RenderScratchBuffer::kTileSize) + col] =
          coverage == 0 ? 0 : (coverage == 4 ? color : scaleColor(color, coverage * 64));
    }
  }

  for (int16_t row = 0; row < kWaypointStampSize; ++row) {
    const int16_t targetY = y + row - kWaypointStampCenter;
    if (targetY < 0 || targetY >= kDisplaySize) {
      continue;
    }
    for (int16_t col = 0; col < kWaypointStampSize; ++col) {
      const int16_t targetX = x + col - kWaypointStampCenter;
      if (targetX < 0 || targetX >= kDisplaySize) {
        continue;
      }

      const uint8_t coverage = waypointCoverage[(row * kWaypointStampSize) + col];
      if (coverage > 0) {
        canvas_.drawPixel(targetX, targetY,
                          stamp[(row * RenderScratchBuffer::kTileSize) + col]);
      }
    }
  }
}

void NavComputerMode::drawArc(int16_t radius, int16_t halfWidth, int16_t startDeg,
                              int16_t endDeg, uint16_t color, bool antialias) {
  if (antialias) {
    drawing::drawAAArc(canvas_, kCenter, kCenter, radius, halfWidth, startDeg, endDeg, color);
    return;
  }

  for (int16_t width = -halfWidth; width <= halfWidth; ++width) {
    const int16_t drawRadius = radius + width;
    for (int16_t degree = startDeg; degree <= endDeg; ++degree) {
      canvas_.drawPixel(radialX(drawRadius, degree), radialY(drawRadius, degree), color);
    }
  }
}

void NavComputerMode::drawRadialLine(int16_t angleDeg, int16_t innerRadius, int16_t outerRadius,
                                     uint16_t color) {
  canvas_.drawLine(radialX(innerRadius, angleDeg), radialY(innerRadius, angleDeg),
                   radialX(outerRadius, angleDeg), radialY(outerRadius, angleDeg), color);
}

void NavComputerMode::drawAARadialLine(int16_t angleDeg, int16_t innerRadius,
                                       int16_t outerRadius, uint16_t color) {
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

void NavComputerMode::drawAAPixelMax(int16_t x, int16_t y, uint16_t color, uint8_t amount) {
  if (amount == 0 || x < 0 || x >= kDisplaySize || y < 0 || y >= kDisplaySize) {
    return;
  }

  const uint16_t scaled = amount >= 254 ? color : scaleColor(color, amount);
  uint16_t* pixels = displayBuffer_.pixels();
  const uint16_t existing = pixels[(y * kDisplaySize) + x];
  const uint8_t red = max<uint8_t>((existing >> 11) & 0x1F, (scaled >> 11) & 0x1F);
  const uint8_t green = max<uint8_t>((existing >> 5) & 0x3F, (scaled >> 5) & 0x3F);
  const uint8_t blue = max<uint8_t>(existing & 0x1F, scaled & 0x1F);
  pixels[(y * kDisplaySize) + x] = (red << 11) | (green << 5) | blue;
}

uint32_t NavComputerMode::noise(uint32_t value) const {
  value ^= value << 13;
  value ^= value >> 17;
  value ^= value << 5;
  return value + (state_ * 0x9E3779B9UL);
}
