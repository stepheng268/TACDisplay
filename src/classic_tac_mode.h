#pragma once

#include <Adafruit_GC9A01A.h>
#include <Arduino.h>

#include "display_buffer.h"
#include "render_scratch_buffer.h"

class ClassicTacMode {
 public:
  ClassicTacMode(Adafruit_GC9A01A& display, DisplayBuffer& displayBuffer,
                 RenderScratchBuffer& scratchBuffer);

  void begin(uint8_t phaseSelect = 0);
  void tick(uint32_t now);

  struct ArcSpec {
    int16_t startDeg;
    int16_t endDeg;
    int16_t radius;
    int16_t halfWidth;
  };

  struct LineSpec {
    int16_t x;
    int16_t y;
    int16_t length;
    int16_t degrees;
  };

  struct ContactSpec {
    int16_t x;
    int16_t y;
    int16_t width;
    int16_t height;
    int16_t degrees;
  };

  struct TextLine {
    int16_t x;
    int16_t y;
    const char* text;
  };

 private:
  static constexpr int16_t kDisplaySize = 240;
  static constexpr int16_t kCenter = kDisplaySize / 2;
  static constexpr float kPi = 3.14159265358979323846f;
  static constexpr uint32_t kFrameIntervalMs = 25;
  static constexpr uint32_t kStatusFadeMs = 18000;
  static constexpr uint32_t kInterestMs = 6000;
  static constexpr uint32_t kAlertMs = 6000;
  static constexpr uint32_t kInitialTextBeatMs = 3200;
  static constexpr uint32_t kAlertTextBeatMs = 850;
  static constexpr uint32_t kAlertExitFadeMs = 900;
  static constexpr uint32_t kInterestJitterMs = 180;
  static constexpr uint32_t kAlertFlickerMs = 95;
  static constexpr uint8_t kMaxInterestContacts = 3;
  static constexpr uint8_t kMaxAnimatedContacts = 4;

  struct Rect {
    int16_t x;
    int16_t y;
    int16_t width;
    int16_t height;
  };

  struct ContactSave {
    Rect rect = {};
    bool valid = false;
    uint16_t* pixels = nullptr;
  };

  enum class Phase {
    StatusFade,
    InterestHighlight,
    AlertCluster,
  };

  static float degreesToRadians(int16_t degrees);

  uint16_t redAlertColor(uint32_t phaseElapsed) const;
  uint16_t statusTextColor(uint32_t elapsed, uint32_t period) const;
  uint16_t interestTextColor(uint32_t elapsed) const;
  static uint8_t beatIntensity(uint32_t elapsed, uint32_t period, uint8_t low, uint8_t high);
  static uint8_t alertBeatIntensity(uint32_t elapsed);
  static uint8_t alertExitFade(uint32_t elapsed);
  static uint16_t scaleColor(uint16_t color, uint8_t coverage, uint8_t maxCoverage);
  static uint16_t blendToWhite(uint16_t color, uint8_t amount);
  static uint16_t blendColor(uint16_t from, uint16_t to, uint8_t amount);
  void drawLineAtAngle(const LineSpec& line, uint16_t color);
  void drawRotatedRect(const ContactSpec& contact, uint16_t color);
  void drawArc(const ArcSpec& arc, uint16_t color);
  void drawCircleCentered(int16_t radius, int16_t halfWidth, uint16_t color);
  void drawStatusWords(uint8_t wordCount, uint16_t color);
  void clearStatusArea();
  void drawAlertText(uint16_t color);
  void drawStaticTac();
  void flushDisplay();
  void flushRect(int16_t x, int16_t y, int16_t width, int16_t height);
  void updateAnimation(uint32_t now);
  void enterPhase(Phase phase, uint32_t now);
  void enterManualPhase(Phase phase, uint32_t now);
  void enterPhase(Phase phase, uint32_t now, bool manual);
  void chooseInterestContacts();
  void chooseAlertContacts();
  void chooseAlertContactsFromSeed(uint8_t seed);
  void restoreContacts();
  Rect interestContactRect(const ContactSpec& contact) const;
  void saveInterestContactBackgrounds();
  void restoreInterestContactBackgrounds();
  void flushInterestContactRegions();
  void drawAnimatedContacts();
  bool updateInterestJitter(uint32_t now);
  void updateAlertFlicker(uint32_t phaseElapsed);
  uint32_t nextRandom();
  uint8_t randomContactIndex();

  Adafruit_GC9A01A& display_;
  DisplayBuffer& displayBuffer_;
  RenderScratchBuffer& scratchBuffer_;
  StaticCanvas16& canvas_;
  uint32_t lastFrameMs_ = 0;
  uint32_t phaseStartMs_ = 0;
  uint32_t lastContactEffectMs_ = 0;
  uint32_t rngState_ = 0x31415926;
  Phase phase_ = Phase::StatusFade;
  uint8_t interestContacts_[kMaxInterestContacts] = {};
  ContactSave interestSaves_[kMaxInterestContacts] = {};
  uint8_t interestContactCount_ = 0;
  uint8_t alertContacts_[kMaxAnimatedContacts] = {};
  uint8_t alertContactCount_ = 0;
  int8_t interestJitterX_ = 0;
  int8_t interestJitterY_ = 0;
  uint8_t alertFlickerMask_ = 0x01;
  uint8_t alertWhiteMix_ = 0;
  bool manualPhase_ = false;
};
