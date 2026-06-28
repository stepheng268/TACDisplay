# TAC Display Development Notes

This file preserves implementation notes that are useful for maintenance but too
detailed for the main README. The release-facing specification remains
[TAC Display Requirements.md](TAC%20Display%20Requirements.md).

## Current Target

* Target module: Waveshare RP2040-LCD-1.28.
* MCU: RP2040, dual Cortex-M0+ at 133 MHz.
* Display: 240x240 round GC9A01A LCD over SPI.
* Framework: PlatformIO, Arduino, C++17.
* Display SPI uses the RP2040 hardware SPI path at 40 MHz.
* USB serial accepts development commands at 115200 8N1.
* UART1 will accept future Body Controller commands at 4800 8N1 as raw bytes.
  This lower rate is intentional because the sender may bit-bang the interface.
* Recent release-cleanup build uses about 187720 / 270336 bytes of RAM, or 69.4%.

## Command Model

The firmware uses a one-byte command internally.

* USB development input: two ASCII hex digits, for example `10`, `27`, or `80`.
* UART1 input: raw command byte.
* Upper nibble selects the mode.
* Lower nibble is mode-specific payload.
* Most animated modes use bit 2 as a fault/warning bit and bits 1-0 as activity
  or load level.

Important command ranges:

| Command | Meaning |
| --- | --- |
| `00` | hard off, blank display and backlight off |
| `01` | standby glint |
| `02` | wake transition |
| `03` | sleep transition, then backlight off |
| `10`-`13` | Classic TAC auto/status/interest/alert |
| `20`-`27` | Charge Core normal/fault levels |
| `30`-`3F` | unassigned |
| `40`-`47` | Nav Computer normal/fault levels |
| `50`-`57` | Signal Scope normal/fault levels |
| `60`-`67` | Reactor Balance normal/fault levels |
| `70`-`77` | Tech Readout normal/fault levels |
| `80` | video showreel |

## Video Showreel

`80` starts a one-shot showreel intended for filming. It currently runs about 65
seconds, starts with wake, shows each display family, and ends with sleep.

| Step | Code | Duration | Label |
| ---: | --- | ---: | --- |
| 1 | `02` | 1.7s | wake |
| 2 | `10` | 5.0s | Classic TAC auto |
| 3 | `12` | 5.0s | Classic TAC interest |
| 4 | `13` | 5.0s | Classic TAC alert |
| 5 | `20`-`23` | 8.0s | Charge Core levels |
| 6 | `27` | 2.5s | Charge Core fault |
| 7 | `40`-`43` | 8.0s | Nav Computer levels |
| 8 | `47` | 2.5s | Nav Computer fault |
| 9 | `50`-`53` | 4.0s | Signal Scope levels |
| 10 | `57` | 3.0s | Signal Scope fault |
| 11 | `60`-`63` | 8.0s | Reactor Balance levels |
| 12 | `67` | 2.5s | Reactor Balance fault |
| 13 | `73` | 4.0s | Tech Readout active |
| 14 | `77` | 4.0s | Tech Readout fault |
| 15 | `03` | 2.2s | sleep |

## Rendering Architecture

Important files:

* `display_buffer.h`: full 240x240 RGB565 framebuffer and flush path.
* `render_scratch_buffer.h`: shared scratch pool, currently three 64x64 RGB565
  tiles.
* `drawing_primitives.h/.cpp`: shared anti-aliased primitives.
* Each display mode owns its animation state and render decisions.

Current approach:

* The full framebuffer is acceptable because the RP2040 is dedicated to display
  work.
* Dirty-region flushing and scratch tiles are used where they improve
  responsiveness.
* Shared scratch memory should be treated as a general render resource, not as
  Classic TAC-specific storage.
* Avoid heap allocation during normal operation.

Anti-aliasing policy:

* Use AA where it clearly improves static or slow-moving geometry.
* Avoid AA on dense, fast, constantly changing features unless a custom
  fixed-point implementation is cheap enough.
* Thick arcs and filled shapes often do not benefit enough to justify the cost.
* Lines and circles on the round LCD can benefit dramatically, especially
  visible rings, radial ticks, and slow scan lines.

Performance lessons:

* Trigonometry inside inner loops is too expensive on the Cortex-M0+.
* Pre-rendered stamps are effective for repeated small shapes.
* Fixed-point custom drawing can make AA viable where generic primitives are too
  slow.
* Horizontal and vertical lines should usually remain fast native line draws.

## Mode Notes

### Off And Transitions

`off_transition_mode` handles standby, wake, and sleep.

* `loop()` polls commands before capturing the frame timestamp.
* This prevents a command from starting an animation with a newer `millis()`
  value and then immediately ticking it with an older value.
* `OffTransitionMode::tick()` also ignores impossible older timestamps.
* `02` wake settles into standby when run directly.
* In the showreel, wake is timed so the next mode follows without an intentional
  standby hold.

### Classic TAC

Classic TAC is the polished heritage TAC display.

* Uses original-style geometry: outer ring, arcs, cross axes, target rectangles,
  and status text.
* Target rectangles, outer ring, arcs, and structural lines are anti-aliased.
* Outer ring scan markers were removed because they produced tail artifacts and
  were not visually worth the cost.
* Direct phases are available as `10` automatic, `11` status/scan, `12`
  interest, and `13` alert.
* Direct alert can seed its own target, so it does not depend on entering
  through interest first.

### Charge Core

Charge Core is a blue/white energy display with a noisy core and rotating
segmented rings.

* Levels `20`-`23` increase activity.
* Fault commands `24`-`27` clamp to the tuned full fault.
* Center rings and tiny outside tick lines are anti-aliased.
* Rotating segments remain non-AA for performance.

### Nav Computer

Nav Computer is an astrogation-style display with orbital arcs, waypoints, star
points, and a search cursor.

* Levels `40`-`43` increase normal activity.
* Fault levels `44`-`47` show no-lock/error behavior.
* Small waypoint/detection rings use pre-rendered anti-aliased stamps in scratch
  tiles.
* The radial scan line uses a fixed-point anti-aliased implementation.
* Thick arcs are intentionally not AA because the benefit is low and the cost is
  high.

### Signal Scope

Signal Scope is a circular waveform/comms diagnostic.

* Levels `50`-`53` progress well even at one second each.
* Fault modes `54`-`57` are deliberately manic.
* Radial ticks and scan line use fixed-point anti-aliased drawing.
* Bright dynamic waveform remains non-AA because it moves quickly and already
  dominates visually.

### Reactor Balance

Reactor Balance is a symmetric internal systems display.

* Levels `60`-`63` increase load and core pulse.
* Fault levels `64`-`67` show imbalance and overdrive.
* Radial ticks/lines and the pulsing outer core circle are anti-aliased.
* Thick arcs and filled circles are intentionally left non-AA.

### Tech Readout

Tech Readout is dense technical nonsense: numeric counter, bars, graphs,
indicators, waveform, meters, and warning flashes.

* Levels `70`-`73` increase normal activity.
* Fault levels `74`-`77` add warning/error behavior.
* It uses the built-in Adafruit GFX font, with no bundled custom font asset.
* Mostly horizontal/vertical/blocky visual language, so no further AA work is
  planned.

## Future Work

### UART And Protocol Expansion

The one-byte command protocol is the runtime fast path. Future integration could
add optional diagnostics, but only if the Body Controller link and routing are
confirmed.

Possible diagnostic screens could show voltage, current, temperature, charge
status, or comms state.

### Demo Loop

A second showreel could be added later for unattended R2 demo behavior.

Differences from the video showreel:

* Longer, calmer dwell times.
* Fewer or rarer fault states.
* Less rapid cutting.
* More normal operational ambience.

### Touch Display

Support for basic navigation of the animations using a touch variant of the display.

### Memory Pressure

Current RAM use is high but acceptable.

Known places to recover memory if needed:

* Reduce scratch tile count or dimensions.
* Audit display buffers if future features need persistent storage.
