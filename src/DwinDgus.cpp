/**
 * @file DwinDgus.cpp
 * @author Yasir Shahzad (yasirshahzad918@gmail.com)
 * @brief Implementation of the DWIN DGUS II / T5L serial display library.
 */

#include "DwinDgus.h"
#include <stdio.h>
#include <string.h>

/* Largest data block that fits in one frame together with CMD + 2 address bytes. */
static const uint8_t kMaxVarData = DWIN_MAX_FRAME_BODY - 3;
/* Words sent per frame by writeWords() / fillWords(). */
static const uint8_t kChunkWords = 16;

DwinDgus::DwinDgus(Stream& serial, uint32_t baud)
    : _serial(serial), _baud(baud), _timeoutMs(100), _frameTimeoutMs(50), _writeGapMs(0),
      _ackMode(false), _brightness(100), _state(RX_H1), _rxLen(0), _rxPos(0), _lastRxMs(0),
      _lastTxMs(0), _ack(false), _dispatching(false), _defaultCb(nullptr), _defaultUser(nullptr),
      _framesRx(0), _framesBad(0), _framesTx(0) {
    memset(&_last, 0, sizeof(_last));
    memset(_rxBuf, 0, sizeof(_rxBuf));
    memset(_handlers, 0, sizeof(_handlers));
}

void DwinDgus::begin() {
    _state = RX_H1;
    _rxPos = 0;
    _ack = false;
    _lastRxMs = millis();
    while (_serial.available() > 0) {
        _serial.read();
    }
}

/* ================================================================ receive */

bool DwinDgus::feed(uint8_t b) {
    switch (_state) {
    case RX_H1:
        if (b == DWIN_HEADER_1) _state = RX_H2;
        break;

    case RX_H2:
        if (b == DWIN_HEADER_2)      _state = RX_LEN;
        else if (b != DWIN_HEADER_1) _state = RX_H1;   // 0x5A 0x5A ... stays in RX_H2
        break;

    case RX_LEN:
        _rxLen = b;
        _rxPos = 0;
        if (b == 0) {
            _state = RX_H1;
            _framesBad++;
        } else if (b > sizeof(_rxBuf)) {
            _state = RX_SKIP;                          // too large for the buffer, swallow it
        } else {
            _state = RX_BODY;
        }
        break;

    case RX_BODY:
        _rxBuf[_rxPos++] = b;
        if (_rxPos >= _rxLen) {
            _state = RX_H1;
            return parseBody();
        }
        break;

    case RX_SKIP:
        if (++_rxPos >= _rxLen) {
            _state = RX_H1;
            _framesBad++;
        }
        break;
    }
    return false;
}

bool DwinDgus::parseBody() {
    const uint8_t cmd = _rxBuf[0];

    // "OK" acknowledgement of a write: 5A A5 03 82 4F 4B (or 0x80)
    if (_rxLen == 3 && (cmd == DWIN_CMD_WRITE_VAR || cmd == DWIN_CMD_WRITE_REG) &&
        _rxBuf[1] == 0x4F && _rxBuf[2] == 0x4B) {
        _ack = true;
        return false;
    }

    if (cmd == DWIN_CMD_READ_VAR && _rxLen >= 4) {
        const uint8_t words = _rxBuf[3];
        uint8_t dataLen = _rxLen - 4;
        if (dataLen < (uint8_t)(2 * words)) {          // truncated frame
            _framesBad++;
            return false;
        }
        dataLen = 2 * words;
        _last.cmd = cmd;
        _last.addr = ((uint16_t)_rxBuf[1] << 8) | _rxBuf[2];
        _last.count = words;
        _last.dataLen = dataLen;
        memcpy(_last.data, &_rxBuf[4], dataLen);
        _framesRx++;
        return true;
    }

    if (cmd == DWIN_CMD_READ_REG && _rxLen >= 3) {
        const uint8_t bytes = _rxBuf[2];
        uint8_t dataLen = _rxLen - 3;
        if (dataLen < bytes) {
            _framesBad++;
            return false;
        }
        dataLen = bytes;
        _last.cmd = cmd;
        _last.addr = _rxBuf[1];
        _last.count = bytes;
        _last.dataLen = dataLen;
        memcpy(_last.data, &_rxBuf[3], dataLen);
        _framesRx++;
        return true;
    }

    _framesBad++;
    return false;
}

void DwinDgus::dispatch(const DwinFrame& f) {
    if (f.cmd != DWIN_CMD_READ_VAR || _dispatching) return;

    VarCallback cb = _defaultCb;
    void* user = _defaultUser;
    for (uint8_t i = 0; i < DWIN_MAX_HANDLERS; i++) {
        if (_handlers[i].cb && _handlers[i].addr == f.addr) {
            cb = _handlers[i].cb;
            user = _handlers[i].user;
            break;
        }
    }
    if (!cb) return;

    uint16_t words[DWIN_MAX_PAYLOAD / 2];
    const uint8_t n = f.wordCount();
    for (uint8_t i = 0; i < n; i++) words[i] = f.word(i);

    _dispatching = true;
    cb(f.addr, words, n, user);
    _dispatching = false;
}

bool DwinDgus::poll() {
    bool got = false;
    while (_serial.available() > 0) {
        const int c = _serial.read();
        if (c < 0) break;
        _lastRxMs = millis();
        if (feed((uint8_t)c)) {
            dispatch(_last);
            got = true;
        }
    }
    if (_state != RX_H1 && (uint32_t)(millis() - _lastRxMs) > _frameTimeoutMs) {
        _state = RX_H1;                                // half frame, resynchronise
        _framesBad++;
    }
    return got;
}

void DwinDgus::setCallback(VarCallback cb, void* user) {
    _defaultCb = cb;
    _defaultUser = user;
}

bool DwinDgus::attachHandler(uint16_t addr, VarCallback cb, void* user) {
    if (!cb) return false;
    int slot = -1;
    for (uint8_t i = 0; i < DWIN_MAX_HANDLERS; i++) {
        if (_handlers[i].cb && _handlers[i].addr == addr) {
            _handlers[i].cb = cb;
            _handlers[i].user = user;
            return true;
        }
        if (!_handlers[i].cb && slot < 0) slot = i;
    }
    if (slot < 0) return false;
    _handlers[slot].addr = addr;
    _handlers[slot].cb = cb;
    _handlers[slot].user = user;
    return true;
}

bool DwinDgus::detachHandler(uint16_t addr) {
    for (uint8_t i = 0; i < DWIN_MAX_HANDLERS; i++) {
        if (_handlers[i].cb && _handlers[i].addr == addr) {
            _handlers[i].cb = nullptr;
            return true;
        }
    }
    return false;
}

/**
 * Wait for a reply frame (cmd/addr) or, with cmd == 0, for an "OK" acknowledgement.
 * Unrelated frames received meanwhile (touch events) are dispatched normally.
 */
DwinStatus DwinDgus::waitFor(uint8_t cmd, uint16_t addr, DwinFrame* out) {
    const uint32_t start = millis();
    while ((uint32_t)(millis() - start) < _timeoutMs) {
        while (_serial.available() > 0) {
            const int c = _serial.read();
            if (c < 0) break;
            _lastRxMs = millis();
            if (feed((uint8_t)c)) {
                if (cmd != 0 && _last.cmd == cmd && _last.addr == addr) {
                    if (out) *out = _last;
                    return DWIN_OK;
                }
                dispatch(_last);
            }
            if (cmd == 0 && _ack) return DWIN_OK;
        }
        if (_state != RX_H1 && (uint32_t)(millis() - _lastRxMs) > _frameTimeoutMs) {
            _state = RX_H1;
            _framesBad++;
        }
        yield();
    }
    return cmd == 0 ? DWIN_NO_ACK : DWIN_TIMEOUT;
}

/* ================================================================== send */

DwinStatus DwinDgus::sendFrame(uint8_t cmd, const uint8_t* head, uint8_t headLen,
                               const uint8_t* data, uint8_t dataLen, uint8_t padLen,
                               uint8_t padByte) {
    const uint16_t body = 1u + headLen + dataLen + padLen;
    if (body > DWIN_MAX_FRAME_BODY) return DWIN_TOO_LARGE;

    while (_writeGapMs && (uint32_t)(millis() - _lastTxMs) < _writeGapMs) {
        delay(1);
    }

    const bool wantAck = _ackMode && (cmd == DWIN_CMD_WRITE_REG || cmd == DWIN_CMD_WRITE_VAR);
    if (wantAck) _ack = false;

    uint8_t prefix[4 + 3] = {DWIN_HEADER_1, DWIN_HEADER_2, (uint8_t)body, cmd};
    uint8_t n = 4;
    for (uint8_t i = 0; i < headLen && n < sizeof(prefix); i++) prefix[n++] = head[i];
    _serial.write(prefix, n);
    if (data && dataLen) _serial.write(data, dataLen);
    if (padLen) {
        uint8_t pad[16];
        memset(pad, padByte, sizeof(pad));
        uint8_t left = padLen;
        while (left) {
            const uint8_t chunk = left > sizeof(pad) ? sizeof(pad) : left;
            _serial.write(pad, chunk);
            left -= chunk;
        }
    }
    _lastTxMs = millis();
    _framesTx++;

    return wantAck ? waitFor(0, 0, nullptr) : DWIN_OK;
}

DwinStatus DwinDgus::writeVar(uint16_t vp, const uint8_t* data, uint8_t len) {
    const uint8_t head[2] = {(uint8_t)(vp >> 8), (uint8_t)(vp & 0xFF)};
    return sendFrame(DWIN_CMD_WRITE_VAR, head, 2, data, len, 0, 0);
}

void DwinDgus::sendData(const uint8_t* data, size_t len) {
    _serial.write(data, len);
    _lastTxMs = millis();
    _framesTx++;
}

size_t DwinDgus::readData(uint8_t* buffer, size_t maxLen) {
    size_t count = 0;
    const uint32_t start = millis();
    while (_serial.available() > 0 && count < maxLen && (uint32_t)(millis() - start) < 100) {
        buffer[count++] = (uint8_t)_serial.read();
    }
    return count;
}

/* ========================================================= variable writes */

DwinStatus DwinDgus::writeWord(uint16_t vp, uint16_t value) {
    const uint8_t d[2] = {(uint8_t)(value >> 8), (uint8_t)(value & 0xFF)};
    return writeVar(vp, d, 2);
}

DwinStatus DwinDgus::writeDWord(uint16_t vp, uint32_t value) {
    const uint8_t d[4] = {(uint8_t)(value >> 24), (uint8_t)(value >> 16), (uint8_t)(value >> 8),
                          (uint8_t)(value & 0xFF)};
    return writeVar(vp, d, 4);
}

DwinStatus DwinDgus::writeWords(uint16_t vp, const uint16_t* words, uint8_t count) {
    if (!words || count == 0) return DWIN_BAD_ARG;
    uint8_t buf[kChunkWords * 2];
    uint8_t done = 0;
    while (done < count) {
        const uint8_t n = (count - done) > kChunkWords ? kChunkWords : (count - done);
        for (uint8_t i = 0; i < n; i++) {
            buf[2 * i] = (uint8_t)(words[done + i] >> 8);
            buf[2 * i + 1] = (uint8_t)(words[done + i] & 0xFF);
        }
        const DwinStatus st = writeVar(vp + done, buf, 2 * n);
        if (st != DWIN_OK) return st;
        done += n;
    }
    return DWIN_OK;
}

DwinStatus DwinDgus::writeBytes(uint16_t vp, const uint8_t* data, uint8_t len) {
    if (!data || len == 0) return DWIN_BAD_ARG;
    if (len > kMaxVarData) return DWIN_TOO_LARGE;
    return writeVar(vp, data, len);
}

DwinStatus DwinDgus::writeFixed(uint16_t vp, float value, uint8_t decimals, bool wide) {
    float scaled = value;
    for (uint8_t i = 0; i < decimals; i++) scaled *= 10.0f;
    scaled += (scaled < 0) ? -0.5f : 0.5f;
    if (wide) {
        if (scaled > 2147483520.0f) scaled = 2147483520.0f;
        if (scaled < -2147483648.0f) scaled = -2147483648.0f;
        return writeInt32(vp, (int32_t)scaled);
    }
    if (scaled > 32767.0f) scaled = 32767.0f;
    if (scaled < -32768.0f) scaled = -32768.0f;
    return writeInt16(vp, (int16_t)scaled);
}

DwinStatus DwinDgus::fillWords(uint16_t vp, uint16_t value, uint16_t count) {
    if (count == 0) return DWIN_BAD_ARG;
    uint8_t buf[kChunkWords * 2];
    for (uint8_t i = 0; i < kChunkWords; i++) {
        buf[2 * i] = (uint8_t)(value >> 8);
        buf[2 * i + 1] = (uint8_t)(value & 0xFF);
    }
    uint16_t done = 0;
    while (done < count) {
        const uint16_t left = count - done;
        const uint8_t n = left > kChunkWords ? kChunkWords : (uint8_t)left;
        const DwinStatus st = writeVar(vp + done, buf, 2 * n);
        if (st != DWIN_OK) return st;
        done += n;
    }
    return DWIN_OK;
}

/* ================================================================== text */

DwinStatus DwinDgus::writeText(uint16_t vp, const char* text, uint8_t fieldBytes, DwinTextEnd end) {
    if (!text) return DWIN_BAD_ARG;
    size_t len = strlen(text);
    uint8_t pad = 0;
    uint8_t padByte = 0x00;

    if (fieldBytes > 0) {
        if (len > fieldBytes) len = fieldBytes;
        pad = fieldBytes - (uint8_t)len;
        if ((fieldBytes & 1) && pad < 255) pad++;      // keep the write word aligned
    } else if (end == DWIN_TEXT_FFFF) {
        pad = 2;
        padByte = 0xFF;
    }
    if (len > kMaxVarData) return DWIN_TOO_LARGE;
    if (len == 0 && pad == 0) return DWIN_BAD_ARG;

    const uint8_t head[2] = {(uint8_t)(vp >> 8), (uint8_t)(vp & 0xFF)};
    return sendFrame(DWIN_CMD_WRITE_VAR, head, 2, (const uint8_t*)text, (uint8_t)len, pad, padByte);
}

DwinStatus DwinDgus::writeTextf(uint16_t vp, uint8_t fieldBytes, const char* fmt, ...) {
    if (!fmt) return DWIN_BAD_ARG;
    char buf[64];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    return writeText(vp, buf, fieldBytes);
}

DwinStatus DwinDgus::writeTextFloat(uint16_t vp, float value, uint8_t decimals, uint8_t fieldBytes) {
    char out[24];
    if (value != value) {                              // NaN
        strcpy(out, "nan");
        return writeText(vp, out, fieldBytes);
    }
    if (decimals > 6) decimals = 6;
    uint32_t scale = 1;
    for (uint8_t i = 0; i < decimals; i++) scale *= 10;

    const bool neg = value < 0;
    if (neg) value = -value;
    float f = value * (float)scale + 0.5f;
    if (f > 4000000000.0f) f = 4000000000.0f;
    const uint32_t scaled = (uint32_t)f;
    const uint32_t ip = scaled / scale;
    uint32_t fp = scaled % scale;

    char tmp[12];
    uint8_t n = 0, t = 0;
    if (neg && scaled != 0) out[n++] = '-';
    uint32_t v = ip;
    do { tmp[t++] = (char)('0' + (v % 10)); v /= 10; } while (v && t < sizeof(tmp));
    while (t) out[n++] = tmp[--t];
    if (decimals) {
        out[n++] = '.';
        char frac[7];
        for (int8_t i = decimals - 1; i >= 0; i--) { frac[i] = (char)('0' + (fp % 10)); fp /= 10; }
        for (uint8_t i = 0; i < decimals; i++) out[n++] = frac[i];
    }
    out[n] = '\0';
    return writeText(vp, out, fieldBytes);
}

DwinStatus DwinDgus::clearText(uint16_t vp, uint8_t fieldBytes) {
    if (fieldBytes == 0) return DWIN_BAD_ARG;
    return writeText(vp, "", fieldBytes);
}

DwinStatus DwinDgus::writeTextList(uint16_t baseVp, uint16_t strideWords, const char* const* items,
                                   uint8_t count, uint8_t fieldBytes) {
    if (!items || count == 0 || strideWords == 0) return DWIN_BAD_ARG;
    for (uint8_t i = 0; i < count; i++) {
        const DwinStatus st = writeText(baseVp + (uint16_t)i * strideWords, items[i] ? items[i] : "",
                                        fieldBytes);
        if (st != DWIN_OK) return st;
    }
    return DWIN_OK;
}

/* ========================================================== variable reads */

DwinStatus DwinDgus::readWords(uint16_t vp, uint16_t* out, uint8_t count) {
    if (!out || count == 0 || count > DWIN_MAX_PAYLOAD / 2 || count > 0x7D) return DWIN_BAD_ARG;
    const uint8_t head[3] = {(uint8_t)(vp >> 8), (uint8_t)(vp & 0xFF), count};
    DwinStatus st = sendFrame(DWIN_CMD_READ_VAR, head, 3, nullptr, 0, 0, 0);
    if (st != DWIN_OK) return st;
    DwinFrame f;
    st = waitFor(DWIN_CMD_READ_VAR, vp, &f);
    if (st != DWIN_OK) return st;
    if (f.wordCount() < count) return DWIN_TIMEOUT;
    for (uint8_t i = 0; i < count; i++) out[i] = f.word(i);
    return DWIN_OK;
}

DwinStatus DwinDgus::readInt16(uint16_t vp, int16_t& out) {
    uint16_t w = 0;
    const DwinStatus st = readWords(vp, &w, 1);
    if (st == DWIN_OK) out = (int16_t)w;
    return st;
}

DwinStatus DwinDgus::readDWord(uint16_t vp, uint32_t& out) {
    uint16_t w[2] = {0, 0};
    const DwinStatus st = readWords(vp, w, 2);
    if (st == DWIN_OK) out = ((uint32_t)w[0] << 16) | w[1];
    return st;
}

DwinStatus DwinDgus::readText(uint16_t vp, char* buf, uint8_t bufSize) {
    if (!buf || bufSize < 2) return DWIN_BAD_ARG;
    uint8_t words = (bufSize - 1 + 1) / 2;
    if (words > DWIN_MAX_PAYLOAD / 2) words = DWIN_MAX_PAYLOAD / 2;
    if (words > 0x7D) words = 0x7D;
    uint16_t w[DWIN_MAX_PAYLOAD / 2];
    const DwinStatus st = readWords(vp, w, words);
    if (st != DWIN_OK) return st;
    uint8_t n = 0;
    for (uint8_t i = 0; i < words && n < bufSize - 1; i++) {
        const uint8_t hi = (uint8_t)(w[i] >> 8), lo = (uint8_t)(w[i] & 0xFF);
        if (hi == 0x00 || hi == 0xFF) break;
        buf[n++] = (char)hi;
        if (n >= bufSize - 1 || lo == 0x00 || lo == 0xFF) break;
        buf[n++] = (char)lo;
    }
    buf[n] = '\0';
    return DWIN_OK;
}

uint16_t DwinDgus::getRegister(uint16_t address) {
    uint16_t v = 0;
    return readWord(address, v) == DWIN_OK ? v : 0;
}

/* ============================================================== registers */

DwinStatus DwinDgus::writeRegister(uint8_t reg, const uint8_t* data, uint8_t len) {
    if (!data || len == 0) return DWIN_BAD_ARG;
    return sendFrame(DWIN_CMD_WRITE_REG, &reg, 1, data, len, 0, 0);
}

DwinStatus DwinDgus::readRegister(uint8_t reg, uint8_t* out, uint8_t len) {
    if (!out || len == 0 || len > DWIN_MAX_PAYLOAD) return DWIN_BAD_ARG;
    const uint8_t head[2] = {reg, len};
    DwinStatus st = sendFrame(DWIN_CMD_READ_REG, head, 2, nullptr, 0, 0, 0);
    if (st != DWIN_OK) return st;
    DwinFrame f;
    st = waitFor(DWIN_CMD_READ_REG, reg, &f);
    if (st != DWIN_OK) return st;
    if (f.dataLen < len) return DWIN_TIMEOUT;
    memcpy(out, f.data, len);
    return DWIN_OK;
}

/* ============================================================ system calls */

DwinStatus DwinDgus::setPage(uint16_t page) {
    return writeDWord(DWIN_VP_PAGE_SET, DWIN_PAGE_MAGIC | page);
}

DwinStatus DwinDgus::getPage(uint16_t& page) {
    uint8_t b[2];
    const DwinStatus st = readRegister(DWIN_REG_PAGE, b, 2);
    if (st == DWIN_OK) page = ((uint16_t)b[0] << 8) | b[1];
    return st;
}

DwinStatus DwinDgus::setBacklight(uint8_t onPercent, uint8_t standbyPercent, uint16_t standbySeconds) {
    if (onPercent > 100) onPercent = 100;
    if (standbyPercent > 100) standbyPercent = 100;
    if (standbySeconds > 655) standbySeconds = 655;
    const uint16_t t = standbySeconds * 100;           // unit: 10 ms
    const uint8_t d[4] = {onPercent, standbyPercent, (uint8_t)(t >> 8), (uint8_t)(t & 0xFF)};
    return writeVar(DWIN_VP_LED_CONFIG, d, 4);
}

DwinStatus DwinDgus::setBrightness(uint8_t percent) {
    if (percent > 100) percent = 100;
    _brightness = percent;
    return setBacklight(percent, percent, 30);
}

DwinStatus DwinDgus::getBrightness(uint8_t& percent) {
    uint16_t w = 0;
    const DwinStatus st = readWord(DWIN_VP_BRIGHTNESS, w);
    if (st == DWIN_OK) percent = (uint8_t)(w & 0xFF);
    return st;
}

DwinStatus DwinDgus::sleep() { return setBacklight(0, 0, 30); }

DwinStatus DwinDgus::wake() { return setBacklight(_brightness, _brightness, 30); }

DwinStatus DwinDgus::playSound(uint8_t startId, uint8_t trackCount, uint8_t volume) {
    const uint32_t v = ((uint32_t)startId << 24) | ((uint32_t)trackCount << 16) |
                       ((uint32_t)volume << 8) | 0xA0u;
    return writeDWord(DWIN_VP_SOUND, v);
}

DwinStatus DwinDgus::setVolume(uint8_t volume) {
    return writeWord(DWIN_VP_VOLUME, (uint16_t)((uint16_t)volume << 8));
}

DwinStatus DwinDgus::reset(bool hard) {
    return writeDWord(DWIN_VP_RESET, hard ? DWIN_RESET_HARD : DWIN_RESET_SOFT);
}

bool DwinDgus::ping() {
    uint16_t w = 0;
    return readWord(DWIN_VP_BRIGHTNESS, w) == DWIN_OK;
}
