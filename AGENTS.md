# AGENTS.md

## Project Overview

TAC Display firmware for the Waveshare RP2040-LCD-1.28 module.

The display is a self-contained graphical accessory used within the Astromech Charge Bay. It is not safety critical and does not control any vehicle functions.

Primary goals:

* Render a smooth circular TAC-style display.
* Maintain responsive UI updates.
* Support future UART communication with the Body Controller.
* Keep architecture simple and maintainable.

## Hardware

### MCU

* RP2040
* 133 MHz dual-core Cortex-M0+
* 264 KB RAM
* 2 MB Flash

### Display

* GC9A01A
* 240x240 round LCD
* SPI interface

### Interfaces

* USB serial for development
* UART for future Body Controller integration

## Software Architecture

The firmware should remain simple.

Current design:

* Display task
* Animation/state task
* Optional UART task

Avoid introducing unnecessary abstractions, RTOS frameworks, or complex dependency trees.

## Display Guidelines

* Prefer smooth animation over excessive visual complexity.
* Minimize full-screen redraws where practical.
* Use precomputed lookup tables for trigonometric functions if performance becomes a concern.
* Avoid dynamic memory allocation during normal operation.

## Communication

The USB Serial port shall support dev-friendly communications for development and debugging.

Due to hardware constraints the Body Controller port is Rx only and messages will be limited to 1-byte which will be binary coded.

## Coding Standards

* C++17
* PlatformIO
* Arduino framework

Prefer:

* constexpr
* enum class
* fixed-width integer types
* non-blocking state machines

Avoid:

* delay() in production code
* global mutable state where unnecessary
* heap allocation during runtime

## Performance Targets

* Stable display refresh
* No visible UI stutter
* Fast startup
* Responsive serial command handling

## Scope Control

This project is a display controller.

Do not add:

* Wi-Fi
* Bluetooth
* OTA updates
* Web servers
* Configuration portals

Those functions belong elsewhere in the droid architecture.

Keep the TAC Display focused on rendering and presentation.
