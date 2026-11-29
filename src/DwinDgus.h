/**
 * @file DwinDgus.h
 * @author Yasir Shahzad (yasirshahzad918@gmail.com)
 * @brief Arduino library for DWIN DGUS II / T5L serial HMI displays.
 *
 * Features
 *  - Frame builder for register / variable read and write (single serial write per frame)
 *  - Non-blocking receive state machine with resync and per-frame timeout
 *  - Touch / key events delivered to per-address handlers (like a command table)
 *  - Blocking reads that never lose touch events that arrive while waiting
 *  - Text, integer, fixed-point and float helpers, text lists, clear helpers
 *  - Page switching, page read-back, backlight, standby, sound, reset
 *  - Optional "OK" acknowledgement checking
 *
 * Works with any Arduino Stream (HardwareSerial, SoftwareSerial, USB CDC,
 * ESP32 UARTs, STM32 ...).  Configure the port yourself (Serial1.begin(115200)).
 */

#ifndef DWIN_DGUS_H
#define DWIN_DGUS_H

#include <Arduino.h>
#include <stdarg.h>
#include "DwinDgusDefs.h"

/** A frame received from the display. */
struct DwinFrame {
    uint8_t  cmd;                       ///< DWIN_CMD_READ_VAR (touch / read reply) or DWIN_CMD_READ_REG
    uint16_t addr;                      ///< variable pointer (0x83) or register number (0x81)
    uint8_t  count;                     ///< words (0x83) or bytes (0x81) announced by the display
    uint8_t  dataLen;                   ///< bytes stored in data[]
    uint8_t  data[DWIN_MAX_PAYLOAD];    ///< raw payload, big-endian words

    /** Number of complete 16-bit words in data[]. */
    uint8_t wordCount() const { return dataLen / 2; }
    /** Word @p i as unsigned 16-bit. */
    uint16_t word(uint8_t i = 0) const {
        return (uint16_t)(((uint16_t)data[2 * i] << 8) | data[2 * i + 1]);
    }
    /** Word @p i as signed 16-bit. */
    int16_t int16(uint8_t i = 0) const { return (int16_t)word(i); }
    /** Two words starting at @p i as unsigned 32-bit (high word first). */
    uint32_t dword(uint8_t i = 0) const {
        return ((uint32_t)word(i) << 16) | word(i + 1);
    }
};

class DwinDgus {
public:
    /**
     * Called for every variable frame the display sends on its own (touch return
     * values, key codes) and has no dedicated handler.
     * @param addr   variable pointer the value belongs to
     * @param words  received 16-bit words (big-endian already converted)
     * @param count  number of words
     * @param user   pointer given at registration
     */
    typedef void (*VarCallback)(uint16_t addr, const uint16_t* words, uint8_t count, void* user);

    /**
     * @param serial Open serial port connected to the display.
     * @param baud   Informational only, the port must already be started.
     */
    explicit DwinDgus(Stream& serial, uint32_t baud = 115200);

    /** Clear the receive state and discard pending bytes. Call after Serial.begin(). */
    void begin();

    /* ------------------------------------------------------------ settings */

    /** Timeout for blocking reads and acknowledgements (default 100 ms). */
    void setTimeout(uint16_t ms) { _timeoutMs = ms; }
    /** Minimum time between two frames sent to the display (default 0). */
    void setWriteGap(uint16_t ms) { _writeGapMs = ms; }
    /** If the display project has "OK" replies enabled, wait for them after each write. */
    void setAckMode(bool enable) { _ackMode = enable; }
    /** Give up on a half-received frame after this many ms of silence (default 50). */
    void setFrameTimeout(uint16_t ms) { _frameTimeoutMs = ms; }

    /* ----------------------------------------------------------- receiving */

    /**
     * Process incoming bytes. Call as often as possible (every loop()).
     * Dispatches touch frames to handlers / the default callback.
     * @return true if at least one frame was completed.
     */
    bool poll();

    /** Handler for frames whose address has no dedicated handler. */
    void setCallback(VarCallback cb, void* user = nullptr);

    /**
     * Route frames of one variable address to @p cb (Marlin-style address table).
     * @return false if the table is full (see DWIN_MAX_HANDLERS) or cb is null.
     */
    bool attachHandler(uint16_t addr, VarCallback cb, void* user = nullptr);
    bool detachHandler(uint16_t addr);

    /** Last complete frame received (valid after poll() returned true). */
    const DwinFrame& lastFrame() const { return _last; }

    /** Counters for diagnostics. */
    uint32_t framesReceived() const { return _framesRx; }
    uint32_t framesDropped() const { return _framesBad; }
    uint32_t framesSent() const { return _framesTx; }

    /* ------------------------------------------------------ writing variables */

    /** Write one 16-bit word to variable pointer @p vp. */
    DwinStatus writeWord(uint16_t vp, uint16_t value);
    /** Write a signed 16-bit value. */
    DwinStatus writeInt16(uint16_t vp, int16_t value) { return writeWord(vp, (uint16_t)value); }
    /** Write a 32-bit value (two words, high word first). */
    DwinStatus writeDWord(uint16_t vp, uint32_t value);
    DwinStatus writeInt32(uint16_t vp, int32_t value) { return writeDWord(vp, (uint32_t)value); }
    /** Write @p count consecutive words (sent in frames of up to 16 words). */
    DwinStatus writeWords(uint16_t vp, const uint16_t* words, uint8_t count);
    /** Write raw bytes (max 252 per call). */
    DwinStatus writeBytes(uint16_t vp, const uint8_t* data, uint8_t len);
    /**
     * Write a float as a fixed-point integer: value * 10^decimals, rounded.
     * @param wide false = 16-bit (clamped to -32768..32767), true = 32-bit.
     * Example: writeFixed(0x1036, 215.4, 1) sends 2154 for a field showing one decimal.
     */
    DwinStatus writeFixed(uint16_t vp, float value, uint8_t decimals, bool wide = false);

    /** Write the same word to @p count consecutive words starting at @p vp (clears fields). */
    DwinStatus fillWords(uint16_t vp, uint16_t value, uint16_t count);
    /** Write zero to @p count words. */
    DwinStatus clearWords(uint16_t vp, uint16_t count) { return fillWords(vp, 0, count); }

    /* ----------------------------------------------------------------- text */

    /**
     * Write a text string.
     * @param fieldBytes size of the display field. 0 = send exactly the string.
     *        > 0 = pad with zero bytes up to fieldBytes (even), truncating longer
     *        text, so characters of a previous longer text do not stay on screen.
     * @param end DWIN_TEXT_FFFF appends 0xFFFF after the text (only if fieldBytes == 0).
     */
    DwinStatus writeText(uint16_t vp, const char* text, uint8_t fieldBytes = 0,
                         DwinTextEnd end = DWIN_TEXT_RAW);
    DwinStatus writeText(uint16_t vp, const String& text, uint8_t fieldBytes = 0,
                         DwinTextEnd end = DWIN_TEXT_RAW) {
        return writeText(vp, text.c_str(), fieldBytes, end);
    }
    /** printf style text (max 63 characters). Floats are not supported on AVR, use writeTextFloat(). */
    DwinStatus writeTextf(uint16_t vp, uint8_t fieldBytes, const char* fmt, ...)
#if defined(__GNUC__)
        __attribute__((format(printf, 4, 5)))
#endif
        ;
    /** Format @p value with @p decimals digits and write it as text. */
    DwinStatus writeTextFloat(uint16_t vp, float value, uint8_t decimals, uint8_t fieldBytes = 0);
    /** Erase a text field of @p fieldBytes bytes. */
    DwinStatus clearText(uint16_t vp, uint8_t fieldBytes);
    /**
     * Write a list of strings to consecutive text fields (file lists, menus).
     * Field n lives at baseVp + n * strideWords.
     */
    DwinStatus writeTextList(uint16_t baseVp, uint16_t strideWords, const char* const* items,
                             uint8_t count, uint8_t fieldBytes);

    /* ------------------------------------------------------ reading variables */

    /** Read @p count words (max DWIN_MAX_PAYLOAD / 2). */
    DwinStatus readWords(uint16_t vp, uint16_t* out, uint8_t count);
    DwinStatus readWord(uint16_t vp, uint16_t& out) { return readWords(vp, &out, 1); }
    DwinStatus readInt16(uint16_t vp, int16_t& out);
    DwinStatus readDWord(uint16_t vp, uint32_t& out);
    /** Read a text field into @p buf (always zero terminated, 0x00 and 0xFFFF end the text). */
    DwinStatus readText(uint16_t vp, char* buf, uint8_t bufSize);

    /* ----------------------------------------------------------- registers */

    DwinStatus writeRegister(uint8_t reg, const uint8_t* data, uint8_t len);
    DwinStatus writeRegister(uint8_t reg, uint8_t value) { return writeRegister(reg, &value, 1); }
    DwinStatus readRegister(uint8_t reg, uint8_t* out, uint8_t len);

    /* ------------------------------------------------------ system functions */

    /** Switch to a page (page ids are the picture numbers of your DGUS project). */
    DwinStatus setPage(uint16_t page);
    /** Read the current page. */
    DwinStatus getPage(uint16_t& page);
    /** Set backlight in percent (0-100); the standby level is set equal so the screen never dims. */
    DwinStatus setBrightness(uint8_t percent);
    /**
     * Backlight with standby: @p onPercent while active, @p standbyPercent after
     * @p standbySeconds without touch (0-655 s).
     */
    DwinStatus setBacklight(uint8_t onPercent, uint8_t standbyPercent, uint16_t standbySeconds);
    /** Read the current backlight in percent. */
    DwinStatus getBrightness(uint8_t& percent);
    /** Backlight off / back to the last brightness set. */
    DwinStatus sleep();
    DwinStatus wake();
    /** Play track(s) from the display's sound memory (layout used by the CR-10S Pro firmware). */
    DwinStatus playSound(uint8_t startId, uint8_t trackCount = 1, uint8_t volume = 0x80);
    /** Set the sound volume 0-255. */
    DwinStatus setVolume(uint8_t volume);
    /** Restart the display. @p hard also resets the on-board peripherals. */
    DwinStatus reset(bool hard = false);
    /** True if the display answers a read. */
    bool ping();

    /* ------------------------------------------------- low level and legacy */

    /** Send a complete, ready made frame (header and length included). */
    void sendData(const uint8_t* data, size_t len);
    /** Read up to @p maxLen raw bytes waiting on the port. */
    size_t readData(uint8_t* buffer, size_t maxLen);
    /** Legacy: same as writeWord(). */
    void setRegister(uint16_t address, uint16_t value) { writeWord(address, value); }
    /** Legacy: reads one word, returns 0 on failure. */
    uint16_t getRegister(uint16_t address);

private:
    enum RxState : uint8_t { RX_H1, RX_H2, RX_LEN, RX_BODY, RX_SKIP };

    struct Handler {
        uint16_t addr;
        VarCallback cb;
        void* user;
    };

    DwinStatus sendFrame(uint8_t cmd, const uint8_t* head, uint8_t headLen,
                         const uint8_t* data, uint8_t dataLen, uint8_t padLen, uint8_t padByte);
    DwinStatus writeVar(uint16_t vp, const uint8_t* data, uint8_t len);
    bool feed(uint8_t byte);
    bool parseBody();
    void dispatch(const DwinFrame& f);
    DwinStatus waitFor(uint8_t cmd, uint16_t addr, DwinFrame* out);

    Stream& _serial;
    uint32_t _baud;
    uint16_t _timeoutMs;
    uint16_t _frameTimeoutMs;
    uint16_t _writeGapMs;
    bool _ackMode;
    uint8_t _brightness;

    RxState _state;
    uint8_t _rxLen;
    uint8_t _rxPos;
    uint8_t _rxBuf[DWIN_MAX_PAYLOAD + 5];
    uint32_t _lastRxMs;
    uint32_t _lastTxMs;
    bool _ack;
    bool _dispatching;

    DwinFrame _last;
    VarCallback _defaultCb;
    void* _defaultUser;
    Handler _handlers[DWIN_MAX_HANDLERS];

    uint32_t _framesRx;
    uint32_t _framesBad;
    uint32_t _framesTx;
};

#endif // DWIN_DGUS_H
