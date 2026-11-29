# DWIN DGUS II serial protocol (as used by this library)

All multi-byte values are big-endian. Every frame, in both directions:

```
5A A5 | LEN | CMD | payload...
```

`LEN` is the number of bytes after the `LEN` byte (`CMD` + payload). Maximum 255.

| CMD | Meaning | Payload (to display) | Reply payload |
|---|---|---|---|
| `0x80` | write register | `REG data...` | `4F 4B` ("OK") if enabled |
| `0x81` | read register | `REG byteCount` | `REG byteCount data...` |
| `0x82` | write variable | `VP_H VP_L data...` | `4F 4B` ("OK") if enabled |
| `0x83` | read variable | `VP_H VP_L wordCount` | `VP_H VP_L wordCount data...` |

A variable (VP) is a 16-bit address in the display's memory; data is a sequence of 16-bit words.
Registers are 8-bit addresses of the display's system registers.

## Touch events

A touch control with *return key code* enabled (also data input, slider, keypad) makes the display send,
on its own, a `0x83` frame with the control's VP and the new value:

```
5A A5 06 83 10 04 01 00 F0      VP 0x1004, 1 word, value 0x00F0
```

`DwinDgus::poll()` parses these and calls the handler attached to the VP.

## Examples (bytes on the wire)

| Action | Call | Frame |
|---|---|---|
| write 0x1234 to VP 0x1000 | `writeWord(0x1000, 0x1234)` | `5A A5 05 82 10 00 12 34` |
| write 32-bit value | `writeDWord(0x1000, 0x12345678)` | `5A A5 07 82 10 00 12 34 56 78` |
| switch to page 2 | `setPage(2)` | `5A A5 07 82 00 84 5A 01 00 02` |
| text "Hi" into 6-byte field | `writeText(0x2000, "Hi", 6)` | `5A A5 09 82 20 00 48 69 00 00 00 00` |
| read VP 0x1036 | `readWord(0x1036, v)` | `5A A5 04 83 10 36 01` -> reply `5A A5 06 83 10 36 01 00 D7` |
| read current page | `getPage(p)` | `5A A5 03 81 14 02` -> reply `5A A5 05 81 14 02 00 07` |
| restart display | `reset()` | `5A A5 07 82 00 04 55 AA 5A A5` |
| backlight 80 %, 10 % after 5 s | `setBacklight(80, 10, 5)` | `5A A5 07 82 00 82 50 0A 01 F4` |
| play sound | `playSound(6, 4, 0x80)` | `5A A5 07 82 00 A0 06 04 80 A0` |

These frames are checked by `test/host/test_dwin.cpp`; the framing follows the CR-10S Pro V2 firmware code
(`RTS_SndData`, `RTS_RecData`). They have not been captured from a live display here.

## System addresses used by the library

| Address | Access | Use |
|---|---|---|
| register `0x14` | read, 2 bytes | current page |
| VP `0x0004` | write | reset: `55 AA 5A A5` (soft), `55 AA 5A 5A` (also peripherals) |
| VP `0x0031` | read | current backlight (low byte, percent) |
| VP `0x0082` | write, 4 bytes | backlight: on %, standby %, standby time (units of 10 ms, high byte first) |
| VP `0x0084` | write, 4 bytes | page switch: `5A 01` + page number (16 bit) |
| VP `0x00A0` | write, 4 bytes | play sound (`start id, count, volume, A0`, as in the CR-10S Pro firmware) |
| VP `0x00A1` | write | sound volume in the high byte |

Sources: CR-10S Pro V2 firmware (`ExchangepageAddr`, `SoundAddr`, `StartSoundSet`), libdgus_ii
(`dgus_reg.h`), dWin and DWIN2_Display (backlight, reset). Behaviour can differ between DGUS firmware
versions; the sound and backlight layouts in particular follow those projects, so confirm them on your
own display.

## Text

Text is plain bytes. A shorter string written over a longer one leaves the old characters, so either
pad the field (`writeText(vp, s, fieldBytes)` pads with zero bytes, as the CR-10S Pro firmware does) or end
the text with `FF FF` (`DWIN_TEXT_FFFF`) if your control uses that terminator.

## Numbers

Numeric controls show integers; decimals are produced by the control's "decimal places" setting.
Send `value * 10^decimals`, for example `writeFixed(vp, 21.5f, 1)` sends 215. 32-bit variables are two
words, high word first.
