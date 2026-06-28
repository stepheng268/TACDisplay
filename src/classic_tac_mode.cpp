#include "classic_tac_mode.h"

#include "drawing_primitives.h"

#include <Adafruit_GFX.h>
#include <math.h>

namespace {
constexpr int16_t kDisplaySize = 240;
constexpr int16_t kCenter = kDisplaySize / 2;

constexpr uint16_t rgb565(uint8_t red, uint8_t green, uint8_t blue) {
  return ((red & 0xF8) << 8) | ((green & 0xFC) << 3) | (blue >> 3);
}

constexpr uint16_t kTacticalBlue = rgb565(0, 74, 255);
constexpr uint16_t kAmber = rgb565(255, 140, 0);
constexpr uint16_t kInterestOrange = rgb565(255, 92, 0);
constexpr uint16_t kDimAlertRed = rgb565(85, 0, 0);
constexpr uint16_t kDimTacticalBlue = rgb565(0, 24, 92);
constexpr int16_t kStatusAreaX = 28;
constexpr int16_t kStatusAreaY = 128;
constexpr int16_t kStatusAreaWidth = 92;
constexpr int16_t kStatusAreaHeight = 84;
constexpr int32_t kFixedShift = 8;
constexpr int32_t kFixedOne = 1 << kFixedShift;

constexpr ClassicTacMode::ArcSpec kArcs[] = {
    {300, 380, 30, 0},
    {300, 380, 30, 0},
    {55, 240, 30, 0},
    {55, 90, 45, 0},
    {180, 380, 45, 0},
};

constexpr ClassicTacMode::LineSpec kRadialLines[] = {
    {kCenter + 16, kCenter + 18, 67, 55},
    {kCenter + 21, kCenter + 9, 67, 15},
    {kCenter + 21, kCenter - 9, 67, 345},
    {kCenter + 12, kCenter - 18, 67, 295},
    {kCenter - 12, kCenter - 18, 67, 240},
    {kCenter - 19, kCenter - 9, 67, 200},
};

constexpr ClassicTacMode::ContactSpec kContacts[] = {
    {kCenter - 50, kCenter - 50, 20, 8, 55},
    {kCenter - 40, kCenter - 50, 8, 4, 55},
    {kCenter - 25, kCenter - 50, 20, 9, 60},
    {kCenter - 22, kCenter - 60, 7, 5, 60},
    {kCenter - 5, kCenter - 70, 20, 8, 90},
    {kCenter - 12, kCenter - 70, 8, 5, 90},
    {kCenter + 5, kCenter - 80, 20, 5, 90},
    {kCenter + 10, kCenter - 89, 3, 12, 90},
    {kCenter + 17, kCenter - 75, 8, 8, 105},
    {kCenter + 28, kCenter - 70, 35, 6, 112},
    {kCenter + 40, kCenter - 65, 10, 6, 112},
    {kCenter + 50, kCenter - 68, 15, 6, 117},
    {kCenter + 61, kCenter - 68, 5, 10, 117},
    {kCenter + 68, kCenter - 50, 25, 10, 140},
    {kCenter + 75, kCenter - 40, 6, 7, 150},
    {kCenter + 67, kCenter - 29, 35, 4, 163},
    {kCenter + 75, kCenter - 17, 30, 5, 166},
    {kCenter + 65, kCenter - 6, 10, 8, 180},
    {kCenter + 75, kCenter + 6, 10, 8, 180},
    {kCenter + 85, kCenter + 20, 13, 6, 196},
    {kCenter + 60, kCenter + 25, 44, 4, 196},
    {kCenter + 55, kCenter + 40, 15, 10, 215},
    {kCenter + 60, kCenter + 50, 4, 20, 215},
    {kCenter + 55, kCenter + 60, 14, 4, 238},
};

constexpr ClassicTacMode::ContactSpec kGhostContacts[] = {
    {kCenter - 70, kCenter - 15, 25, 10, 17},
    {kCenter + 25, kCenter + 65, 25, 20, 250},
};

constexpr ClassicTacMode::TextLine kStatusLines[] = {
    {30, 140, "com"},
    {35, 160, "radar"},
    {44, 180, "track"},
    {70, 200, "on"},
};

template <typename T, size_t N>
constexpr size_t countOf(const T (&)[N]) {
  return N;
}
}  // namespace

ClassicTacMode::ClassicTacMode(Adafruit_GC9A01A& display, DisplayBuffer& displayBuffer,
                               RenderScratchBuffer& scratchBuffer)
    : display_(display),
      displayBuffer_(displayBuffer),
      scratchBuffer_(scratchBuffer),
      canvas_(displayBuffer.canvas()) {}

void ClassicTacMode::begin(uint8_t phaseSelect) {
  lastFrameMs_ = 0;
  phaseStartMs_ = millis();
  lastContactEffectMs_ = 0;
  phase_ = Phase::StatusFade;
  interestContactCount_ = 0;
  alertContactCount_ = 0;
  interestJitterX_ = 0;
  interestJitterY_ = 0;
  alertFlickerMask_ = 0x01;
  alertWhiteMix_ = 0;
  manualPhase_ = false;

  drawStaticTac();
  switch (phaseSelect & 0x03) {
    case 0x01:
      enterManualPhase(Phase::StatusFade, phaseStartMs_);
      break;
    case 0x02:
      enterManualPhase(Phase::InterestHighlight, phaseStartMs_);
      break;
    case 0x03:
      enterManualPhase(Phase::AlertCluster, phaseStartMs_);
      break;
    default:
      enterPhase(Phase::StatusFade, phaseStartMs_);
      break;
  }
  flushDisplay();
}

void ClassicTacMode::tick(uint32_t now) {
  if (now - lastFrameMs_ < kFrameIntervalMs) {
    return;
  }
  lastFrameMs_ = now;

  updateAnimation(now);
}

float ClassicTacMode::degreesToRadians(int16_t degrees) {
  return static_cast<float>(degrees) * kPi / 180.0f;
}

uint16_t ClassicTacMode::redAlertColor(uint32_t phaseElapsed) const {
  const uint8_t fade = manualPhase_ ? 0 : alertExitFade(phaseElapsed);
  const uint8_t intensity =
      (static_cast<uint16_t>(alertBeatIntensity(phaseElapsed)) *
       (255 - fade)) /
      255;
  return rgb565(intensity, 0, 0);
}

uint16_t ClassicTacMode::statusTextColor(uint32_t elapsed, uint32_t period) const {
  const uint8_t intensity = beatIntensity(elapsed, period, 35, 255);
  return scaleColor(kAmber, intensity, 255);
}

uint16_t ClassicTacMode::interestTextColor(uint32_t elapsed) const {
  const uint8_t intensity = max<uint8_t>(90, alertBeatIntensity(elapsed));
  return scaleColor(kAmber, intensity, 255);
}

uint8_t ClassicTacMode::beatIntensity(uint32_t elapsed, uint32_t period, uint8_t low,
                                      uint8_t high) {
  const uint32_t cyclePosition = elapsed % period;
  const uint32_t halfCycle = period / 2;
  const uint32_t rising = cyclePosition <= halfCycle ? cyclePosition : (period - cyclePosition);
  return static_cast<uint8_t>(low + ((rising * (high - low)) / halfCycle));
}

uint8_t ClassicTacMode::alertBeatIntensity(uint32_t elapsed) {
  const uint32_t cyclePosition = elapsed % kAlertTextBeatMs;
  const uint32_t riseMs = 180;
  const uint32_t holdMs = 260;
  const uint32_t fallMs = 320;
  constexpr uint8_t kLow = 35;
  constexpr uint8_t kHigh = 255;

  if (cyclePosition < riseMs) {
    const uint32_t t = cyclePosition;
    return static_cast<uint8_t>(kLow + (((kHigh - kLow) * t * t) / (riseMs * riseMs)));
  }

  if (cyclePosition < riseMs + holdMs) {
    return kHigh;
  }

  if (cyclePosition < riseMs + holdMs + fallMs) {
    const uint32_t t = cyclePosition - riseMs - holdMs;
    const uint32_t remaining = fallMs - t;
    return static_cast<uint8_t>(kLow + (((kHigh - kLow) * remaining * remaining) /
                                        (fallMs * fallMs)));
  }

  return kLow;
}

uint8_t ClassicTacMode::alertExitFade(uint32_t elapsed) {
  if (elapsed + kAlertExitFadeMs <= kAlertMs) {
    return 0;
  }

  const uint32_t fadeElapsed = min<uint32_t>(elapsed - (kAlertMs - kAlertExitFadeMs),
                                            kAlertExitFadeMs);
  return static_cast<uint8_t>((fadeElapsed * fadeElapsed * 255) /
                              (kAlertExitFadeMs * kAlertExitFadeMs));
}

uint16_t ClassicTacMode::scaleColor(uint16_t color, uint8_t coverage, uint8_t maxCoverage) {
  const uint8_t red = ((color >> 11) & 0x1F) * 255 / 31;
  const uint8_t green = ((color >> 5) & 0x3F) * 255 / 63;
  const uint8_t blue = (color & 0x1F) * 255 / 31;

  return rgb565(
      (red * coverage) / maxCoverage,
      (green * coverage) / maxCoverage,
      (blue * coverage) / maxCoverage);
}

uint16_t ClassicTacMode::blendToWhite(uint16_t color, uint8_t amount) {
  return blendColor(color, GC9A01A_WHITE, amount);
}

uint16_t ClassicTacMode::blendColor(uint16_t from, uint16_t to, uint8_t amount) {
  const uint8_t fromRed = ((from >> 11) & 0x1F) * 255 / 31;
  const uint8_t fromGreen = ((from >> 5) & 0x3F) * 255 / 63;
  const uint8_t fromBlue = (from & 0x1F) * 255 / 31;
  const uint8_t toRed = ((to >> 11) & 0x1F) * 255 / 31;
  const uint8_t toGreen = ((to >> 5) & 0x3F) * 255 / 63;
  const uint8_t toBlue = (to & 0x1F) * 255 / 31;

  return rgb565(
      fromRed + (((toRed - fromRed) * amount) / 255),
      fromGreen + (((toGreen - fromGreen) * amount) / 255),
      fromBlue + (((toBlue - fromBlue) * amount) / 255));
}

void ClassicTacMode::drawLineAtAngle(const LineSpec& line, uint16_t color) {
  const float angle = degreesToRadians(line.degrees);
  const int16_t x2 = line.x + static_cast<int16_t>(line.length * cosf(angle));
  const int16_t y2 = line.y + static_cast<int16_t>(line.length * sinf(angle));
  drawing::drawAALine(canvas_, line.x, line.y, x2, y2, 0, color);
}

void ClassicTacMode::drawRotatedRect(const ContactSpec& contact, uint16_t color) {
  constexpr int16_t kSamplesPerAxis = 4;
  constexpr int16_t kMaxCoverage = kSamplesPerAxis * kSamplesPerAxis;
  constexpr int16_t kSampleOffsets[kSamplesPerAxis] = {32, 96, 160, 224};

  const float angle = degreesToRadians(contact.degrees);
  const int32_t sinAngle = static_cast<int32_t>(sinf(angle) * kFixedOne);
  const int32_t cosAngle = static_cast<int32_t>(cosf(angle) * kFixedOne);
  const int32_t halfWidth = (static_cast<int32_t>(contact.width) * kFixedOne) / 2;
  const int32_t halfHeight = (static_cast<int32_t>(contact.height) * kFixedOne) / 2;
  const float halfWidthFloat = contact.width / 2.0f;
  const float halfHeightFloat = contact.height / 2.0f;
  const int16_t halfDiagonal =
      static_cast<int16_t>(
          ceilf(sqrtf((halfWidthFloat * halfWidthFloat) + (halfHeightFloat * halfHeightFloat)))) +
      1;
  const int16_t minX = max<int16_t>(0, contact.x - halfDiagonal);
  const int16_t maxX = min<int16_t>(kDisplaySize - 1, contact.x + halfDiagonal);
  const int16_t minY = max<int16_t>(0, contact.y - halfDiagonal);
  const int16_t maxY = min<int16_t>(kDisplaySize - 1, contact.y + halfDiagonal);

  for (int16_t screenY = minY; screenY <= maxY; ++screenY) {
    int16_t spanLength = 0;

    for (int16_t screenX = minX; screenX <= maxX; ++screenX) {
      uint8_t coverage = 0;

      for (int16_t sampleY = 0; sampleY < kSamplesPerAxis; ++sampleY) {
        for (int16_t sampleX = 0; sampleX < kSamplesPerAxis; ++sampleX) {
          const int32_t dx =
              ((static_cast<int32_t>(screenX - contact.x) << kFixedShift) +
               kSampleOffsets[sampleX]);
          const int32_t dy =
              ((static_cast<int32_t>(screenY - contact.y) << kFixedShift) +
               kSampleOffsets[sampleY]);
          const int32_t localX = ((dx * cosAngle) + (dy * sinAngle)) >> kFixedShift;
          const int32_t localY = ((-dx * sinAngle) + (dy * cosAngle)) >> kFixedShift;

          if (abs(localX) <= halfWidth && abs(localY) <= halfHeight) {
            ++coverage;
          }
        }
      }

      if (coverage > 0) {
        canvas_.drawPixel(
            screenX, screenY,
            coverage == kMaxCoverage ? color : scaleColor(color, coverage, kMaxCoverage));
        ++spanLength;
      }
    }
    (void)spanLength;
  }
}

void ClassicTacMode::drawArc(const ArcSpec& arc, uint16_t color) {
  drawing::drawAAArc(canvas_, kCenter, kCenter, arc.radius, arc.halfWidth, arc.startDeg,
                     arc.endDeg, color);
}

void ClassicTacMode::drawCircleCentered(int16_t radius, int16_t halfWidth, uint16_t color) {
  drawing::drawAACircle(canvas_, kCenter, kCenter, radius, halfWidth, color);
}

void ClassicTacMode::drawStatusWords(uint8_t wordCount, uint16_t color) {
  canvas_.setFont();
  canvas_.setTextSize(1);
  canvas_.setTextColor(color);
  for (uint8_t i = 0; i < wordCount; ++i) {
    canvas_.setCursor(kStatusLines[i].x, kStatusLines[i].y);
    canvas_.print(kStatusLines[i].text);
  }
}

void ClassicTacMode::clearStatusArea() {
  canvas_.fillRect(kStatusAreaX, kStatusAreaY, kStatusAreaWidth, kStatusAreaHeight,
                   GC9A01A_BLACK);
}

void ClassicTacMode::drawAlertText(uint16_t color) {
  canvas_.setFont();
  canvas_.setTextSize(1);
  canvas_.setTextColor(color);
  canvas_.setCursor(42, 172);
  canvas_.print("alert");
}

void ClassicTacMode::drawStaticTac() {
  canvas_.fillScreen(GC9A01A_BLACK);

  drawCircleCentered(kCenter - 17, 3, kTacticalBlue);
  drawCircleCentered(15, 1, kTacticalBlue);

  canvas_.drawFastVLine(kCenter, 0, kDisplaySize, kTacticalBlue);
  canvas_.drawFastVLine(kCenter + 1, 0, kDisplaySize, kTacticalBlue);
  canvas_.drawFastHLine(0, kCenter, kDisplaySize, kTacticalBlue);
  canvas_.drawFastHLine(0, kCenter + 1, kDisplaySize, kTacticalBlue);

  for (const ArcSpec& arc : kArcs) {
    drawArc(arc, kTacticalBlue);
  }

  for (const LineSpec& line : kRadialLines) {
    drawLineAtAngle(line, kTacticalBlue);
  }

  for (const ContactSpec& contact : kContacts) {
    drawRotatedRect(contact, GC9A01A_WHITE);
  }

  for (const ContactSpec& contact : kGhostContacts) {
    drawRotatedRect(contact, kDimTacticalBlue);
  }

  clearStatusArea();
}

void ClassicTacMode::flushDisplay() {
  displayBuffer_.flushTo(display_);
}

void ClassicTacMode::flushRect(int16_t x, int16_t y, int16_t width, int16_t height) {
  displayBuffer_.flushRectTo(display_, x, y, width, height);
}

void ClassicTacMode::updateAnimation(uint32_t now) {
  const uint32_t rawPhaseElapsed = now - phaseStartMs_;
  const uint32_t phaseElapsed =
      manualPhase_ && phase_ == Phase::AlertCluster
          ? rawPhaseElapsed % (kAlertMs - kAlertExitFadeMs)
          : rawPhaseElapsed;

  switch (phase_) {
    case Phase::StatusFade: {
      if (!manualPhase_ && phaseElapsed >= kStatusFadeMs) {
        enterPhase(Phase::InterestHighlight, now);
        return;
      }
      clearStatusArea();
      drawStatusWords(4, statusTextColor(phaseElapsed, kInitialTextBeatMs));
      flushRect(kStatusAreaX, kStatusAreaY, kStatusAreaWidth, kStatusAreaHeight);
      break;
    }

    case Phase::InterestHighlight: {
      if (!manualPhase_ && phaseElapsed >= kInterestMs) {
        enterPhase(Phase::AlertCluster, now);
        return;
      }
      updateInterestJitter(now);
      clearStatusArea();
      drawStatusWords(4, interestTextColor(phaseElapsed));
      flushRect(kStatusAreaX, kStatusAreaY, kStatusAreaWidth, kStatusAreaHeight);
      break;
    }

    case Phase::AlertCluster:
      if (!manualPhase_ && phaseElapsed >= kAlertMs) {
        enterPhase(Phase::StatusFade, now);
        return;
      }
      alertWhiteMix_ = manualPhase_ ? 0 : alertExitFade(phaseElapsed);
      updateAlertFlicker(now);
      clearStatusArea();
      drawAlertText(redAlertColor(phaseElapsed));
      flushRect(kStatusAreaX, kStatusAreaY, kStatusAreaWidth, kStatusAreaHeight);
      break;
  }
}

void ClassicTacMode::enterPhase(Phase phase, uint32_t now) {
  enterPhase(phase, now, false);
}

void ClassicTacMode::enterManualPhase(Phase phase, uint32_t now) {
  enterPhase(phase, now, true);
}

void ClassicTacMode::enterPhase(Phase phase, uint32_t now, bool manual) {
  manualPhase_ = manual;
  phase_ = phase;
  phaseStartMs_ = now;
  lastContactEffectMs_ = now;

  drawStaticTac();

  switch (phase_) {
    case Phase::StatusFade:
      interestContactCount_ = 0;
      alertContactCount_ = 0;
      alertWhiteMix_ = 0;
      drawStatusWords(4, statusTextColor(0, kInitialTextBeatMs));
      break;

    case Phase::InterestHighlight:
      chooseInterestContacts();
      interestJitterX_ = 0;
      interestJitterY_ = 0;
      saveInterestContactBackgrounds();
      drawAnimatedContacts();
      drawStatusWords(4, interestTextColor(0));
      break;

    case Phase::AlertCluster:
      if (interestContactCount_ == 0) {
        interestContacts_[0] = randomContactIndex();
        interestContactCount_ = 1;
      }
      chooseAlertContacts();
      alertFlickerMask_ = 0x01;
      alertWhiteMix_ = 0;
      drawAnimatedContacts();
      drawAlertText(redAlertColor(0));
      break;
  }

  flushDisplay();
}

void ClassicTacMode::chooseInterestContacts() {
  interestContactCount_ = 2 + (nextRandom() & 0x01);

  for (uint8_t i = 0; i < interestContactCount_; ++i) {
    bool unique = false;
    while (!unique) {
      const uint8_t candidate = randomContactIndex();
      unique = true;
      for (uint8_t existing = 0; existing < i; ++existing) {
        if (interestContacts_[existing] == candidate) {
          unique = false;
          break;
        }
      }
      if (unique) {
        interestContacts_[i] = candidate;
      }
    }
  }
}

void ClassicTacMode::chooseAlertContacts() {
  const uint8_t seed = interestContacts_[nextRandom() % interestContactCount_];
  chooseAlertContactsFromSeed(seed);
}

void ClassicTacMode::chooseAlertContactsFromSeed(uint8_t seed) {
  alertContacts_[0] = seed;
  alertContactCount_ = 1;

  const uint8_t neighborCount = 1 + (nextRandom() & 0x01);
  for (uint8_t i = 0; i < neighborCount && alertContactCount_ < kMaxAnimatedContacts; ++i) {
    uint8_t bestIndex = seed;
    int32_t bestDistance = 0x7FFFFFFF;

    for (uint8_t candidate = 0; candidate < countOf(kContacts); ++candidate) {
      bool alreadySelected = false;
      for (uint8_t existing = 0; existing < alertContactCount_; ++existing) {
        if (alertContacts_[existing] == candidate) {
          alreadySelected = true;
          break;
        }
      }
      if (alreadySelected) {
        continue;
      }

      const int16_t dx = kContacts[candidate].x - kContacts[seed].x;
      const int16_t dy = kContacts[candidate].y - kContacts[seed].y;
      const int32_t distance = (static_cast<int32_t>(dx) * dx) + (static_cast<int32_t>(dy) * dy);
      if (distance < bestDistance) {
        bestDistance = distance;
        bestIndex = candidate;
      }
    }

    alertContacts_[alertContactCount_++] = bestIndex;
  }
}

void ClassicTacMode::restoreContacts() {
  for (const ContactSpec& contact : kContacts) {
    drawRotatedRect(contact, GC9A01A_WHITE);
  }
}

ClassicTacMode::Rect ClassicTacMode::interestContactRect(const ContactSpec& contact) const {
  const int16_t halfSpan =
      min<int16_t>((RenderScratchBuffer::kTileSize - 1) / 2,
                   static_cast<int16_t>((max<int16_t>(contact.width, contact.height) + 1) / 2 +
                                        8));
  const int16_t x = max<int16_t>(0, contact.x - halfSpan);
  const int16_t y = max<int16_t>(0, contact.y - halfSpan);
  const int16_t right = min<int16_t>(kDisplaySize, contact.x + halfSpan + 1);
  const int16_t bottom = min<int16_t>(kDisplaySize, contact.y + halfSpan + 1);
  return {x, y, static_cast<int16_t>(right - x), static_cast<int16_t>(bottom - y)};
}

void ClassicTacMode::saveInterestContactBackgrounds() {
  const uint16_t* pixels = displayBuffer_.pixels();

  for (uint8_t i = 0; i < kMaxInterestContacts; ++i) {
    interestSaves_[i].valid = false;
    interestSaves_[i].pixels = nullptr;
  }

  for (uint8_t i = 0; i < interestContactCount_; ++i) {
    ContactSave& save = interestSaves_[i];
    save.pixels = scratchBuffer_.tile(i);
    save.rect = interestContactRect(kContacts[interestContacts_[i]]);
    save.valid = save.pixels != nullptr;
    if (!save.valid) {
      continue;
    }

    for (int16_t row = 0; row < save.rect.height; ++row) {
      for (int16_t col = 0; col < save.rect.width; ++col) {
        save.pixels[(row * RenderScratchBuffer::kTileSize) + col] =
            pixels[((save.rect.y + row) * kDisplaySize) + save.rect.x + col];
      }
    }
  }
}

void ClassicTacMode::restoreInterestContactBackgrounds() {
  uint16_t* pixels = displayBuffer_.pixels();

  for (uint8_t i = 0; i < interestContactCount_; ++i) {
    const ContactSave& save = interestSaves_[i];
    if (!save.valid || save.pixels == nullptr) {
      continue;
    }

    for (int16_t row = 0; row < save.rect.height; ++row) {
      for (int16_t col = 0; col < save.rect.width; ++col) {
        pixels[((save.rect.y + row) * kDisplaySize) + save.rect.x + col] =
            save.pixels[(row * RenderScratchBuffer::kTileSize) + col];
      }
    }
  }
}

void ClassicTacMode::flushInterestContactRegions() {
  for (uint8_t i = 0; i < interestContactCount_; ++i) {
    const ContactSave& save = interestSaves_[i];
    if (save.valid) {
      flushRect(save.rect.x, save.rect.y, save.rect.width, save.rect.height);
    }
  }
}

void ClassicTacMode::drawAnimatedContacts() {
  if (phase_ == Phase::InterestHighlight) {
    for (uint8_t i = 0; i < interestContactCount_; ++i) {
      ContactSpec contact = kContacts[interestContacts_[i]];
      contact.x += interestJitterX_;
      contact.y += interestJitterY_;
      drawRotatedRect(contact, kInterestOrange);
    }
    return;
  }

  if (phase_ == Phase::AlertCluster) {
    for (uint8_t i = 0; i < alertContactCount_; ++i) {
      const uint16_t baseColor =
          (alertFlickerMask_ & (1 << i)) != 0 ? GC9A01A_RED : kDimAlertRed;
      const uint16_t color = blendToWhite(baseColor, alertWhiteMix_);
      drawRotatedRect(kContacts[alertContacts_[i]], color);
    }
  }
}

bool ClassicTacMode::updateInterestJitter(uint32_t now) {
  if (now - lastContactEffectMs_ < kInterestJitterMs) {
    return false;
  }
  lastContactEffectMs_ = now;

  restoreInterestContactBackgrounds();
  interestJitterX_ = static_cast<int8_t>(nextRandom() % 3) - 1;
  interestJitterY_ = static_cast<int8_t>(nextRandom() % 3) - 1;
  drawAnimatedContacts();
  flushInterestContactRegions();
  return true;
}

void ClassicTacMode::updateAlertFlicker(uint32_t now) {
  if (alertWhiteMix_ == 0 && now - lastContactEffectMs_ < kAlertFlickerMs) {
    return;
  }
  lastContactEffectMs_ = now;

  alertFlickerMask_ = 0x00;
  for (uint8_t i = 0; i < alertContactCount_; ++i) {
    const uint32_t divisor = 2 + i;
    const bool lit = (((now / kAlertFlickerMs) + (i * 2)) % divisor) != 0;
    if (lit) {
      alertFlickerMask_ |= (1 << i);
    }
  }
  if (alertFlickerMask_ == 0) {
    alertFlickerMask_ = 1 << (now % alertContactCount_);
  }

  restoreContacts();
  drawAnimatedContacts();
  flushDisplay();
}

uint32_t ClassicTacMode::nextRandom() {
  rngState_ = (1664525UL * rngState_) + 1013904223UL;
  return rngState_;
}

uint8_t ClassicTacMode::randomContactIndex() {
  return static_cast<uint8_t>(nextRandom() % countOf(kContacts));
}
