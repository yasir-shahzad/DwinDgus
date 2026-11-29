/**
 * @file DwinDgusDefs.h
 * @brief Protocol constants for DWIN DGUS II / T5L serial displays.
 *
 * Frame format (every frame, both directions):
 *
 *     0x5A 0xA5 | LEN | CMD | payload ...
 *
 * LEN counts every byte after itself (CMD + payload).  Multi-byte values are
 * big-endian.  Commands:
 *
 *     0x80  write register   payload: REG, data...
 *     0x81  read register    payload: REG, byteCount       (reply: REG, byteCount, data...)
 *     0x82  write variable   payload: VP_H, VP_L, data...
 *     0x83  read variable    payload: VP_H, VP_L, wordCnt  (reply: VP_H, VP_L, wordCnt, data...)
 *
 * A touch control that has "return key code" enabled makes the display send an
 * unsolicited 0x83 frame for its variable pointer (VP).
 *
 * Sources for the constants below: a production printer firmware that drives a
 * DGUS display, the libdgus_ii register map and the dWin / DWIN2_Display
 * libraries.  Addresses marked "system" are fixed by the DGUS firmware; every
 * other address depends on your own DGUS project.
 */

#ifndef DWIN_DGUS_DEFS_H
#define DWIN_DGUS_DEFS_H

#include <stdint.h>

#define DWIN_DGUS_VERSION "1.0.0"

/* ---- Build-time tunables (override with -D or define before including) ---- */

/** Largest data payload (bytes) stored for a received frame. */
#ifndef DWIN_MAX_PAYLOAD
#define DWIN_MAX_PAYLOAD 64
#endif

/** Number of per-address handlers that can be attached with attachHandler(). */
#ifndef DWIN_MAX_HANDLERS
#define DWIN_MAX_HANDLERS 8
#endif

/* ---- Framing ---------------------------------------------------------------- */

static const uint8_t DWIN_HEADER_1 = 0x5A;
static const uint8_t DWIN_HEADER_2 = 0xA5;

static const uint8_t DWIN_CMD_WRITE_REG = 0x80;
static const uint8_t DWIN_CMD_READ_REG  = 0x81;
static const uint8_t DWIN_CMD_WRITE_VAR = 0x82;
static const uint8_t DWIN_CMD_READ_VAR  = 0x83;

/** A frame never carries more than 255 bytes after the LEN byte. */
static const uint8_t DWIN_MAX_FRAME_BODY = 255;

/* ---- System registers (command 0x80 / 0x81) -------------------------------- */

static const uint8_t DWIN_REG_PAGE = 0x14;      ///< current page id (read, 2 bytes)

/* ---- System variables (command 0x82 / 0x83) --------------------------------- */

static const uint16_t DWIN_VP_RESET      = 0x0004;   ///< write DWIN_RESET_SOFT / HARD
static const uint16_t DWIN_VP_BRIGHTNESS = 0x0031;   ///< current backlight (read)
static const uint16_t DWIN_VP_LED_CONFIG = 0x0082;   ///< on %, standby %, standby time
static const uint16_t DWIN_VP_PAGE_SET   = 0x0084;   ///< write 0x5A01 : page
static const uint16_t DWIN_VP_SOUND      = 0x00A0;   ///< music play trigger
static const uint16_t DWIN_VP_VOLUME     = 0x00A1;   ///< volume in the high byte

static const uint32_t DWIN_PAGE_MAGIC  = 0x5A010000UL;
static const uint32_t DWIN_RESET_SOFT  = 0x55AA5AA5UL;
static const uint32_t DWIN_RESET_HARD  = 0x55AA5A5AUL;  ///< also resets on-board peripherals

/* ---- RGB565 colours (the display's native colour format) ------------------- */

#define DWIN_RGB565(r, g, b) \
    ((uint16_t)((((r) & 0xF8) << 8) | (((g) & 0xFC) << 3) | (((b) & 0xF8) >> 3)))

static const uint16_t DWIN_COLOR_BLACK  = 0x0000;
static const uint16_t DWIN_COLOR_WHITE  = 0xFFFF;
static const uint16_t DWIN_COLOR_RED    = 0xF800;
static const uint16_t DWIN_COLOR_GREEN  = 0x0740;
static const uint16_t DWIN_COLOR_BLUE   = 0x001F;
static const uint16_t DWIN_COLOR_YELLOW = 0xFFE0;
static const uint16_t DWIN_COLOR_GRAY   = 0xAD55;

/* ---- Results ----------------------------------------------------------------- */

enum DwinStatus : uint8_t {
    DWIN_OK = 0,        ///< success
    DWIN_TIMEOUT,       ///< no (matching) reply within the timeout
    DWIN_BAD_ARG,       ///< invalid argument (null pointer, count 0 or too large)
    DWIN_TOO_LARGE,     ///< data does not fit in one frame / receive buffer
    DWIN_NO_ACK         ///< ack mode on, display did not answer "OK"
};

/** Text terminator style used by writeText(). */
enum DwinTextEnd : uint8_t {
    DWIN_TEXT_RAW = 0,  ///< send exactly the characters, nothing else
    DWIN_TEXT_FFFF = 1  ///< append 0xFFFF (DGUS text end marker)
};

#endif // DWIN_DGUS_DEFS_H
