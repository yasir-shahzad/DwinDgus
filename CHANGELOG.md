# Changelog

## 1.0.0

Rewrite of the library on top of what the CR-10S Pro V2 printer firmware (`LCD_RTS.cpp`) does with its
DGUS display.

### Fixed (bugs in 0.0.1)
- `setRegister()` sent a malformed frame (length byte announced two data bytes, only one was sent).
  It now writes a full 16-bit word (`writeWord()`).
- `getRegister()` read the value from the wrong bytes of the reply.
- `showMessage()` invented an address from the page number and could overflow its 32-byte buffer. It is
  removed; use `writeText(vp, text, fieldBytes)` with the VP of your text control.
- `reset()`, `sleep()` and `wake()` wrote to wrong addresses. `reset()` now writes `55 AA 5A A5` to VP
  `0x0004`; `sleep()` / `wake()` use the backlight configuration at VP `0x0082`.
- Every write called `flush()` (blocking); frames are now written without waiting.

### Added
- Non-blocking receive state machine (`poll()`), resync on noise, half-frame timeout, oversize frame skip.
- Touch events: `attachHandler()` / `detachHandler()` (address table), `setCallback()` (default).
- Variable writes: 16/32-bit integers, word arrays, raw bytes, fixed-point, fill / clear.
- Text: padded field write, `FF FF` terminator, `printf` style, float text, clear, text lists.
- Reads: words, 16/32-bit, text, registers; touch events arriving during a read are still dispatched.
- System: page switch and read-back, backlight with standby, brightness read, sound, volume, soft / hard
  reset, `ping()`.
- Optional acknowledgement checking (`setAckMode()`), write gap, timeouts, frame counters.
- `DwinDgusDefs.h` with protocol constants and RGB565 colours.
- `DwinProfileCR10SPro.h`: complete variable map of the CR-10S Pro V2 display project.
- Examples: `Hello_World`, `TouchEvents`, `PrinterDashboard` (plus the minimal `Basic`, `ShowMessage`, `Register`).
- Host unit tests (`test/host`), `docs/PROTOCOL.md`, CI workflow, `library.json` for PlatformIO.

### Changed
- API names: `setRegister` / `getRegister` / `sendData` / `readData` still exist; new code should use the
  `write*` / `read*` functions, which return a `DwinStatus`.
- Version is now 1.0.0.
