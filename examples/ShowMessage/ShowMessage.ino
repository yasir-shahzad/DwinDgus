// Show a text message in a text display of your DGUS project.
// Variable pointer 0x2000 must be a text display control, 20 characters wide.
#include <DwinDgus.h>

DwinDgus lcd(Serial1);          // Mega / Leonardo / STM32. Use Serial2 on ESP32.

static const uint16_t VP_MESSAGE = 0x2000;

void setup() {
  Serial1.begin(115200);
  lcd.begin();

  lcd.setPage(1);                                   // page that holds the text display
  lcd.writeText(VP_MESSAGE, "Hello, DWIN!", 20);    // 20 = field size, clears older text
}

void loop() {
}
