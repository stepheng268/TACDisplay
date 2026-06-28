# Pinmap

Target board: Waveshare RP2040-LCD-1.28.

Source: Waveshare RP2040-LCD-1.28 wiki pinout.

## Built-In LCD

The LCD is a GC9A01A 240x240 round display connected over SPI.

| RP2040 GPIO | Signal | Function |
| --- | --- | --- |
| GP8 | LCD_DC | LCD command/data select |
| GP9 | LCD_CS | LCD chip select |
| GP10 | LCD_CLK | LCD SPI clock |
| GP11 | LCD_DIN | LCD SPI MOSI/data input |
| GP12 | LCD_RST | LCD reset |
| GP25 | LCD_BL | LCD backlight control |

Notes:

* The LCD does not use a MISO/readback line.
* Treat these GPIOs as reserved for the display driver.
* GP25 controls the backlight and should be initialized explicitly during display startup.

## Built-In Board Signals

These pins are connected to onboard peripherals or board control and should not be reused casually.

| RP2040 GPIO | Signal | Function |
| --- | --- | --- |
| GP6 | IMU_SDA | QMI8658C I2C SDA |
| GP7 | IMU_SCL | QMI8658C I2C SCL |
| GP23 | IMU_INT1 | QMI8658C interrupt 1 |
| GP24 | IMU_INT2 | QMI8658C interrupt 2 |
| GP29 | BAT_ADC | Battery voltage ADC input |

## External Interfaces

USB-C is used for development and debug serial.

The Body Controller input is currently assigned to `Serial1` using the Raspberry Pi Pico default UART pins.

| RP2040 GPIO | Signal | Function |
| --- | --- | --- |
| GP0 | UART1_TX | Debug/optional transmit from TAC Display |
| GP1 | UART1_RX | Command byte input from Body Controller |

Notes:

* The intended Body Controller path is RX-only for normal use.
* USB serial accepts terminal-friendly ASCII hex commands for development.
* UART1 accepts raw one-byte commands at 4800 8N1.
