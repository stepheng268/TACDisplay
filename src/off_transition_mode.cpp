#include "off_transition_mode.h"

#include "drawing_primitives.h"

namespace {
constexpr uint16_t rgb565(uint8_t red, uint8_t green, uint8_t blue) {
  return ((red & 0xF8) << 8) | ((green & 0xFC) << 3) | (blue >> 3);
}

constexpr uint16_t kBlack = rgb565(0, 0, 0);
constexpr uint16_t kDeepBlue = rgb565(0, 14, 48);
constexpr uint16_t kBlue = rgb565(0, 80, 255);
constexpr uint16_t kCyan = rgb565(0, 220, 255);
constexpr uint16_t kWhite = rgb565(255, 255, 255);
}  // namespace

OffTransitionMode::OffTransitionMode(Adafruit_GC9A01A& display,
                                     DisplayBuffer& displayBuffer)
    : display_(display), displayBuffer_(displayBuffer), canvas_(displayBuffer.canvas()) {}

void OffTransitionMode::begin(uint32_t now, uint8_t state) {
  startedMs_ = now;
  lastFrameMs_ = 0;
  state_ = state & 0x03;
  finished_ = false;
  backlightOff_ = false;
  draw(now);
}

void OffTransitionMode::tick(uint32_t now) {
  if (finished_ || now < lastFrameMs_ || now - lastFrameMs_ < kFrameIntervalMs) {
    return;
  }
  draw(now);
}

bool OffTransitionMode::finished() const {
  return finished_;
}

bool OffTransitionMode::shouldTurnBacklightOff() const {
  return backlightOff_;
}

uint16_t OffTransitionMode::scaleColor(uint16_t color, uint8_t amount) {
  const uint8_t red = ((color >> 11) & 0x1F) * 255 / 31;
  const uint8_t green = ((color >> 5) & 0x3F) * 255 / 63;
  const uint8_t blue = (color & 0x1F) * 255 / 31;
  return rgb565((red * amount) / 255, (green * amount) / 255, (blue * amount) / 255);
}

uint16_t OffTransitionMode::blendColor(uint16_t from, uint16_t to, uint8_t amount) {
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

uint8_t OffTransitionMode::easeInOut(uint8_t value) {
  const uint16_t v = value;
  const uint16_t eased = v < 128 ? (2 * v * v) / 255
                                 : 255 - (2 * (255 - v) * (255 - v)) / 255;
  return static_cast<uint8_t>(eased);
}

void OffTransitionMode::draw(uint32_t now) {
  lastFrameMs_ = now;
  const uint32_t elapsed = now - startedMs_;

  switch (state_) {
    case 0x01:
      drawStandby(now);
      break;
    case 0x02:
      drawWake(elapsed);
      break;
    case 0x03:
      drawSleep(elapsed);
      break;
    default:
      canvas_.fillScreen(kBlack);
      displayBuffer_.flushTo(display_);
      finished_ = true;
      backlightOff_ = true;
      break;
  }
}

void OffTransitionMode::drawStandby(uint32_t now) {
  canvas_.fillScreen(kBlack);

  const uint8_t pulse = easeInOut(static_cast<uint8_t>(((now / 9) % 256)));
  const uint16_t dim = scaleColor(kBlue, 52 + pulse / 6);
  const uint16_t accent = scaleColor(kCyan, 62 + pulse / 5);
  drawing::drawAACircle(canvas_, 120, 120, 83, 1, dim);
  drawing::drawAACircle(canvas_, 120, 120, 29, 1, scaleColor(accent, 95));

  const int16_t glint = 52 + static_cast<int16_t>((now / 45) % 136);
  canvas_.drawFastHLine(glint, 120, 18, scaleColor(kCyan, 95));
  canvas_.drawFastHLine(63, 93, 22, scaleColor(kBlue, 60));
  canvas_.drawFastHLine(155, 147, 22, scaleColor(kBlue, 60));
  canvas_.drawFastVLine(120, 100, 40, scaleColor(kDeepBlue, 180));

  displayBuffer_.flushTo(display_);
}

void OffTransitionMode::drawWake(uint32_t elapsed) {
  if (elapsed >= kWakeDurationMs) {
    state_ = 0x01;
    startedMs_ += kWakeDurationMs;
    drawStandby(startedMs_);
    return;
  }

  const uint8_t progress =
      easeInOut(static_cast<uint8_t>((min<uint32_t>(elapsed, kWakeDurationMs) * 255) /
                                     kWakeDurationMs));
  const int16_t aperture = 5 + (progress * 116) / 255;
  const uint16_t color = blendColor(kDeepBlue, kCyan, progress);

  canvas_.fillScreen(kBlack);
  drawShutter(aperture, scaleColor(kDeepBlue, 135));
  drawIris(progress, color, true);
  canvas_.drawFastHLine(24, max<int16_t>(0, 120 - aperture), 192, scaleColor(kCyan, 80));
  canvas_.drawFastHLine(24, min<int16_t>(239, 120 + aperture), 192, scaleColor(kCyan, 80));

  const int16_t sweepY = 38 + (progress * 164) / 255;
  canvas_.drawFastHLine(52, sweepY, 136, scaleColor(kWhite, 90 + progress / 2));

  displayBuffer_.flushTo(display_);
}

void OffTransitionMode::drawSleep(uint32_t elapsed) {
  if (elapsed >= kSleepDurationMs) {
    canvas_.fillScreen(kBlack);
    displayBuffer_.flushTo(display_);
    finished_ = true;
    backlightOff_ = true;
    return;
  }

  const uint32_t collapseElapsed = elapsed > 260 ? elapsed - 260 : 0;
  const uint32_t collapseDuration = kSleepDurationMs - 260;
  const uint8_t progress =
      easeInOut(static_cast<uint8_t>((min<uint32_t>(collapseElapsed, collapseDuration) * 255) /
                                     collapseDuration));
  const int16_t aperture = 121 - (progress * 116) / 255;
  const uint16_t color = blendColor(kCyan, kDeepBlue, progress);

  canvas_.fillScreen(kBlack);
  drawIris(255 - progress, color, true);
  drawShutter(aperture, scaleColor(kDeepBlue, 155));

  const int16_t sweepY = 202 - (progress * 164) / 255;
  canvas_.drawFastHLine(54, sweepY, 132, scaleColor(kCyan, 135 - progress / 4));
  if (elapsed < 260) {
    const uint8_t flash = static_cast<uint8_t>(255 - (elapsed * 120) / 260);
    drawing::drawAACircle(canvas_, 120, 120, 101, 1, scaleColor(kCyan, flash));
    canvas_.drawFastHLine(39, 120, 162, scaleColor(kWhite, flash / 2));
    canvas_.drawFastVLine(120, 39, 162, scaleColor(kCyan, flash / 3));
  }

  displayBuffer_.flushTo(display_);
}

void OffTransitionMode::drawShutter(int16_t aperture, uint16_t color) {
  const int16_t topHeight = max<int16_t>(0, 120 - aperture);
  const int16_t bottomY = min<int16_t>(239, 120 + aperture);

  for (int16_t y = 0; y < topHeight; y += 8) {
    canvas_.fillRect(0, y, 240, 5, scaleColor(color, 145));
    canvas_.drawFastHLine(0, y + 6, 240, scaleColor(kBlue, 45));
  }
  for (int16_t y = bottomY; y < 240; y += 8) {
    canvas_.fillRect(0, y, 240, 5, scaleColor(color, 145));
    canvas_.drawFastHLine(0, y + 6, 240, scaleColor(kBlue, 45));
  }

  canvas_.drawFastHLine(24, max<int16_t>(0, 120 - aperture), 192, scaleColor(kCyan, 80));
  canvas_.drawFastHLine(24, min<int16_t>(239, 120 + aperture), 192, scaleColor(kCyan, 80));
}

void OffTransitionMode::drawIris(uint8_t level, uint16_t color, bool antialiasRings) {
  const int16_t outer = 28 + (level * 72) / 255;
  const int16_t inner = 10 + (level * 22) / 255;
  if (antialiasRings) {
    drawing::drawAACircle(canvas_, 120, 120, outer - 12, 1, scaleColor(color, 70));
    drawing::drawAACircle(canvas_, 120, 120, outer, 1, scaleColor(color, 120));
    drawing::drawAACircle(canvas_, 120, 120, inner, 1, scaleColor(color, 180));
  } else {
    canvas_.drawCircle(120, 120, outer - 12, scaleColor(color, 70));
    canvas_.drawCircle(120, 120, outer, scaleColor(color, 120));
    canvas_.drawCircle(120, 120, outer + 1, scaleColor(color, 65));
    canvas_.drawCircle(120, 120, inner, scaleColor(color, 180));
    canvas_.drawCircle(120, 120, inner + 1, scaleColor(color, 90));
  }
  canvas_.drawFastHLine(120 - outer, 120, outer * 2, scaleColor(color, 80));
  canvas_.drawFastVLine(120, 120 - outer, outer * 2, scaleColor(color, 65));
}
