# TAC Display Requirements

The TAC display is a self-contained animated accessory for the Charge Bay of an Astromech droid. It uses a Waveshare RP2040-LCD-1.28 module with a 240x240 circular GC9A01A LCD.

Board details: https://www.waveshare.com/wiki/RP2040-LCD-1.28

The display should improve on the common fixed-cycle TAC display by supporting multiple visual modes, clean off/wake behavior, and external command control without power-cycling the module.

## Goals

* Render smooth circular display modes that look appropriate for a droid accessory.
* Keep startup and mode changes responsive.
* Support USB serial for development.
* Support UART1 for the future Body Controller link.
* Keep the runtime command protocol to one byte.
* Avoid adding unrelated controller responsibilities to this firmware.

## Hardware

* MCU: RP2040
* Display: 240x240 GC9A01A round LCD over SPI
* Development control: USB serial at 115200 8N1
* Body Controller control: UART1 at 4800 8N1, raw command byte

Pin assignments are tracked in [pinmap.md](pinmap.md).

## Command Interface

Commands are one byte internally.

For USB serial development, type two ASCII hex digits such as `00`, `02`, `10`, `20`, or `77`.

For UART1, send the raw command byte at 4800 8N1. The low baud rate is
intentional because the Body Controller side may bit-bang this interface.

The upper nibble selects the major display mode. The lower nibble is mode-specific payload.

Common payload convention for most active modes:

| Payload bits | Meaning |
| --- | --- |
| bit 2 | fault / warning variant |
| bits 1-0 | activity, load, power, or intensity level 0-3 |

Some modes use the payload differently, as documented below.

## Command Map

| Command | Mode |
| --- | --- |
| `0x00` | Off / blank display, backlight off |
| `0x01` | Dim standby glint |
| `0x02` | Wake/open transition |
| `0x03` | Sleep/close transition, then backlight off |
| `0x04`-`0x0F` | Unassigned |
| `0x10`, `0x14`, ... | Classic TAC automatic sequence |
| `0x11`, `0x15`, ... | Classic TAC status/scan phase |
| `0x12`, `0x16`, ... | Classic TAC interest phase |
| `0x13`, `0x17`, ... | Classic TAC alert phase, independently seeded |
| `0x20`-`0x23` | Charge Core power level 0-3 |
| `0x24`-`0x27` | Charge Core fault, clamped to manic full-power fault |
| `0x30`-`0x3F` | Unassigned |
| `0x40`-`0x43` | Nav Computer activity level 0-3 |
| `0x44`-`0x47` | Nav Computer no-lock/fault, activity level 0-3 |
| `0x50`-`0x53` | Signal Scope activity level 0-3 |
| `0x54`-`0x57` | Signal Scope interference/fault, activity level 0-3 |
| `0x60`-`0x63` | Reactor Balance load level 0-3 |
| `0x64`-`0x67` | Reactor Balance imbalance/fault, load level 0-3 |
| `0x70`-`0x73` | Tech Readout activity level 0-3 |
| `0x74`-`0x77` | Tech Readout warning/fault, activity level 0-3 |
| `0x78`-`0x7F` | Unassigned |
| `0x80`-`0x8F` | Video showreel |
| `0x90`-`0xFF` | Unassigned |

## Current Modes

### Off / Transition

The off range handles display sleep and wake presentation.

* `0x00` must blank the display and turn the backlight off.
* `0x01` is a dim standby state for cases where the bay is open but the display is inactive.
* `0x02` is a wake/open transition and should settle into standby.
* `0x03` is a sleep/close transition and should end with the backlight off.

These are display transitions, not bay-door status screens. The physical Charge Bay door can cover the display, so closed-door state should normally end in true off.

### Classic TAC

Classic TAC preserves the familiar legacy TAC layout while improving rendering quality and control.

Behavior:

* Render the original-style arcs, ring, axes, target rectangles, and status text.
* Use improved anti-aliased rectangle drawing.
* Automatic sequence cycles through status/scan, interest, and alert phases.
* Direct phase commands hold a specific phase for testing or controller-driven use.
* Direct alert phase can seed its own target rectangle.

### Charge Core

Charge Core is a blue/white power display with a noisy central core and concentric rotating segmented rings.

Behavior:

* Payload levels `0`-`3` increase ring density, brightness, and activity.
* Fault payloads enter a red manic variant.
* Fault variants currently clamp to the tuned full-power fault look.

### Nav Computer

Nav Computer is an astrogation-style display with orbital arcs, moving star points, waypoint locks, and a search cursor.

Behavior:

* Payload levels `0`-`3` increase search/activity.
* Fault payloads show a no-lock/error presentation with red broken arcs and unstable cursor motion.

### Signal Scope

Signal Scope is a circular diagnostic/comms display.

Behavior:

* Payload levels `0`-`3` increase waveform and signal activity.
* Fault payloads show interference, red tearing, broken arcs, and unstable trace behavior.

### Reactor Balance

Reactor Balance is a symmetric internal-systems display.

Behavior:

* Payload levels `0`-`3` increase load and core pulse.
* Fault payloads overdrive one lobe and add red imbalance effects.

### Tech Readout

Tech Readout is a dense collection of intentionally nonspecific technical widgets.

Behavior:

* Payload levels `0`-`3` increase readout activity.
* Fault payloads introduce red/amber warning overlays and disagreeing widgets.
* Uses a numeric counter, bar graphs, indicator blocks, waveform strip, small meters, and flashing status elements.

### Video Showreel

Video Showreel is a one-shot sequence intended for capture on video.

Behavior:

* Command `0x80` starts the current video reel.
* Runs for roughly 65 seconds.
* Shows all current display modes.
* Includes at least one normal and one fault/high-alert presentation.
* Starts with the wake transition and ends with the sleep transition.

## Performance Notes

* Prefer smooth animation over excessive visual complexity.
* Avoid dynamic allocation during normal operation.
* Avoid trigonometric functions in inner drawing loops on the RP2040 M0+ cores.
* Use lookup tables or fixed-point math where repeated geometry is needed.
* Keep the shared framebuffer memory cost visible in build reports.
* Minimize full-screen redraws where practical, but favor visual correctness where the framebuffer simplifies presentation.
