# DwinDgus

Arduino library for **DWIN DGUS II / T5L serial HMI displays**. It covers the whole serial protocol
(register and variable read/write, touch events, pages, backlight, sound) and is built on what runs in a
real product: the DGUS display code of the Creality CR-10S Pro V2 printer firmware.

- Works with any Arduino `Stream`: `HardwareSerial`, `SoftwareSerial`, ESP32 UARTs, STM32, RP2040, USB CDC
- Non-blocking receiver with resynchronisation, so noise or a half frame never hangs the sketch
- Touch events go to **per-address handlers** (a command table instead of a giant `switch`)
- Blocking reads never lose a touch event that arrives while they wait
- Text, integers, fixed-point and float helpers; text lists (file lists, menus); field clearing
- Page switch / page read-back, backlight with standby, sound, reset, optional `OK` acknowledgement check
- Unit tested on a PC (81 checks; expected frames follow the framing in the printer firmware code)

> Tested: protocol layer on the PC, and compiled for ATmega2560 and ATmega328P (about 6 KB flash).
> Not yet run against a physical display from this repository, and not compiled for ESP32 / STM32.

## Installation

Arduino IDE: *Sketch -> Include Library -> Add .ZIP Library* with a zip of this repository, or copy the
`DwinDgus` folder to your `libraries` directory. PlatformIO: `lib_deps = https://github.com/yasir-shahzad/DwinDgus`.

## Quick start

```cpp
#include <DwinDgus.h>

DwinDgus lcd(Serial1);                    // Serial2 on ESP32

void setup() {
  Serial1.begin(115200);                  // you configure the port, the library only uses it
  lcd.begin();

  lcd.setBrightness(80);                  // percent
  lcd.setPage(1);                         // picture number of your DGUS project
  lcd.writeText(0x2000, "Hello, DWIN!", 20);   // 20 = text field size, old characters are cleared
  lcd.writeFixed(0x1010, 21.5f, 1);       // sends 215 for a field with one decimal
}

void onButton(uint16_t vp, const uint16_t* words, uint8_t count, void*) {
  if (count && words[0] == 1) lcd.setPage(2);
}

void loop() {
  lcd.poll();                             // parses touch frames, calls handlers
}
```

Register the handler once: `lcd.attachHandler(0x1100, onButton);`.

## Wiring

| Display | Board |
|---|---|
| RX | TX of the serial port |
| TX | RX of the serial port |
| GND | GND |
| 5 V | 5 V |

Check the logic level of your display (most DWIN DGUS II panels use 3.3 V logic and tolerate 5 V on RX;
confirm in the datasheet of your model). The default baud rate is 115200; `SoftwareSerial` on an Uno is
reliable only up to about 57600.

## Examples

| Example | What it shows |
|---|---|
| [`Hello_World`](examples/Hello_World/Hello_World.ino) | ping, backlight, page switch and read-back, text, integers, fixed point, `printf` text, sound |
| [`TouchEvents`](examples/TouchEvents/TouchEvents.ino) | handler table for button, slider and keypad, default callback, writing from a handler |
| [`PrinterDashboard`](examples/PrinterDashboard/PrinterDashboard.ino) | temperatures, progress, time, SD file list, status icons, stop / pause / resume, change-only updates; modelled on the CR-10S Pro V2 firmware |
| [`Basic`](examples/Basic/Basic.ino), [`ShowMessage`](examples/ShowMessage/ShowMessage.ino), [`Register`](examples/Register/Register.ino) | the smallest possible sketches |

## API overview

All write and read functions return a `DwinStatus`: `DWIN_OK`, `DWIN_TIMEOUT`, `DWIN_BAD_ARG`,
`DWIN_TOO_LARGE` or `DWIN_NO_ACK`.

**Receiving**

| Function | Purpose |
|---|---|
| `poll()` | process incoming bytes, run handlers; call every `loop()` |
| `attachHandler(vp, cb, user)` / `detachHandler(vp)` | handler for one variable address (up to `DWIN_MAX_HANDLERS`, default 8) |
| `setCallback(cb, user)` | handler for every address without its own |
| `lastFrame()` | last complete `DwinFrame` (`word(i)`, `int16(i)`, `dword(i)`) |
| `framesReceived()`, `framesDropped()`, `framesSent()` | diagnostics |

**Writing variables**

`writeWord`, `writeInt16`, `writeDWord`, `writeInt32`, `writeWords`, `writeBytes`,
`writeFixed(vp, value, decimals, wide)`, `fillWords`, `clearWords`

**Text**

`writeText(vp, text, fieldBytes, end)`, `writeTextf(vp, fieldBytes, fmt, ...)`,
`writeTextFloat(vp, value, decimals, fieldBytes)`, `clearText(vp, fieldBytes)`,
`writeTextList(baseVp, strideWords, items, count, fieldBytes)`

`fieldBytes` is the size of the display field: the text is padded with zero bytes up to it (and cut if
longer) so characters of an earlier, longer text do not stay on screen. This is the method the CR-10S Pro
firmware uses for file names.

**Reading**

`readWords`, `readWord`, `readInt16`, `readDWord`, `readText`, `readRegister`, `getPage`,
`getBrightness`, `ping`. Reads wait up to `setTimeout()` ms (default 100) and keep dispatching touch events.

**System**

`setPage`, `setBrightness`, `setBacklight(on%, standby%, seconds)`, `sleep`, `wake`,
`playSound(startId, count, volume)`, `setVolume`, `reset(hard)`, `writeRegister`

**Settings**

`setTimeout`, `setFrameTimeout`, `setWriteGap`, `setAckMode`

The protocol itself (frame layout, system addresses, how a touch arrives) is documented in
[`docs/PROTOCOL.md`](docs/PROTOCOL.md).

## Display project (DGUS)

The library talks to a display; what appears on it is defined by your DGUS project (`.hmi`, built with
the DWIN DGUS tool). Every control there has a variable pointer (VP) that you use as the address in
`writeWord()`, `writeText()` and `attachHandler()`.

An optional profile with the complete variable map of the CR-10S Pro V2 project is included:
`#include <DwinProfileCR10SPro.h>` (namespace `cr10spro`). It only matches a display flashed with that
project, but it is a full real-world address map and is used by the `PrinterDashboard` example.

## Behaviour to know

- Do not wait for a reply inside a touch handler (`read...()` or ack mode): frames that arrive during a
  nested read cannot be dispatched again and are dropped.
- With the `OK` reply enabled in the display project, call `setAckMode(true)`; every write then waits
  for the acknowledgement and returns `DWIN_NO_ACK` if it does not come.
- A frame carries at most 252 data bytes; longer text returns `DWIN_TOO_LARGE`.
- `DWIN_MAX_PAYLOAD` (default 64 bytes) limits how much data a received frame can hold; define it
  before including the header (or with `-D`) if you read longer text.

## Tests

```bash
cd test/host
g++ -std=c++11 -Wall -Wextra -I. -I../../src test_dwin.cpp ../../src/DwinDgus.cpp -o test_dwin
./test_dwin
```

A small Arduino shim and a mock serial port let the protocol layer run on a PC. The expected frames
(page switch, sound, text, reads) follow the framing used in the CR-10S Pro V2 firmware code.

## Credits

Protocol facts and addresses come from the CR-10S Pro V2 Marlin firmware (`LCD_RTS.h`, `LCD_RTS.cpp`)
and from the open source libraries
[akkoyun/dWin](https://github.com/akkoyun/dWin),
[pervu/DWIN2_Display](https://github.com/pervu/DWIN2_Display) and
[ginge/libdgus_ii](https://github.com/ginge/libdgus_ii).

## Author

Yasir Shahzad (<yasirshahzad918@gmail.com>)

## License

MIT License
