# ATB COG I2C 2x16: ST7032i character LCD for ESPHome

![ATB COG I2C 2x16](docs/images/atb-cog-2x16.jpg)

**ATB COG I2C 2x16** is a 2x16 character LCD module made by [ATNEL](https://atnel.pl). The display is a COG (Chip On Glass) type with the ST7032i controller and a native I2C interface, so it needs only two signal wires and no PCF8574 expander. This repository contains:

- **`atnel_cog_2x16_st7032`**, an ESPHome external component that drives the display,
- a **ready-to-flash example project** for a NodeMCU (ESP8266) board: a clock with the date, synchronised by NTP,
- the **hardware documentation**: board views, connectors, jumpers.

Buy the module: https://sklep.atnel.pl/pl/p/Wyswietlacz-alfanumeryczny-2x16-I2C-ATNEL-COG-Chip-On-Glass-/292

Author: Mirosław Kardaś (ATNEL). Hardware design: Paweł Kardaś (ATNEL).

## Contents

- [Features](#features)
- [The module](#the-module)
- [Connectors](#connectors)
- [Jumpers](#jumpers)
- [Wiring](#wiring)
- [Quick start](#quick-start)
- [Configuration](#configuration)
- [Lambda API](#lambda-api)
- [Backlight](#backlight)
- [Refresh on demand](#refresh-on-demand)
- [User-defined characters](#user-defined-characters)
- [I2C error handling](#i2c-error-handling)
- [Example project](#example-project)
- [Troubleshooting](#troubleshooting)
- [Hardware documentation](#hardware-documentation)
- [Based on](#based-on)
- [License](#license)

## Features

- Native I2C: only SDA and SCL, no expander
- Contrast set in software, 0 to 63, no potentiometer
- Backlight switched from a GPIO pin
- Up to 8 user-defined characters
- Familiar ESPHome display calls: `print`, `printf`, `strftime`
- I2C errors are detected and reported, the display recovers after a reconnect
- Optional hardware reset pin
- Works on ESP8266 and ESP32

## The module

| Part | Details |
|---|---|
| Display | COG character LCD, 2 lines of 16 characters |
| Controller | ST7032i |
| Interface | I2C, pull-up resistors for SDA and SCL are on the board |
| I2C address | `0x3E` in the 7-bit form used by ESPHome, `0x7C` in the 8-bit form used by the datasheet |
| Contrast | set by a command, no potentiometer |
| Backlight | switched by the LED pin, or permanently on with jumper JP3 |
| Supply | 3.3 V or 5 V, selected with jumpers JP1 and JP2 |

A single ST7032 controller drives at most 2 lines of 16 characters, so the display size is fixed in the component.

## Connectors

The board has two pin headers with the same signals. Use whichever fits your project.

**J1, 6 pins**

| Pin | Signal | Function |
|---|---|---|
| 1 | VCC | supply, 3.3 V or 5 V (see [Jumpers](#jumpers)) |
| 2 | GND | ground |
| 3 | SCL | I2C clock |
| 4 | SDA | I2C data |
| 5 | RST | display reset, optional |
| 6 | LED | backlight control |

**Second header, 7 pins**

| Signal | Function |
|---|---|
| GND | ground |
| VCC | supply, 3.3 V or 5 V |
| NC | not connected |
| SCL | I2C clock |
| SDA | I2C data |
| RST | display reset, optional |
| LED | backlight control |

The signal names are printed on both sides of the board next to each pin.

## Jumpers

| Jumper | Type | Function |
|---|---|---|
| JP1 | 2 pins | supply voltage: fitted (ON) for 3.3 V, removed (OFF) for 5 V |
| JP2 | 3 pins | supply voltage: position 1-2 for 3.3 V, position 2-3 for 5 V |
| JP3 | solder jumper "LED ON" | closed: the backlight is on all the time and the LED pin has no effect. Open: the backlight is switched by the LED pin. Open by default |

Set JP1 and JP2 together, both for the same supply voltage:

| Supply | JP1 | JP2 |
|---|---|---|
| 3.3 V | fitted (ON) | 1-2 |
| 5 V | removed (OFF) | 2-3 |

The same table is printed on the bottom side of the board.

ESP8266 and ESP32 work with 3.3 V logic, so power the module from 3.3 V and set the jumpers for 3.3 V.

## Wiring

| Module pin | NodeMCU (ESP8266) | ESP32 |
|---|---|---|
| VCC | 3V3 | 3V3 |
| GND | GND | GND |
| SCL | D1 (GPIO5) | GPIO22 |
| SDA | D2 (GPIO4) | GPIO21 |
| LED | D5 (GPIO14), optional | any free output, optional |
| RST | optional | optional |

- No external pull-up resistors are needed, they are on the board.
- Connect LED only if you want to switch the backlight from your program. See [Backlight](#backlight).
- Connect RST only if you want a hardware reset of the display at start. Then set `reset_pin` in the configuration.

## Quick start

### In ESPHome Studio2

The example is a native project of [ESPHome Studio2](https://ehs.atnel.pl/), the visual IDE by ATNEL for ESPHome projects.

1. Copy the folder [`example/esp8266-cog-test`](example/esp8266-cog-test) into your ESPHome Studio2 workspace.
2. Open the project and set your WiFi name and password. The project reads them from `secrets.yaml` as `wifi_ssid` and `wifi_password`.
3. Connect the board with a USB cable, then compile and upload.

After the first upload the display shows the time in the top line and the date in the bottom line. Later uploads can go over WiFi.

### In plain ESPHome

Add the component to your ESPHome configuration. ESPHome downloads it from GitHub during the build, nothing has to be copied by hand.

```yaml
esphome:
  name: cog-clock

esp8266:
  board: nodemcuv2

external_components:
  - source: github://atnel/atnel-cog-component
    components: [atnel_cog_2x16_st7032]

wifi:
  ssid: !secret wifi_ssid
  password: !secret wifi_password

api:

ota:
  platform: esphome

logger:

time:
  - platform: sntp
    id: sntp_time
    timezone: Europe/Warsaw

i2c:
  sda: GPIO4
  scl: GPIO5
  frequency: 400kHz
  scan: true

display:
  - platform: atnel_cog_2x16_st7032
    id: cog_lcd
    update_interval: 1s
    lambda: |-
      auto now = id(sntp_time).now();
      if( now.is_valid() ) {
        it.strftime(4, 0, "%H:%M:%S", now);
        it.strftime(3, 1, "%d.%m.%Y", now);
      } else {
        it.print(0, 0, "Waiting for NTP");
      }
```

To use a local copy instead, put the folder `components/atnel_cog_2x16_st7032` next to your YAML file and point ESPHome to it:

```yaml
external_components:
  - source:
      type: local
      path: components
    components: [atnel_cog_2x16_st7032]
```

## Configuration

```yaml
display:
  - platform: atnel_cog_2x16_st7032
    id: cog_lcd
    address: 0x3E
    contrast: 32
    update_interval: 1s
    backlight_pin: GPIO14
    reset_pin: GPIO16
    user_characters:
      - position: 0
        data: [0x06, 0x09, 0x09, 0x06, 0x00, 0x00, 0x00, 0x00]
    lambda: |-
      it.print(0, 0, "Hello World!");
```

| Option | Required | Default | Description |
|---|---|---|---|
| `address` | no | `0x3E` | I2C address in the 7-bit form |
| `contrast` | no | `32` | contrast, 0 to 63 |
| `update_interval` | no | `5s` | how often the lambda is called; `never` disables the automatic refresh |
| `backlight_pin` | no | none | output connected to the LED pin of the module |
| `reset_pin` | no | none | output connected to the RST pin of the module |
| `user_characters` | no | none | up to 8 user-defined characters, each position only once |
| `lambda` | no | none | the code that draws the screen |

Both pins accept the full ESPHome pin schema, for example `inverted: true`.

The options `columns` and `rows` from earlier versions are still accepted, but only with the values `16` and `2`. They have no effect and can be removed.

## Lambda API

In the lambda the display is available as `it`. Columns are numbered 0 to 15 and rows 0 to 1.

### Text

```cpp
it.print("Hello");                          // at the current cursor position
it.print(0, 0, "Line 1");                   // at column, row
it.print(0, 1, "Line 2");

it.printf("Val: %d", my_int);               // formatted output
it.printf(0, 1, "T: %.1f C", temp);         // formatted, at column and row

it.strftime("%H:%M:%S", id(sntp_time).now());
it.strftime(0, 0, "%H:%M", id(sntp_time).now());
```

`print()` without coordinates continues where the previous call ended, so a line can be built in steps:

```cpp
it.print(0, 1, "Temp:");
it.print(" 21.5");
it.print("\x80");            // user-defined character 0
it.print("C");
```

Text that does not fit in the line is cut at column 16. The formatted text of one `printf` or `strftime` call can be up to 63 characters long.

### Display control

```cpp
it.clear();                  // clear the whole display
it.clear_line(0);            // clear the top line
it.clear_line(1);            // clear the bottom line
it.set_cursor(5, 0);         // move the cursor to column 5, row 0
it.cursor_on();              // show the underline cursor
it.cursor_off();             // hide the cursor
it.blink_on();               // blinking block cursor
it.blink_off();              // stop blinking
it.set_contrast_value(40);   // change the contrast at runtime, 0 to 63
```

The display is cleared before every call of the lambda, so the lambda always draws the complete screen.

## Backlight

The backlight is not part of the I2C interface. It is switched by the LED pin of the module: a HIGH level turns it on.

Connect the LED pin to a free output and name that output in the configuration:

```yaml
display:
  - platform: atnel_cog_2x16_st7032
    id: cog_lcd
    backlight_pin: GPIO14
```

The backlight is on after start. Control it from the lambda:

```cpp
it.backlight();                // on
it.no_backlight();             // off
it.set_backlight(false);       // on or off from a condition
if( it.is_backlight_on() ) {
  // ...
}
```

or from any automation, through the display `id`:

```yaml
binary_sensor:
  - platform: gpio
    pin: GPIO12
    name: "Motion"
    on_press:
      - lambda: 'id(cog_lcd).backlight();'
    on_release:
      - lambda: 'id(cog_lcd).no_backlight();'
```

Jumper JP3 must be open, which is its default state. With JP3 closed the backlight is on all the time and `backlight_pin` has no effect.

Without `backlight_pin` in the configuration these calls only change the stored state and do not switch anything.

## Refresh on demand

The display is a polling component, so the standard ESPHome action `component.update` redraws it at any moment. To redraw only when the content changes, disable the automatic refresh and call the action yourself:

```yaml
display:
  - platform: atnel_cog_2x16_st7032
    id: cog_lcd
    update_interval: never
    lambda: |-
      it.printf(0, 0, "T: %.1f C", id(room_temperature).state);

sensor:
  - platform: dallas_temp
    id: room_temperature
    on_value:
      - component.update: cog_lcd
```

## User-defined characters

The display stores up to 8 characters of your own design, in positions 0 to 7. Each character is 5 pixels wide and 8 pixels high. It is defined by 8 bytes, one per row from top to bottom, and the lower 5 bits of each byte are the pixels of that row.

```yaml
user_characters:
  - position: 0                # degree symbol
    data: [0x06, 0x09, 0x09, 0x06, 0x00, 0x00, 0x00, 0x00]
  - position: 1                # thermometer
    data: [0x04, 0x0A, 0x0A, 0x0E, 0x0E, 0x1F, 0x1F, 0x0E]
  - position: 2                # antenna
    data: [0x00, 0x0E, 0x04, 0x04, 0x04, 0x04, 0x0E, 0x04]
  - position: 3                # droplet
    data: [0x04, 0x04, 0x0A, 0x0A, 0x11, 0x11, 0x11, 0x0E]
```

### Character codes 0x80 to 0x87

In a C string the byte `0x00` ends the text, so character 0 cannot be printed with its own code. The component uses the method of the MK_LCD library by ATNEL: the codes `0x80` to `0x87` in a string are sent to the display as characters 0 to 7.

| Position | Code in a string | Note |
|---|---|---|
| 0 | `\x80` | the only way to print character 0 |
| 1 | `\x81` | `\x01` also works |
| 2 | `\x82` | `\x02` also works |
| 3 | `\x83` | `\x03` also works |
| 4 | `\x84` | `\x04` also works |
| 5 | `\x85` | `\x05` also works |
| 6 | `\x86` | `\x06` also works |
| 7 | `\x87` | `\x07` also works |

**Important:** when a hex escape is followed by a character that is a valid hex digit (0-9, a-f, A-F), C++ reads them as one escape sequence. Split the string in such places:

```cpp
it.printf(0, 0, "21.5\x80" "C");   // correct: character 0, then the letter C
it.printf(0, 0, "21.5\x80C");      // wrong: read as one escape \x80C
```

```cpp
it.printf(0, 0, "\x81 21.5\x80" "C");    // thermometer, temperature, degree, C
it.printf(0, 1, "\x83 65%%");            // droplet, humidity
```

## I2C error handling

Every transfer to the display is checked.

- **No display at start.** The component logs `No response from ST7032 at I2C address 0x3E` and is marked as failed. The rest of the device works normally.
- **Connection lost while running.** The component logs one warning, `I2C communication failed (address 0x3E) - retrying on every update`, sets its warning flag and tries again on every update.
- **Connection restored.** The display is initialised again, the user-defined characters are reloaded and the log shows `I2C communication restored`. No restart is needed.

The initialisation of the ST7032 includes a 200 ms wait for its voltage booster. After a restored connection ESPHome may therefore print once that the display "took a long time for an operation". This is expected.

## Example project

The folder [`example/esp8266-cog-test`](example/esp8266-cog-test) holds a complete project for a NodeMCU board:

- the time with seconds in the top line and the full date in the bottom line, both from NTP,
- a backlight demo: the backlight goes off for one second in every fifth second,
- Home Assistant API, OTA updates and a fallback access point.

Wiring: SDA to D2, SCL to D1, LED to D5, VCC to 3V3, GND to GND.

How to use it:

1. Copy the folder `example/esp8266-cog-test` to your computer.
2. Copy `secrets.yaml.example` to `secrets.yaml` and enter your WiFi name and password.
3. Build and flash:
   - **ESPHome:** `esphome run esp8266-cog-test.yaml`
   - **ESPHome Studio2:** put the folder into your workspace, open the project, compile and upload.

The first upload goes through USB. Later uploads can go over WiFi.

## Troubleshooting

**The log shows `No response from ST7032 at I2C address 0x3E`.**
Check the wiring of SDA and SCL, the supply and the position of JP1 and JP2. The I2C scan in the log should list a device at `0x3E`.

**The display works but the characters are faint or too dark.**
Change `contrast`. Check also that JP1 and JP2 are set for the supply voltage you use.

**The backlight does not react to `backlight_pin`.**
Jumper JP3 is closed, so the backlight is on all the time. Open JP3.

**The backlight works the other way round.**
Add `inverted: true` to the pin:

```yaml
backlight_pin:
  number: GPIO14
  inverted: true
```

**A user-defined character cuts the text or shows a wrong sign.**
Use the codes `\x80` to `\x87` and split the string before a hex digit. See [Character codes 0x80 to 0x87](#character-codes-0x80-to-0x87).

**The configuration is rejected with a message about `columns` or `rows`.**
The display size is fixed at 2 lines of 16 characters. Remove both options.

## Hardware documentation

| File | Content |
|---|---|
| [3D model (PDF)](docs/ATB-COG-I2C-2x16_rev2_3D.pdf) | interactive 3D view of revision 2, open it in Adobe Acrobat Reader |

Quick views of revision 2, for those who cannot open the 3D PDF:

| Top | Bottom |
|---|---|
| ![Top view](docs/images/atb-cog-2x16-rev2-top.jpg) | ![Bottom view](docs/images/atb-cog-2x16-rev2-bottom.jpg) |

The bottom side carries the full description of the connector J1 and of the jumpers JP1, JP2 and JP3.

The module and the display itself:

| Module | Display |
|---|---|
| ![ATB COG I2C 2x16 module](docs/images/atb-cog-2x16-module.jpg) | ![COG display](docs/images/atb-cog-2x16-display.jpg) |

## Based on

MK_LCD ver 3.0 library by Mirosław Kardaś ([ATNEL](https://atnel.pl)), originally written for AVR microcontrollers and ported to an ESPHome C++ component.

## License

Released under the [MIT License](LICENSE). You may use, modify and distribute this code for any purpose, including commercial use.

Created by Mirosław Kardaś (ATNEL).

- ESPHome Studio: https://ehs.atnel.pl
- ATNEL Academy: https://akademia.atnel.pl
