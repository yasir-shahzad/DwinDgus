/*
 * DwinDgus - Example 3: 3D printer dashboard (simulated)
 *
 * A compact version of what the CR-10S Pro V2 firmware does with its DGUS
 * display: temperatures, print progress and time, an SD card file list, status
 * icons, touch handling for stop / pause / resume, target temperatures and file
 * selection.  The printer itself is simulated so the sketch runs on any board.
 *
 * The variable pointers come from the profile header DwinProfileCR10SPro.h, so
 * the sketch works on a display loaded with that DGUS project.  For your own
 * display keep the structure and replace the addresses.
 *
 * Patterns shown here that are worth copying:
 *   - one handler per touch address (attachHandler) instead of a giant switch
 *   - values are only sent when they change (saves serial bandwidth)
 *   - a text field is cleared by writing it with its full field size
 *   - file names are centred in the field with leading spaces (like Marlin does)
 *   - fixed-point values (Z offset * 100)
 *
 * Wiring: see example 1.
 */

#include <DwinDgus.h>
#include <DwinProfileCR10SPro.h>

#if defined(ESP32)
  #define DWIN_PORT Serial2
  static void dwinPortBegin() { Serial2.begin(115200, SERIAL_8N1, 16, 17); }
#elif defined(ARDUINO_ARCH_AVR) && !defined(HAVE_HWSERIAL1)
  #include <SoftwareSerial.h>
  SoftwareSerial dwinSerial(10, 11);
  #define DWIN_PORT dwinSerial
  static void dwinPortBegin() { dwinSerial.begin(57600); }
#else
  #define DWIN_PORT Serial1
  static void dwinPortBegin() { Serial1.begin(115200); }
#endif

using namespace cr10spro;

DwinDgus lcd(DWIN_PORT);

// ---- simulated printer ------------------------------------------------------------
enum JobState : uint8_t { IDLE, PRINTING, PAUSED };

struct Printer {
  int16_t  nozzle = 24, nozzleTarget = 0;
  int16_t  bed = 23,    bedTarget = 0;
  JobState state = IDLE;
  uint8_t  percent = 0;
  uint32_t printSeconds = 0;
  int8_t   selectedFile = -1;
} printer;

// A few "files" as if they were read from an SD card.
static const char* const kFiles[] = {"Benchy.gcode", "Calibration_cube.gcode", "Phone_stand.gcode",
                                     "Vase_mode_test.gcode"};
static const uint8_t kFileCount = sizeof(kFiles) / sizeof(kFiles[0]);

// Touch key code the DGUS project returns for the print control buttons.
static const uint16_t KEY_PRESSED = 0xF0;

// ---- helpers ------------------------------------------------------------------------

// Centre a name in the 18 character field with leading spaces.
void showCentered(uint16_t vp, const char* name) {
  char buf[FILE_NAME_BYTES + 1];
  const uint8_t len = strlen(name) > FILE_NAME_BYTES ? FILE_NAME_BYTES : strlen(name);
  const uint8_t lead = (FILE_NAME_BYTES - len) / 2;
  memset(buf, ' ', lead);
  memcpy(buf + lead, name, len);
  buf[lead + len] = '\0';
  lcd.writeText(vp, buf, FILE_NAME_BYTES);
}

void showStatus(PrintStatusIcon icon) { lcd.writeWord(PRINT_STATUS_ICON, icon); }

void showFileList() {
  for (uint8_t i = 0; i < MAX_FILES; i++) {
    if (i < kFileCount) {
      lcd.writeText(SD_FILE_LIST + i * FILE_STRIDE, kFiles[i], FILE_STRIDE * 2);   // 10 words = 20 bytes
      lcd.writeWord(FILE_ICON + 1 + i, 1);       // file icon
    } else {
      lcd.clearText(SD_FILE_LIST + i * FILE_STRIDE, FILE_STRIDE * 2);
      lcd.writeWord(FILE_ICON + 1 + i, 10);      // empty row
    }
  }
  lcd.writeWord(FILE_COUNT, kFileCount);
}

// ---- touch handlers -------------------------------------------------------------------

void onFileChosen(uint16_t, const uint16_t* w, uint8_t n, void*) {
  if (n == 0 || w[0] == 0 || w[0] > kFileCount) return;        // rows are 1-based
  printer.selectedFile = w[0] - 1;
  lcd.clearText(CHOOSE_FILE_NAME, FILE_NAME_BYTES);
  showCentered(CHOOSE_FILE_NAME, kFiles[printer.selectedFile]);
  // In the real firmware a separate "start" button begins the job; here selecting starts it.
  showCentered(PRINT_FILE_NAME, kFiles[printer.selectedFile]);
  printer.state = PRINTING;
  printer.percent = 0;
  printer.printSeconds = 0;
  showStatus(STATUS_PRINTING);
  lcd.setPage(PAGE_MAIN_EN);
}

void onStop(uint16_t, const uint16_t* w, uint8_t n, void*) {
  if (n == 0 || w[0] != KEY_PRESSED) return;
  printer.state = IDLE;
  printer.percent = 0;
  printer.printSeconds = 0;
  printer.nozzleTarget = printer.bedTarget = 0;
  lcd.writeWord(PERCENTAGE, 0);
  lcd.writeWord(PRINT_PROGRESS, 0);
  lcd.clearText(PRINT_FILE_NAME, FILE_NAME_BYTES);
  showStatus(STATUS_READY);
  lcd.playSound(1, 1, 0x80);
}

void onPause(uint16_t, const uint16_t* w, uint8_t n, void*) {
  if (n == 0 || w[0] != KEY_PRESSED || printer.state != PRINTING) return;
  printer.state = PAUSED;
}

void onResume(uint16_t, const uint16_t* w, uint8_t n, void*) {
  if (n == 0 || w[0] != KEY_PRESSED || printer.state != PAUSED) return;
  printer.state = PRINTING;
}

void onNozzleTarget(uint16_t, const uint16_t* w, uint8_t n, void*) {
  if (n) printer.nozzleTarget = constrain((int16_t)w[0], 0, 275);
}

void onBedTarget(uint16_t, const uint16_t* w, uint8_t n, void*) {
  if (n) printer.bedTarget = constrain((int16_t)w[0], 0, 100);
}

// 1 = cool nozzle, 2 = cool bed (values used by the CR-10S Pro screens)
void onCooldown(uint16_t, const uint16_t* w, uint8_t n, void*) {
  if (n == 0) return;
  if (w[0] == 1) { printer.nozzleTarget = 0; lcd.writeWord(NOZZLE_TARGET, 0); }
  if (w[0] == 2) { printer.bedTarget = 0;    lcd.writeWord(BED_TARGET, 0); }
}

void onUnknown(uint16_t addr, const uint16_t* w, uint8_t n, void*) {
  Serial.print(F("unhandled touch VP 0x"));
  Serial.print(addr, HEX);
  Serial.print(F(" = "));
  Serial.println(n ? w[0] : 0);
}

// ---- simulation + display refresh ------------------------------------------------------

int16_t approach(int16_t value, int16_t target, int16_t ambient) {
  const int16_t goal = target > 0 ? target : ambient;
  if (value < goal) return (value + 3 > goal) ? goal : value + 3;   // heat up fast
  if (value > goal) return (value - 1 < goal) ? goal : value - 1;   // cool down slowly
  return value;
}

// Send a value only when it changed since the last call.
template <typename T>
void sendIfChanged(uint16_t vp, T value, T& last) {
  if (value != last) {
    last = value;
    lcd.writeInt16(vp, (int16_t)value);
  }
}

void simulateAndRefresh() {
  static int16_t lastNozzle = -1, lastBed = -1, lastPercent = -1, lastHours = -1, lastMinutes = -1;
  static uint32_t lastSecond = 0;

  const uint32_t now = millis();
  if (now - lastSecond < 1000) return;
  lastSecond = now;

  printer.nozzle = approach(printer.nozzle, printer.nozzleTarget, 24);
  printer.bed    = approach(printer.bed,    printer.bedTarget,    23);

  if (printer.state == PRINTING) {
    printer.printSeconds++;
    if (printer.printSeconds % 3 == 0 && printer.percent < 100) printer.percent++;
    if (printer.percent >= 100) {                      // job finished
      printer.state = IDLE;
      showStatus(STATUS_READY);
      lcd.playSound(1, 1, 0x80);
    }
  }

  sendIfChanged<int16_t>(NOZZLE_TEMP, printer.nozzle, lastNozzle);
  sendIfChanged<int16_t>(BED_TEMP, printer.bed, lastBed);
  if (printer.percent != lastPercent) {
    lcd.writeWord(PRINT_PROGRESS, printer.percent);       // progress bar icon variable
  }
  sendIfChanged<int16_t>(PERCENTAGE, printer.percent, lastPercent);
  sendIfChanged<int16_t>(TIME_HOURS, (int16_t)(printer.printSeconds / 3600), lastHours);
  sendIfChanged<int16_t>(TIME_MINUTES, (int16_t)((printer.printSeconds / 60) % 60), lastMinutes);
}

void setup() {
  Serial.begin(115200);
  dwinPortBegin();
  lcd.begin();
  lcd.setCallback(onUnknown);

  lcd.attachHandler(FILE_NAME_CHOSEN, onFileChosen);
  lcd.attachHandler(STOP_PRINT, onStop);
  lcd.attachHandler(PAUSE_PRINT, onPause);
  lcd.attachHandler(RESUME_PRINT, onResume);
  lcd.attachHandler(NOZZLE_TARGET, onNozzleTarget);
  lcd.attachHandler(BED_TARGET, onBedTarget);
  lcd.attachHandler(NOZZLE_BED_SET, onCooldown);

  // ---- same start-up sequence as the printer firmware ----
  lcd.setBrightness(100);
  lcd.writeText(MACHINE_VERSION, "CR-10S Pro V2", 20);
  lcd.writeText(SOFTWARE_VERSION, "Demo 1.0", 20);
  lcd.writeText(PRINTER_SIZE, "300 X 300 X 400", 20);
  lcd.writeFixed(Z_OFFSET, 0.0f, 2);                     // Z offset is sent * 100
  lcd.writeWord(FEEDRATE, 100);
  lcd.writeWord(NOZZLE_TARGET, 0);
  lcd.writeWord(BED_TARGET, 0);
  lcd.writeWord(PERCENTAGE, 0);
  lcd.writeWord(PRINT_PROGRESS, 0);
  showFileList();
  showStatus(STATUS_READY);
  lcd.setVolume(0x80);
  lcd.setPage(PAGE_MAIN_EN);
}

void loop() {
  lcd.poll();                 // touch handling, never blocks
  simulateAndRefresh();       // 1 Hz data refresh
}
