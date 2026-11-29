// Minimal sketch: start the display link, restart the display and check that it answers.
// Wiring and port selection: see the Hello_World example.
#include <DwinDgus.h>

DwinDgus lcd(Serial1);          // Mega / Leonardo / STM32. Use Serial2 on ESP32.

void setup() {
  Serial.begin(115200);
  Serial1.begin(115200);
  lcd.begin();

  lcd.reset();                  // restart the display
  delay(1500);                  // give it time to boot

  Serial.println(lcd.ping() ? F("display ready") : F("display not answering"));
}

void loop() {
}
