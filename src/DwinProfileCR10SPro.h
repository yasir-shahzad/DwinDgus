/**
 * @file DwinProfileCR10SPro.h
 * @brief Variable pointer map of the Creality CR-10S Pro V2 DGUS display project.
 *
 * Taken from the printer firmware (Marlin 1.1.6, LCD_RTS.h / LCD_RTS.cpp).  It is
 * an optional profile: it only fits displays loaded with that DGUS project, but it
 * is a complete, working example of how a real product organises its variables
 * (icon variables, numeric fields, text fields, touch return addresses).
 *
 * Usage:
 *     #include <DwinProfileCR10SPro.h>
 *     lcd.writeInt16(cr10spro::NOZZLE_TEMP, 205);
 *
 * Fixed-point notes (from the firmware):
 *   - temperatures are sent as whole degrees,
 *   - Z offset (0x1026) is sent as value * 100,
 *   - auto-level mesh points (0x1100 + 2 * n) as value * 1000,
 *   - names (file, version, size) are text fields.
 */

#ifndef DWIN_PROFILE_CR10S_PRO_H
#define DWIN_PROFILE_CR10S_PRO_H

#include <stdint.h>

namespace cr10spro {

/* ---- text field geometry ------------------------------------------------- */
static const uint8_t  FILE_NAME_BYTES = 18;     ///< TEXTBYTELEN: characters per file name field
static const uint8_t  MAX_FILES       = 20;     ///< MaxFileNumber: file list rows
static const uint16_t FILE_STRIDE     = 10;     ///< words between two file name fields

/* ---- status / print control --------------------------------------------- */
static const uint16_t START_ICON        = 0x1000; ///< boot progress bar (0-100, then +1 for 101-200)
static const uint16_t FEEDRATE          = 0x1006; ///< feed rate percentage
static const uint16_t STOP_PRINT        = 0x1008; ///< touch: stop print
static const uint16_t PAUSE_PRINT       = 0x100A; ///< touch: pause print
static const uint16_t RESUME_PRINT      = 0x100C; ///< touch: resume print
static const uint16_t PRINT_PROGRESS    = 0x100E; ///< progress bar icon (+1 second half)
static const uint16_t TIME_HOURS        = 0x1010;
static const uint16_t TIME_MINUTES      = 0x1012;
static const uint16_t PRINT_STATUS_ICON = 0x1014; ///< status icon (0 ready, 6 card removed, ...)
static const uint16_t PERCENTAGE        = 0x1016;
static const uint16_t FAN_KEY_ICON      = 0x101E;
static const uint16_t HEAT_PERCENT_ICON = 0x1024;
static const uint16_t Z_OFFSET          = 0x1026; ///< value * 100

/* ---- temperatures ---------------------------------------------------------- */
static const uint16_t NOZZLE_BED_SET    = 0x1032;
static const uint16_t NOZZLE_TARGET     = 0x1034; ///< NozzlePreheat
static const uint16_t NOZZLE_TEMP       = 0x1036; ///< current nozzle temperature
static const uint16_t BED_TARGET        = 0x103A; ///< BedPreheat
static const uint16_t BED_TEMP          = 0x103C; ///< current bed temperature

/* ---- motion / leveling ------------------------------------------------------ */
static const uint16_t AUTO_ZERO_ICON    = 0x1042;
static const uint16_t AUTO_LEVEL_MODE   = 0x1045;
static const uint16_t AUTO_ZERO         = 0x1046; ///< touch: home
static const uint16_t X_AXIS            = 0x1048;
static const uint16_t Y_AXIS            = 0x104A;
static const uint16_t Z_AXIS            = 0x104C;
static const uint16_t AUTO_LEVEL_VALUES = 0x1100; ///< 2 words per mesh point

/* ---- filament -------------------------------------------------------------- */
static const uint16_t FILAMENT_UNIT_1   = 0x1054;
static const uint16_t FILAMENT_EXCHANGE = 0x1056;
static const uint16_t FILAMENT_UNIT_2   = 0x1058;

/* ---- information page -------------------------------------------------------- */
static const uint16_t MACHINE_VERSION   = 0x1060; ///< text, 20 words
static const uint16_t SOFTWARE_VERSION  = 0x106A; ///< text
static const uint16_t PRINTER_SIZE      = 0x1074; ///< text, "300 X 300 X 400"
static const uint16_t CORP_WEBSITE      = 0x107E; ///< text
static const uint16_t VOLUME_ICON       = 0x108A;
static const uint16_t SOUND_ICON        = 0x108C;
static const uint16_t AUTOLEVEL_ICON    = 0x108D;
static const uint16_t FILAMENT_ICON     = 0x108E;

/* ---- SD card file list --------------------------------------------------------- */
static const uint16_t FILE_ICON         = 0x1200; ///< + n : row icon (1 file, 10 empty)
static const uint16_t FILE_ICON_2       = 0x1220;
static const uint16_t PRINT_FILE_NAME   = 0x2000; ///< name of the file being printed
static const uint16_t SD_FILE_LIST      = 0x200A; ///< + n * FILE_STRIDE : rows (touch returns this address)
static const uint16_t FILE_NAME_PLAY    = 0x20D2;
static const uint16_t FILE_NAME_CHOSEN  = 0x20D3;
static const uint16_t CHOOSE_FILE_NAME  = 0x20D4;
static const uint16_t FILE_COUNT        = 0x20DE;
static const uint16_t FILE_NATURE       = 0x6003;

/* ---- pages (picture ids) --------------------------------------------------------
 * The display holds an English and a Chinese copy of each screen; the firmware
 * selects the copy by a language flag.
 */
static const uint16_t PAGE_MAIN_EN      = 1;
static const uint16_t PAGE_MAIN_CN      = 45;
static const uint16_t PAGE_FILES_EN     = 2;
static const uint16_t PAGE_FILES_CN     = 46;
static const uint16_t PAGE_NO_FILAMENT_EN = 86;
static const uint16_t PAGE_NO_FILAMENT_CN = 87;

/** Offset between the English and Chinese status icons. */
static const uint8_t  CN_ICON_OFFSET    = 12;     ///< CEIconGrap

/** Status icon indices used with PRINT_STATUS_ICON (English set). */
enum PrintStatusIcon : uint8_t {
    STATUS_READY = 0,
    STATUS_PRINTING = 1,
    STATUS_CARD_REMOVED = 6
};

/** Touch return addresses the firmware listens to (Addrbuf table). */
static const uint16_t TOUCH_ADDRESSES[] = {
    0x1002, 0x1004, 0x1006, 0x1008, 0x100A, 0x100C, 0x1026, 0x1030, 0x1032, 0x1034, 0x103A,
    0x103E, 0x1040, 0x1044, 0x1046, 0x1048, 0x104A, 0x104C, 0x1054, 0x1056, 0x1058, 0x105C,
    0x105E, 0x105F, 0x1088
};

} // namespace cr10spro

#endif // DWIN_PROFILE_CR10S_PRO_H
