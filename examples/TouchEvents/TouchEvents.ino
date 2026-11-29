/*
 * DwinDgus - Example 2: Touch events
 *
 * The display reports touches by itself: a touch control with "return key code"
 * (or a data input / slider / keypad) sends a frame holding the new value of its
 * variable pointer (VP).  The library parses those frames and calls the function
 * you attached to that VP - the same idea as the address table in the CR-10S Pro
 * firmware, without a big switch statement.
 *
 * This sketch:
 *   - toggles the board LED when the button on VP 0x1100 is pressed (value 1) and
 *     shows the LED state on an icon variable (VP 0x1102: 0 = off, 1 = on)
 *   - uses a slider on VP 0x1110 (0-100) to change the backlight
 *   - prints the number typed on a keypad (data input, VP 0x1120)
 *   - prints any other VP to the serial monitor through the default callback
 *
 * Call lcd.poll() every loop(); it never blocks.
 *
 * Wiring: see example 1.
 */

#include <DwinDgus.h>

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

#ifndef LED_BUILTIN
  #define LED_BUILTIN 2
#endif

DwinDgus lcd(DWIN_PORT);

static const uint16_t VP_BUTTON_LED = 0x1100;   // touch button, returns 1
static const uint16_t VP_LED_ICON   = 0x1102;   // icon variable, 0 = off, 1 = on
static const uint16_t VP_SLIDER     = 0x1110;   // slider 0-100
static const uint16_t VP_KEYPAD     = 0x1120;   // numeric data input

struct LedState {
  bool on;
};
LedState led = {false};

// Called when the LED button is pressed.  'user' is the pointer given to attachHandler().
void onLedButton(uint16_t addr, const uint16_t* words, uint8_t count, void* user) {
  (void)addr;
  if (count == 0 || words[0] != 1) return;      // ignore other key codes
  LedState* s = static_cast<LedState*>(user);
  s->on = !s->on;
  digitalWrite(LED_BUILTIN, s->on ? HIGH : LOW);
  lcd.writeWord(VP_LED_ICON, s->on ? 1 : 0);    // writing from a handler is fine
  Serial.print(F("LED "));
  Serial.println(s->on ? F("on") : F("off"));
}

void onSlider(uint16_t addr, const uint16_t* words, uint8_t count, void* user) {
  (void)addr; (void)user;
  if (count == 0) return;
  const uint8_t percent = words[0] > 100 ? 100 : (uint8_t)words[0];
  lcd.setBrightness(percent);
  Serial.print(F("backlight "));
  Serial.print(percent);
  Serial.println(F(" %"));
}

void onKeypad(uint16_t addr, const uint16_t* words, uint8_t count, void* user) {
  (void)addr; (void)user;
  if (count == 0) return;
  Serial.print(F("keypad value: "));
  Serial.println((int16_t)words[0]);            // negative numbers arrive as two's complement
}

// Everything without its own handler ends up here.
void onAnything(uint16_t addr, const uint16_t* words, uint8_t count, void* user) {
  (void)user;
  Serial.print(F("VP 0x"));
  Serial.print(addr, HEX);
  Serial.print(F(" ="));
  for (uint8_t i = 0; i < count; i++) {
    Serial.print(' ');
    Serial.print(words[i]);
  }
  Serial.println();
}

void setup() {
  Serial.begin(115200);
  pinMode(LED_BUILTIN, OUTPUT);

  dwinPortBegin();
  lcd.begin();

  lcd.attachHandler(VP_BUTTON_LED, onLedButton, &led);
  lcd.attachHandler(VP_SLIDER, onSlider);
  lcd.attachHandler(VP_KEYPAD, onKeypad);
  lcd.setCallback(onAnything);

  lcd.writeWord(VP_LED_ICON, 0);
  Serial.println(F("Touch the display..."));
}

void loop() {
  lcd.poll();            // parse incoming frames and run the handlers

  // ... your own non-blocking code goes here ...
}
