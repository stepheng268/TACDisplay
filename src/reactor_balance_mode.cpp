#include "reactor_balance_mode.h"

#include "drawing_primitives.h"

#include <math.h>

namespace {
constexpr float kPi = 3.14159265358979323846f;
constexpr int16_t kCenter = 120;

constexpr uint16_t rgb565(uint8_t red, uint8_t green, uint8_t blue) {
  return ((red & 0xF8) << 8) | ((green & 0xFC) << 3) | (blue >> 3);
}

constexpr uint16_t kBlack = rgb565(0, 0, 0);
constexpr uint16_t kDeepBlue = rgb565(0, 18, 70);
constexpr uint16_t kBlue = rgb565(0, 88, 255);
constexpr uint16_t kCyan = rgb565(0, 210, 255);
constexpr uint16_t kWhite = rgb565(255, 255, 255);
constexpr uint16_t kAmber = rgb565(255, 145, 0);
constexpr uint16_t kFaultRed = rgb565(255, 0, 0);
constexpr uint16_t kDimRed = rgb565(85, 0, 0);

int16_t cosQ8[360];
int16_t sinQ8[360];
bool trigTableReady = false;

uint8_t loadLevel(uint8_t state) {
  return state & 0x03;
}

bool imbalanceActive(uint8_t state) {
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

ReactorBalanceMode::ReactorBalanceMode(Adafruit_GC9A01A& display, DisplayBuffer& displayBuffer)
    : display_(display), displayBuffer_(displayBuffer), canvas_(displayBuffer.canvas()) {}

void ReactorBalanceMode::begin(uint32_t now, uint8_t state) {
  ensureTrigTable();
  lastFrameMs_ = 0;
  setState(state);
  draw(now);
}

void ReactorBalanceMode::tick(uint32_t now) {
  if (now - lastFrameMs_ < kFrameIntervalMs) {
    return;
  }
  lastFrameMs_ = now;
  draw(now);
}

void ReactorBalanceMode::setState(uint8_t state) {
  state_ = state & 0x07;
}

uint16_t ReactorBalanceMode::scaleColor(uint16_t color, uint8_t amount) {
  const uint8_t red = ((color >> 11) & 0x1F) * 255 / 31;
  const uint8_t green = ((color >> 5) & 0x3F) * 255 / 63;
  const uint8_t blue = (color & 0x1F) * 255 / 31;
  return rgb565((red * amount) / 255, (green * amount) / 255, (blue * amount) / 255);
}

uint16_t ReactorBalanceMode::blendColor(uint16_t from, uint16_t to, uint8_t amount) {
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

uint8_t ReactorBalanceMode::triWave(uint32_t value, uint32_t period) {
  const uint32_t position = value % period;
  const uint32_t halfPeriod = period / 2;
  const uint32_t level = position <= halfPeriod ? position : (period - position);
  return static_cast<uint8_t>((level * 255) / halfPeriod);
}

void ReactorBalanceMode::draw(uint32_t now) {
  canvas_.fillScreen(kBlack);
  drawFrame(now);
  drawLobes(now);
  drawTrimBars(now);
  drawCore(now);
  if (imbalanceActive(state_)) {
    drawImbalance(now);
  }
  displayBuffer_.flushTo(display_);
}

void ReactorBalanceMode::drawFrame(uint32_t now) {
  const uint8_t load = loadLevel(state_);
  const bool imbalance = imbalanceActive(state_);
  const uint16_t frame = imbalance ? scaleColor(kDimRed, 155)
                                   : blendColor(kDeepBlue, kBlue, 92 + load * 34);
  const uint16_t accent = imbalance ? kFaultRed : blendColor(kBlue, kCyan, 65 + load * 45);

  canvas_.drawCircle(kCenter, kCenter, 105, scaleColor(frame, 118));
  canvas_.drawCircle(kCenter, kCenter, 106, scaleColor(frame, 70));
  canvas_.drawCircle(kCenter, kCenter, 76, scaleColor(frame, 78));
  canvas_.drawCircle(kCenter, kCenter, 37, scaleColor(frame, 95));
  canvas_.drawCircle(kCenter, kCenter, 16, scaleColor(accent, 120));

  const int16_t rotation = static_cast<int16_t>((now / (45 - load * 6)) % 360);
  for (uint8_t i = 0; i < 6; ++i) {
    const int16_t angle = rotation + i * 60;
    drawRadialLine(angle, 42, 101, scaleColor(frame, i % 2 == 0 ? 115 : 70));
  }

  drawArc(94, 1, rotation + 20, rotation + 76, scaleColor(accent, 125));
  drawArc(94, 1, rotation + 200, rotation + 248, scaleColor(frame, 145));
}

void ReactorBalanceMode::drawLobes(uint32_t now) {
  const uint8_t load = loadLevel(state_);
  const bool imbalance = imbalanceActive(state_);
  const uint16_t normal = blendColor(kBlue, kWhite, load * 34);
  const uint16_t hot = imbalance ? kFaultRed : blendColor(kCyan, kWhite, 45 + load * 40);
  const int16_t wobble = imbalance ? static_cast<int16_t>((noise(now / 80) % 13) - 6) : 0;

  for (uint8_t lobe = 0; lobe < 3; ++lobe) {
    const int16_t baseAngle = 90 + lobe * 120;
    const uint8_t pulse = triWave(now + lobe * 270, imbalance ? 620 : (1250 - load * 180));
    const int16_t reach = 48 + load * 5 + ((pulse * (imbalance ? 12 : 7)) / 255);
    const int16_t angle = baseAngle + (lobe == 0 ? wobble : -wobble / 2);
    const uint16_t color =
        imbalance && lobe == ((now / 740) % 3) ? hot : scaleColor(normal, 145 + pulse / 3);

    drawRadialLine(angle, 22, reach + 32, scaleColor(color, 150));
    drawArc(reach, 4, angle - 22, angle + 22, color);
    drawArc(reach + 10, 1, angle - 15, angle + 15, scaleColor(color, 145));
    canvas_.fillCircle(radialX(reach + 3, angle), radialY(reach + 3, angle), 3,
                       scaleColor(color, 190));
  }
}

void ReactorBalanceMode::drawTrimBars(uint32_t now) {
  const uint8_t load = loadLevel(state_);
  const bool imbalance = imbalanceActive(state_);
  const uint16_t barBase = imbalance ? blendColor(kFaultRed, kAmber, 55)
                                     : blendColor(kBlue, kCyan, 70 + load * 35);
  const uint8_t barCount = 18;
  const int16_t phase = static_cast<int16_t>(now / (80 - load * 12));

  for (uint8_t i = 0; i < barCount; ++i) {
    const int16_t angle = (i * 360) / barCount;
    const uint8_t pulse = triWave(now + i * 90 + (noise(i) & 0xFF), 920);
    const bool emphasized = (i + phase / 3) % 6 == 0;
    const int16_t inner = 82;
    const int16_t outer = inner + 5 + ((pulse * (emphasized ? 16 : 8)) / 255);
    const uint16_t color = scaleColor(barBase, emphasized ? 210 : 100 + pulse / 2);
    drawRadialLine(angle, inner, outer, color);
  }
}

void ReactorBalanceMode::drawCore(uint32_t now) {
  const uint8_t load = loadLevel(state_);
  const bool imbalance = imbalanceActive(state_);
  const uint8_t pulse = triWave(now, imbalance ? 480 : (1500 - load * 220));
  const uint16_t core = imbalance ? kFaultRed : blendColor(kBlue, kCyan, load * 46);
  const uint16_t hot = imbalance ? kWhite : blendColor(kCyan, kWhite, 65 + load * 42);
  const int16_t baseRadius = 13 + (load * 2);
  const int16_t pulseRadius = imbalance ? 10 : (4 + load * 3);
  const int16_t radius = baseRadius + ((pulse * pulseRadius) / 255);

  canvas_.fillCircle(kCenter, kCenter, radius + 10, scaleColor(core, 34));
  canvas_.fillCircle(kCenter, kCenter, radius + 5, scaleColor(core, 78));
  canvas_.fillCircle(kCenter, kCenter, radius, scaleColor(core, 140));
  canvas_.fillCircle(kCenter, kCenter, max<int16_t>(4, radius - 6), scaleColor(hot, 140));
  drawing::drawAACircle(canvas_, kCenter, kCenter, radius + 13, 1, scaleColor(hot, 125));
}

void ReactorBalanceMode::drawImbalance(uint32_t now) {
  const int16_t offset = static_cast<int16_t>((now / 42) % 36) - 18;
  const uint8_t activeLobe = (now / 740) % 3;
  const int16_t angle = 90 + activeLobe * 120;

  drawArc(103, 2, angle - 25 + offset, angle + 38 + offset, scaleColor(kFaultRed, 220));
  drawArc(67, 2, angle + 145 - offset, angle + 214 - offset, scaleColor(kFaultRed, 150));
  drawRadialLine(angle + offset, 28, 104, scaleColor(kFaultRed, 160));
  canvas_.drawLine(50 + offset, 52, 190 + offset, 188, scaleColor(kDimRed, 170));
}

void ReactorBalanceMode::drawArc(int16_t radius, int16_t halfWidth, int16_t startDeg,
                                 int16_t endDeg, uint16_t color) {
  for (int16_t width = -halfWidth; width <= halfWidth; ++width) {
    const int16_t drawRadius = radius + width;
    for (int16_t degree = startDeg; degree <= endDeg; ++degree) {
      canvas_.drawPixel(radialX(drawRadius, degree), radialY(drawRadius, degree), color);
    }
  }
}

void ReactorBalanceMode::drawRadialLine(int16_t angleDeg, int16_t innerRadius,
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

void ReactorBalanceMode::drawAAPixelMax(int16_t x, int16_t y, uint16_t color, uint8_t amount) {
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

uint32_t ReactorBalanceMode::noise(uint32_t value) const {
  value ^= value << 13;
  value ^= value >> 17;
  value ^= value << 5;
  return value + (state_ * 0xA511E9B3UL);
}
