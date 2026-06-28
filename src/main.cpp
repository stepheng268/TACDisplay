#include <Adafruit_GC9A01A.h>
#include <Arduino.h>
#include <SPI.h>
#include <pinDefinitions.h>

#include "charge_core_mode.h"
#include "classic_tac_mode.h"
#include "display_buffer.h"
#include "display_pins.h"
#include "nav_computer_mode.h"
#include "off_transition_mode.h"
#include "reactor_balance_mode.h"
#include "render_scratch_buffer.h"
#include "signal_scope_mode.h"
#include "tech_readout_mode.h"

namespace {
constexpr uint8_t kPayloadMask = 0x0F;
constexpr uint8_t kSubstateMask = 0x07;
constexpr uint8_t kClassicPhaseMask = 0x03;
constexpr uint8_t kFaultBit = 0x04;

constexpr uint8_t kModeOff = 0x0;
constexpr uint8_t kModeClassicTac = 0x1;
constexpr uint8_t kModeChargeCore = 0x2;
constexpr uint8_t kModeNavComputer = 0x4;
constexpr uint8_t kModeSignalScope = 0x5;
constexpr uint8_t kModeReactorBalance = 0x6;
constexpr uint8_t kModeTechReadout = 0x7;
constexpr uint8_t kModeShowreel = 0x8;

constexpr uint8_t kOffHardBlank = 0x00;
constexpr uint8_t kOffStandby = 0x01;
constexpr uint8_t kOffWake = 0x02;
constexpr uint8_t kOffSleep = 0x03;
constexpr uint8_t kClassicStatusPhase = 0x01;
constexpr uint8_t kClassicInterestPhase = 0x02;
constexpr uint8_t kClassicAlertPhase = 0x03;
constexpr uint32_t kUsbSerialBaud = 115200;
constexpr uint32_t kBodyControllerBaud = 4800;

constexpr const char* kUsbCommandHint =
    "USB commands: two hex digits, e.g. 00, 02, 03, 10, 20, 27, 40, 47, 50, 57, 60, 67, 70, 77, 80";
}  // namespace

arduino::MbedSPI displaySpi(
    NC,
    digitalPinToPinName(display_pins::kLcdDin),
    digitalPinToPinName(display_pins::kLcdClk));

Adafruit_GC9A01A display(
    &displaySpi,
    display_pins::kLcdDc,
    display_pins::kLcdCs,
    display_pins::kLcdRst);

DisplayBuffer displayBuffer;
RenderScratchBuffer renderScratchBuffer;
ClassicTacMode classicTacMode(display, displayBuffer, renderScratchBuffer);
ChargeCoreMode chargeCoreMode(display, displayBuffer);
NavComputerMode navComputerMode(display, displayBuffer, renderScratchBuffer);
SignalScopeMode signalScopeMode(display, displayBuffer);
ReactorBalanceMode reactorBalanceMode(display, displayBuffer);
TechReadoutMode techReadoutMode(display, displayBuffer);
OffTransitionMode offTransitionMode(display, displayBuffer);

enum class DisplayMode {
  Off,
  OffTransition,
  ClassicTac,
  ChargeCore,
  NavComputer,
  SignalScope,
  ReactorBalance,
  TechReadout,
  Showreel,
};

DisplayMode activeMode = DisplayMode::ChargeCore;
DisplayMode showreelChildMode = DisplayMode::OffTransition;
uint32_t showreelStepStartedMs = 0;
uint8_t showreelStepIndex = 0;

struct HexParser {
  uint8_t highNibble = 0;
  bool hasHighNibble = false;
};

HexParser usbParser;

struct ShowreelStep {
  DisplayMode mode;
  uint8_t payload;
  uint32_t durationMs;
  const char* label;
};

constexpr ShowreelStep kVideoShowreel[] = {
    {DisplayMode::OffTransition, kOffWake, 1700, "wake"},
    {DisplayMode::ClassicTac, 0x00, 5000, "classic TAC auto"},
    {DisplayMode::ClassicTac, kClassicInterestPhase, 5000, "classic TAC interest"},
    {DisplayMode::ClassicTac, kClassicAlertPhase, 5000, "classic TAC alert"},
    {DisplayMode::ChargeCore, 0x00, 2000, "charge core level 0"},
    {DisplayMode::ChargeCore, 0x01, 2000, "charge core level 1"},
    {DisplayMode::ChargeCore, 0x02, 2000, "charge core level 2"},
    {DisplayMode::ChargeCore, 0x03, 2000, "charge core level 3"},
    {DisplayMode::ChargeCore, 0x07, 2500, "charge core fault"},
    {DisplayMode::NavComputer, 0x00, 2000, "nav computer level 0"},
    {DisplayMode::NavComputer, 0x01, 2000, "nav computer level 1"},
    {DisplayMode::NavComputer, 0x02, 2000, "nav computer level 2"},
    {DisplayMode::NavComputer, 0x03, 2000, "nav computer level 3"},
    {DisplayMode::NavComputer, 0x07, 2500, "nav computer fault"},
    {DisplayMode::SignalScope, 0x00, 1000, "signal scope level 0"},
    {DisplayMode::SignalScope, 0x01, 1000, "signal scope level 1"},
    {DisplayMode::SignalScope, 0x02, 1000, "signal scope level 2"},
    {DisplayMode::SignalScope, 0x03, 1000, "signal scope level 3"},
    {DisplayMode::SignalScope, 0x07, 3000, "signal scope fault"},
    {DisplayMode::ReactorBalance, 0x00, 2000, "reactor balance level 0"},
    {DisplayMode::ReactorBalance, 0x01, 2000, "reactor balance level 1"},
    {DisplayMode::ReactorBalance, 0x02, 2000, "reactor balance level 2"},
    {DisplayMode::ReactorBalance, 0x03, 2000, "reactor balance level 3"},
    {DisplayMode::ReactorBalance, 0x07, 2500, "reactor balance fault"},
    {DisplayMode::TechReadout, 0x03, 4000, "tech readout active"},
    {DisplayMode::TechReadout, 0x07, 4000, "tech readout fault"},
    {DisplayMode::OffTransition, kOffSleep, 2200, "sleep"},
};

constexpr uint8_t kVideoShowreelCount =
    sizeof(kVideoShowreel) / sizeof(kVideoShowreel[0]);

int8_t hexValue(char value) {
  if (value >= '0' && value <= '9') {
    return value - '0';
  }
  if (value >= 'a' && value <= 'f') {
    return value - 'a' + 10;
  }
  if (value >= 'A' && value <= 'F') {
    return value - 'A' + 10;
  }
  return -1;
}

void printBootMessage() {
  Serial.println();
  Serial.println("TAC Display boot");
  Serial.print("USB serial: ");
  Serial.print(kUsbSerialBaud);
  Serial.println(" 8N1");
  Serial.println(kUsbCommandHint);
  Serial.print("UART1: raw command byte, RX=GP1, TX=GP0, ");
  Serial.print(kBodyControllerBaud);
  Serial.println(" 8N1");
  Serial.println("Boot mode: Charge Core demo");
}

void printCommand(uint8_t command, const char* source) {
  Serial.print(source);
  Serial.print(" command: 0x");
  if (command < 0x10) {
    Serial.print('0');
  }
  Serial.println(command, HEX);
}

uint8_t chargeCoreStateFromPayload(uint8_t payload) {
  return (payload & kFaultBit) != 0 ? kSubstateMask : (payload & kClassicPhaseMask);
}

void blankDisplay(bool backlightOn) {
  digitalWrite(display_pins::kLcdBacklight, backlightOn ? HIGH : LOW);
  displayBuffer.canvas().fillScreen(GC9A01A_BLACK);
  displayBuffer.flushTo(display);
}

void beginMode(DisplayMode mode, uint8_t payload, uint32_t now) {
  switch (mode) {
    case DisplayMode::Off:
      blankDisplay(false);
      Serial.println("Mode: off");
      break;
    case DisplayMode::OffTransition:
      digitalWrite(display_pins::kLcdBacklight, HIGH);
      offTransitionMode.begin(now, payload);
      Serial.print("Mode: off transition state=");
      Serial.println(payload & kClassicPhaseMask);
      break;
    case DisplayMode::ClassicTac:
      digitalWrite(display_pins::kLcdBacklight, HIGH);
      classicTacMode.begin(payload & kClassicPhaseMask);
      Serial.print("Mode: classic TAC ");
      switch (payload & kClassicPhaseMask) {
        case kClassicStatusPhase:
          Serial.println("status");
          break;
        case kClassicInterestPhase:
          Serial.println("interest");
          break;
        case kClassicAlertPhase:
          Serial.println("alert");
          break;
        default:
          Serial.println("auto");
          break;
      }
      break;
    case DisplayMode::ChargeCore:
      digitalWrite(display_pins::kLcdBacklight, HIGH);
      chargeCoreMode.begin(now, false);
      chargeCoreMode.setState(chargeCoreStateFromPayload(payload));
      Serial.print("Mode: charge core state=");
      Serial.println(chargeCoreStateFromPayload(payload));
      break;
    case DisplayMode::NavComputer:
      digitalWrite(display_pins::kLcdBacklight, HIGH);
      navComputerMode.begin(now, payload);
      Serial.print("Mode: nav computer state=");
      Serial.println(payload & kSubstateMask);
      break;
    case DisplayMode::SignalScope:
      digitalWrite(display_pins::kLcdBacklight, HIGH);
      signalScopeMode.begin(now, payload);
      Serial.print("Mode: signal scope state=");
      Serial.println(payload & kSubstateMask);
      break;
    case DisplayMode::ReactorBalance:
      digitalWrite(display_pins::kLcdBacklight, HIGH);
      reactorBalanceMode.begin(now, payload);
      Serial.print("Mode: reactor balance state=");
      Serial.println(payload & kSubstateMask);
      break;
    case DisplayMode::TechReadout:
      digitalWrite(display_pins::kLcdBacklight, HIGH);
      techReadoutMode.begin(now, payload);
      Serial.print("Mode: tech readout state=");
      Serial.println(payload & kSubstateMask);
      break;
    case DisplayMode::Showreel:
      break;
  }
}

void tickMode(DisplayMode mode, uint32_t now) {
  switch (mode) {
    case DisplayMode::Off:
      break;
    case DisplayMode::OffTransition:
      offTransitionMode.tick(now);
      if (offTransitionMode.shouldTurnBacklightOff()) {
        digitalWrite(display_pins::kLcdBacklight, LOW);
      }
      break;
    case DisplayMode::ClassicTac:
      classicTacMode.tick(now);
      break;
    case DisplayMode::ChargeCore:
      chargeCoreMode.tick(now);
      break;
    case DisplayMode::NavComputer:
      navComputerMode.tick(now);
      break;
    case DisplayMode::SignalScope:
      signalScopeMode.tick(now);
      break;
    case DisplayMode::ReactorBalance:
      reactorBalanceMode.tick(now);
      break;
    case DisplayMode::TechReadout:
      techReadoutMode.tick(now);
      break;
    case DisplayMode::Showreel:
      break;
  }
}

void startShowreelStep(uint8_t index, uint32_t now) {
  const ShowreelStep& step = kVideoShowreel[index];
  showreelChildMode = step.mode;
  showreelStepStartedMs = now;

  Serial.print("Showreel step ");
  Serial.print(index + 1);
  Serial.print('/');
  Serial.print(kVideoShowreelCount);
  Serial.print(": ");
  Serial.println(step.label);

  beginMode(step.mode, step.payload, now);
}

void beginShowreel(uint32_t now) {
  activeMode = DisplayMode::Showreel;
  showreelStepIndex = 0;
  Serial.println("Mode: video showreel");
  startShowreelStep(showreelStepIndex, now);
}

void tickShowreel(uint32_t now) {
  const ShowreelStep& step = kVideoShowreel[showreelStepIndex];
  if (now - showreelStepStartedMs < step.durationMs) {
    tickMode(showreelChildMode, now);
    return;
  }

  ++showreelStepIndex;
  if (showreelStepIndex >= kVideoShowreelCount) {
    tickMode(showreelChildMode, now);
    activeMode = DisplayMode::Off;
    Serial.println("Showreel complete");
    return;
  }

  startShowreelStep(showreelStepIndex, now);
}

void enterMode(DisplayMode mode, uint8_t payload, uint32_t now) {
  activeMode = mode;
  beginMode(mode, payload, now);
}

void applyCommand(uint8_t command, const char* source) {
  printCommand(command, source);

  const uint8_t mode = command >> 4;
  const uint8_t payload = command & kPayloadMask;
  const uint32_t now = millis();

  switch (mode) {
    case kModeOff:
      if (payload == kOffHardBlank) {
        enterMode(DisplayMode::Off, payload, now);
      } else if (payload <= kOffSleep) {
        enterMode(DisplayMode::OffTransition, payload, now);
      } else {
        Serial.println("Command ignored: unassigned off submode");
      }
      break;
    case kModeClassicTac:
      enterMode(DisplayMode::ClassicTac, payload, now);
      break;
    case kModeChargeCore:
      enterMode(DisplayMode::ChargeCore, payload, now);
      break;
    case kModeNavComputer:
      enterMode(DisplayMode::NavComputer, payload, now);
      break;
    case kModeSignalScope:
      enterMode(DisplayMode::SignalScope, payload, now);
      break;
    case kModeReactorBalance:
      enterMode(DisplayMode::ReactorBalance, payload, now);
      break;
    case kModeTechReadout:
      enterMode(DisplayMode::TechReadout, payload, now);
      break;
    case kModeShowreel:
      beginShowreel(now);
      break;
    default:
      Serial.println("Command ignored: unassigned mode");
      break;
  }
}

void processUsbHexChar(char value) {
  if (value == 'x' || value == 'X') {
    usbParser.hasHighNibble = false;
    return;
  }

  const int8_t nibble = hexValue(value);
  if (nibble < 0) {
    if (value == ' ' || value == '\t' || value == '\r' || value == '\n' ||
        value == ',' || value == ';') {
      return;
    }

    usbParser.hasHighNibble = false;
    Serial.println("USB command parse reset");
    return;
  }

  if (!usbParser.hasHighNibble) {
    usbParser.highNibble = static_cast<uint8_t>(nibble);
    usbParser.hasHighNibble = true;
    return;
  }

  const uint8_t command = static_cast<uint8_t>((usbParser.highNibble << 4) | nibble);
  usbParser.hasHighNibble = false;
  applyCommand(command, "USB");
}

void pollCommandPorts() {
  while (Serial.available() > 0) {
    processUsbHexChar(static_cast<char>(Serial.read()));
  }

  while (Serial1.available() > 0) {
    applyCommand(static_cast<uint8_t>(Serial1.read()), "UART1");
  }
}

void setup() {
  Serial.begin(kUsbSerialBaud);
  Serial1.begin(kBodyControllerBaud);

  const uint32_t serialStartMs = millis();
  while (!Serial && millis() - serialStartMs < 1200) {
    delay(10);
  }
  printBootMessage();

  pinMode(display_pins::kLcdBacklight, OUTPUT);
  digitalWrite(display_pins::kLcdBacklight, HIGH);

  display.begin(40000000);
  display.setRotation(0);

  switch (activeMode) {
    case DisplayMode::Off:
      blankDisplay(false);
      Serial.println("TAC Display off");
      break;
    case DisplayMode::OffTransition:
      offTransitionMode.begin(millis(), 1);
      Serial.println("TAC Display standby transition started");
      break;
    case DisplayMode::ClassicTac:
      classicTacMode.begin();
      Serial.println("TAC Display classic mode started");
      break;
    case DisplayMode::ChargeCore:
      chargeCoreMode.begin(millis(), true);
      Serial.println("TAC Display charge core demo started");
      break;
    case DisplayMode::NavComputer:
      navComputerMode.begin(millis(), 0);
      Serial.println("TAC Display nav computer started");
      break;
    case DisplayMode::SignalScope:
      signalScopeMode.begin(millis(), 0);
      Serial.println("TAC Display signal scope started");
      break;
    case DisplayMode::ReactorBalance:
      reactorBalanceMode.begin(millis(), 0);
      Serial.println("TAC Display reactor balance started");
      break;
    case DisplayMode::TechReadout:
      techReadoutMode.begin(millis(), 0);
      Serial.println("TAC Display tech readout started");
      break;
    case DisplayMode::Showreel:
      beginShowreel(millis());
      break;
  }
}

void loop() {
  pollCommandPorts();

  const uint32_t now = millis();
  if (activeMode == DisplayMode::Showreel) {
    tickShowreel(now);
  } else {
    tickMode(activeMode, now);
  }
}
