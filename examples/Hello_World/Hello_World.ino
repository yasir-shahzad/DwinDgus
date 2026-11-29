/*
 * -----------------------------------------------------------------------------------------
 * DWIN Hello World Sketch (Professional API) | Author: Yasir Shahzad (yasirshahzad918@gmail.com)
 * -----------------------------------------------------------------------------------------
 * This example demonstrates initializing the DWIN DGUS display using the modern DwinDgus library.
 * It resets the display and shows a welcome message on page 1.
 *
 * Wiring:
 * DWIN RX <-> Arduino TX (e.g., pin 1 for Serial1)
 * DWIN TX <-> Arduino RX (e.g., pin 0 for Serial1)
 * 5V and GND as usual
 *
 * For ESP32, use Serial1 or Serial2 as needed.
 * -----------------------------------------------------------------------------------------
 */

#include <Arduino.h>
#include <DwinDgus.h>

// Use Serial1 for hardware serial (adjust as needed for your board)
DwinDgus lcd(Serial1);

void setup() {
    Serial.begin(115200);
    Serial.println("DWIN DGUS ~ Hello World (Professional API)");
    Serial1.begin(115200);
    lcd.begin();
    lcd.reset();
    delay(500);
    lcd.showMessage(1, "Hello, DWIN!");
}

void loop() {
    // Nothing here for Hello World
}