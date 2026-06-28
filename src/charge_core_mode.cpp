#include "charge_core_mode.h"

#include "drawing_primitives.h"

#include <math.h>

namespace {
constexpr int16_t kDisplaySize = 240;
constexpr int16_t kCenter = kDisplaySize / 2;
constexpr float kPi = 3.14159265358979323846f;

constexpr uint16_t rgb565(uint8_t red, uint8_t green, uint8_t blue) {
  return ((red & 0xF8) << 8) | ((green & 0xFC) << 3) | (blue >> 3);
}

constexpr uint16_t kBlack = rgb565(0, 0, 0);
constexpr uint16_t kDeepBlue = rgb565(0, 18, 70);
constexpr uint16_t kCoreBlue = rgb565(0, 100, 255);
constexpr uint16_t kBrightBlue = rgb565(34, 150, 255);
constexpr uint16_t kCyan = rgb565(0, 210, 255);
constexpr uint16_t kWhite = rgb565(255, 255, 255);
constexpr uint16_t kFaultRed = rgb565(255, 0, 0);

int16_t cosQ8[360];
int16_t sinQ8[360];
bool trigTableReady = false;

uint8_t powerLevel(uint8_t state) {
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

int16_t radialX(int16_t radius, int16_t degrees) {
  return kCenter + static_cast<int16_t>((cosQ8[normalizeDegrees(degrees)] * radius) / 256);
}

int16_t radialY(int16_t radius, int16_t degrees) {
  return kCenter + static_cast<int16_t>((sinQ8[normalizeDegrees(degrees)] * radius) / 256);
}
}  // namespace

ChargeCoreMode::ChargeCoreMode(Adafruit_GC9A01A& display, DisplayBuffer& displayBuffer)
    : display_(display), displayBuffer_(displayBuffer), canvas_(displayBuffer.canvas()) {}

void ChargeCoreMode::begin(uint32_t now, bool demoEnabled) {
  ensureTrigTable();
  lastFrameMs_ = 0;
  demoStartMs_ = now;
  demoIndex_ = 0;
  demoEnabled_ = demoEnabled;
  applyState(0);
  draw(now);
}

void ChargeCoreMode::tick(uint32_t now) {
  if (now - lastFrameMs_ < kFrameIntervalMs) {
    return;
  }
  lastFrameMs_ = now;

  updateDemoState(now);
  draw(now);
}

void ChargeCoreMode::setState(uint8_t state) {
  demoEnabled_ = false;
  applyState(state);
}

void ChargeCoreMode::applyState(uint8_t state) {
  state_ = state & 0x07;
}

uint16_t ChargeCoreMode::scaleColor(uint16_t color, uint8_t amount) {
  const uint8_t red = ((color >> 11) & 0x1F) * 255 / 31;
  const uint8_t green = ((color >> 5) & 0x3F) * 255 / 63;
  const uint8_t blue = (color & 0x1F) * 255 / 31;
  return rgb565((red * amount) / 255, (green * amount) / 255, (blue * amount) / 255);
}

uint16_t ChargeCoreMode::blendColor(uint16_t from, uint16_t to, uint8_t amount) {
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

uint8_t ChargeCoreMode::triWave(uint32_t value, uint32_t period) {
  const uint32_t position = value % period;
  const uint32_t halfPeriod = period / 2;
  const uint32_t level = position <= halfPeriod ? position : (period - position);
  return static_cast<uint8_t>((level * 255) / halfPeriod);
}

float ChargeCoreMode::degreesToRadians(int16_t degrees) {
  return static_cast<float>(degrees) * kPi / 180.0f;
}

void ChargeCoreMode::updateDemoState(uint32_t now) {
  if (!demoEnabled_) {
    return;
  }

  const uint32_t interval = demoIndex_ < 4 ? kDemoStateMs : kFaultDemoMs;
  if (now - demoStartMs_ < interval) {
    return;
  }

  demoStartMs_ = now;
  demoIndex_ = (demoIndex_ + 1) % 5;
  applyState(demoIndex_ < 4 ? demoIndex_ : 0x07);
  Serial.print("Charge core demo state: ");
  Serial.println(state_);
}

void ChargeCoreMode::draw(uint32_t now) {
  const uint8_t power = powerLevel(state_);
  const bool fault = faultActive(state_);
  const uint8_t segmentPower = fault ? 1 : 0;
  const int8_t ringDirection = fault ? -1 : 1;
  const uint16_t ringBase =
      fault ? kFaultRed : blendColor(kDeepBlue, kBrightBlue, 110 + (power * 38));
  const uint16_t ringBright =
      fault ? kFaultRed : blendColor(kCoreBlue, kWhite, power * 42);
  const uint16_t gridColor = blendColor(kDeepBlue, kCoreBlue, 70 + (power * 36));

  canvas_.fillScreen(kBlack);
  canvas_.drawCircle(kCenter, kCenter, 104, scaleColor(gridColor, 95));
  canvas_.drawCircle(kCenter, kCenter, 105, scaleColor(gridColor, 60));
  canvas_.drawCircle(kCenter, kCenter, 72, scaleColor(gridColor, 42 + (power * 18)));

  const uint8_t trackAmount = fault ? 18 : static_cast<uint8_t>(22 + (power * 3));
  canvas_.drawCircle(kCenter, kCenter, 48, scaleColor(ringBright, trackAmount));
  canvas_.drawCircle(kCenter, kCenter, 65, scaleColor(ringBase, trackAmount));
  canvas_.drawCircle(kCenter, kCenter, 84, scaleColor(ringBright, trackAmount - 4));
  canvas_.drawCircle(kCenter, kCenter, 102, scaleColor(ringBase, trackAmount - 6));

  drawRing(now, 48, 4, 3 + segmentPower, 48 + (segmentPower * 2),
           static_cast<int16_t>((now / (12 - (power * 2))) % 360), ringDirection,
           ringBright);
  drawRing(now, 65, 4, 4 + segmentPower, 42 + (segmentPower * 2),
           static_cast<int16_t>(((now / (17 - (power * 3))) + 31) % 360), ringDirection,
           ringBase);
  drawRing(now, 84, 4, 5 + segmentPower, 34 + (segmentPower * 2),
           static_cast<int16_t>(((now / (22 - (power * 4))) + 67) % 360), ringDirection,
           scaleColor(ringBright, 190));
  drawRing(now, 102, 3, 6 + segmentPower, 28 + segmentPower,
           static_cast<int16_t>(((now / (27 - (power * 5))) + 103) % 360), ringDirection,
           scaleColor(ringBase, 165));

  drawOuterTicks(now);
  drawCore(now);
  if (fault) {
    drawFaultOverlay(now);
  }

  displayBuffer_.flushTo(display_);
}

void ChargeCoreMode::drawCore(uint32_t now) {
  const uint8_t power = powerLevel(state_);
  const bool fault = faultActive(state_);
  const uint8_t pulse = triWave(now, fault ? 520 : (1350 - (power * 230)));
  const int16_t baseRadius = 22 + (power * 2);
  const int16_t pulseRadius = baseRadius + ((pulse * (7 + power)) / 255);
  const uint16_t coreColor = fault ? kFaultRed : blendColor(kCoreBlue, kCyan, power * 42);
  const uint16_t hotColor = fault ? kWhite : blendColor(kCyan, kWhite, 50 + (power * 48));

  for (int16_t radius = pulseRadius + 10; radius >= 5; --radius) {
    const uint8_t amount = radius > pulseRadius ? 48 : static_cast<uint8_t>(245 - radius * 4);
    canvas_.fillCircle(kCenter, kCenter, radius, scaleColor(coreColor, amount));
  }

  for (uint8_t i = 0; i < 54 + (power * 10); ++i) {
    const uint32_t n = noise(i + (now / 57));
    const int16_t angle = n % 360;
    const int16_t radius = 5 + ((n >> 9) % (pulseRadius + 11));
    canvas_.drawPixel(radialX(radius, angle), radialY(radius, angle),
                      (n & 0x08) ? hotColor : coreColor);
  }

  drawing::drawAACircle(canvas_, kCenter, kCenter, pulseRadius + 2, 1,
                        scaleColor(hotColor, 185));
  drawing::drawAACircle(canvas_, kCenter, kCenter, pulseRadius + 8, 1,
                        scaleColor(coreColor, 105));
}

void ChargeCoreMode::drawRing(uint32_t now, int16_t radius, int16_t halfWidth,
                              int16_t segmentCount, int16_t segmentLength,
                              int16_t degreesOffset, int8_t direction, uint16_t color) {
  const bool fault = faultActive(state_);
  const int16_t spacing = 360 / segmentCount;

  for (int16_t segment = 0; segment < segmentCount; ++segment) {
    if (fault && ((segment + (now / 180)) % 5 == 0)) {
      continue;
    }

    const int16_t centerDeg = degreesOffset + (direction * segment * spacing);
    const int16_t halfLength = segmentLength / 2;
    for (int16_t width = -halfWidth; width <= halfWidth; ++width) {
      const int16_t drawRadius = radius + width;
      for (int16_t deg = centerDeg - halfLength; deg <= centerDeg + halfLength; ++deg) {
        canvas_.drawPixel(radialX(drawRadius, deg), radialY(drawRadius, deg), color);
      }
    }
  }
}

void ChargeCoreMode::drawOuterTicks(uint32_t now) {
  const uint8_t power = powerLevel(state_);
  const uint8_t tickCount = 18 + (power * 6);
  const uint16_t tickColor = blendColor(kCoreBlue, kWhite, power * 45);

  for (uint8_t tick = 0; tick < tickCount; ++tick) {
    const bool lit = ((tick + (now / (220 - power * 35))) % (4 - min<uint8_t>(power, 2))) != 0;
    const uint16_t color = lit ? tickColor : scaleColor(tickColor, 65);
    const int16_t angleDeg = (tick * 360) / tickCount;
    drawing::drawAALine(canvas_, radialX(100, angleDeg), radialY(100, angleDeg),
                        radialX(106, angleDeg), radialY(106, angleDeg), 0, color);
  }
}

void ChargeCoreMode::drawFaultOverlay(uint32_t now) {
  if ((now / 170) % 3 == 0) {
    canvas_.drawCircle(kCenter, kCenter, 88, scaleColor(kFaultRed, 190));
    canvas_.drawCircle(kCenter, kCenter, 89, scaleColor(kFaultRed, 140));
  }

  const int16_t slashOffset = static_cast<int16_t>((now / 80) % 34) - 17;
  canvas_.drawLine(44 + slashOffset, 52, 188 + slashOffset, 196, scaleColor(kFaultRed, 150));
}

uint32_t ChargeCoreMode::noise(uint32_t x) const {
  x ^= x << 13;
  x ^= x >> 17;
  x ^= x << 5;
  return x + (state_ * 0x45D9F3B);
}
