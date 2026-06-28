# TAC Display Ideas

This is the working sketchpad for future display work. Current behavior and command mappings are specified in [TAC Display Requirements.md](TAC%20Display%20Requirements.md).

## Implemented Mode Notes

### Classic TAC

* Polished heritage display with original-style geometry, better anti-aliasing, better scan/ring behavior, and direct phase access.
* Alert phase can seed its own target rectangle when entered directly.

### Charge Core

* Blue/white energy core for normal operation.
* Red fault mode should remain frantic and unstable.
* Important performance lesson: do not do trig in inner draw loops on the RP2040 M0+ cores. Use lookup tables or fixed-point math.

### Nav Computer

* Subtle astrogation-style display with orbital arcs, star points, waypoint locks, and search cursor.
* Might be too subtle at long viewing distance, but looks excellent up close.

### Signal Scope

* Normal modes benefit from some higher-frequency oscillations; avoid making only the fault modes visually interesting.
* Fault modes are deliberately manic.

### Reactor Balance

* Normal mode is hypnotic and should keep its smooth symmetrical feel.
* Higher states should use larger core pulsing.
* Fault mode should keep the unstable overdriven lobe behavior.

### Tech Readout

* Dense technical nonsense panel with numeric counter, bars, graphs, indicators, waveform, meters, and flashing status elements.
* Keep it visually busy without becoming unreadable.

### Off / Transitions

* Off submodes are charge-bay display transitions, not bay-door status screens.
* Closed-door state should generally end in true off because the physical bay door can cover the LCD.
* Standby must remain visible enough to be intentional.

## Showreels

Two showreel modes would be useful later.

### Droid Group Video Reel

Purpose: a punchy mode for filming and showing the display set.

Initial implementation:

* Command `0x80`.
* One-shot sequence, roughly 65 seconds.
* Includes all current modes and normal/fault contrast.
* Starts with wake and ends with sleep.

### R2 Demo Loop

Purpose: a calmer unattended mode to leave running on the droid.

Likely behavior:

* Longer dwell times.
* Mostly normal/idle states.
* Rare or optional fault flashes.
* Avoid constant high-brightness or manic screens.
* Avoid rapid cuts that distract from the rest of the droid.

## Candidate Future Work

### Protocol Refinement

The one-byte protocol is working well, but future integration may need a few reserved conventions.

Possible directions:

* Keep `0x90`-`0xFF` available for future expansion.
* Add a showreel major mode when the mode set is final enough.
* Define whether unassigned commands should always be ignored or optionally map to standby.
* Decide whether UART should ever report status back, or stay receive-only.

### Body Controller Integration

The Body Controller should eventually drive:

* Off/wake/sleep commands based on Charge Bay state.
* Normal display modes based on droid mood or system activity.
* Fault variants only when they make sense in the larger droid behavior.

### Rendering Cleanup

Possible low-risk cleanup areas:

* Shared color helpers.
* Shared waveform/noise helpers.
* A common mode interface if the mode list grows further.

Avoid cleanup that makes the mode files harder to read or adds framework weight.
