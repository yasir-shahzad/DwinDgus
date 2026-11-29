// Write a value to a display variable and read it back.
// Variable pointer 0x1000 can be any numeric variable of your DGUS project.
#include <DwinDgus.h>

DwinDgus lcd(Serial1);          // Mega / Leonardo / STM32. Use Serial2 on ESP32.

static const uint16_t VP_VALUE = 0x1000;

void setup() {
  Serial.begin(115200);
  Serial1.begin(115200);
  lcd.begin();

  lcd.writeWord(VP_VALUE, 1234);

  uint16_t value = 0;
  const DwinStatus st = lcd.readWord(VP_VALUE, value);   // waits up to 100 ms (setTimeout)
  if (st == DWIN_OK) {
    Serial.print(F("VP 0x1000 = "));
    Serial.println(value);
  } else {
    Serial.println(F("read failed - no reply from the display"));
  }
}

void loop() {
}
