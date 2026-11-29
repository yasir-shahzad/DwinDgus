/*
 * DwinDgus - Example 1: Hello World
 *
 * Shows the basics: check that the display answers, set the backlight, switch
 * page, write text, integers and fixed-point numbers, read the page back and
 * play a sound.  Everything is repeated once per second so you can watch the
 * display update.
 *
 * Wiring (display is 3.3 V / 5 V TTL, check your model):
 *   DWIN RX  <- board TX      DWIN TX -> board RX      GND - GND      5 V - 5 V
 *   Mega / Leonardo / STM32 : Serial1        ESP32 : Serial2 (RX 16, TX 17)
 *   Uno / Nano              : SoftwareSerial on pins 10 (RX) and 11 (TX)
 *
 * Display project (DGUS): this sketch uses these variable pointers (VP).  Add
 * controls with the same addresses in your project, or change the numbers below.
 *   0x2000  text display, 20 characters       0x1000  integer display (16 bit)
 *   0x1010  decimal display, 1 decimal place  0x2020  text display, 16 characters
 */

#include <DwinDgus.h>

// ---- choose the serial port that talks to the display --------------------------
#if defined(ESP32)
  #define DWIN_PORT Serial2
  static void dwinPortBegin() { Serial2.begin(115200, SERIAL_8N1, 16, 17); }
#elif defined(ARDUINO_ARCH_AVR) && !defined(HAVE_HWSERIAL1)
  #include <SoftwareSerial.h>
  SoftwareSerial dwinSerial(10, 11);                 // RX, TX
  #define DWIN_PORT dwinSerial
  static void dwinPortBegin() { dwinSerial.begin(57600); }   // 115200 is too fast for SoftwareSerial
#else
  #define DWIN_PORT Serial1
  static void dwinPortBegin() { Serial1.begin(115200); }
#endif

DwinDgus lcd(DWIN_PORT);

// ---- variable pointers of your DGUS project -------------------------------------
static const uint16_t VP_TITLE   = 0x2000;   // text, 20 characters
static const uint16_t VP_COUNTER = 0x1000;   // integer
static const uint16_t VP_TEMP    = 0x1010;   // decimal, 1 decimal place
static const uint16_t VP_CLOCK   = 0x2020;   // text, 16 characters

static const uint16_t PAGE_HOME = 0;
static const uint16_t PAGE_INFO = 1;

uint16_t counter = 0;

void setup() {
  Serial.begin(115200);
  dwinPortBegin();
  lcd.begin();

  if (lcd.ping()) {
    Serial.println(F("Display found"));
  } else {
    Serial.println(F("Display did not answer - check wiring, baud rate and RX/TX"));
  }

  lcd.setBrightness(80);              // percent
  lcd.setPage(PAGE_HOME);
  lcd.writeText(VP_TITLE, "Hello, DWIN!", 20);   // 20 = field size, old text is cleared
  lcd.playSound(1, 1, 0x80);          // optional: needs sounds loaded in the display
}

void loop() {
  counter++;

  lcd.writeInt16(VP_COUNTER, counter);
  lcd.writeFixed(VP_TEMP, 21.5f + (counter % 10) * 0.1f, 1);     // 21.5 -> 215
  lcd.writeTextf(VP_CLOCK, 16, "%02u:%02u:%02u", (unsigned)(counter / 3600),
                 (unsigned)((counter / 60) % 60), (unsigned)(counter % 60));

  if (counter % 10 == 0) {            // flip between two pages every 10 seconds
    uint16_t page = 0;
    if (lcd.getPage(page) == DWIN_OK) {
      Serial.print(F("current page: "));
      Serial.println(page);
      lcd.setPage(page == PAGE_HOME ? PAGE_INFO : PAGE_HOME);
    }
  }

  delay(1000);
}
