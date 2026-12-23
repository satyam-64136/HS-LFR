#include <Wire.h>
#include <SSD1306Ascii.h>
#include <SSD1306AsciiWire.h>

SSD1306AsciiWire oled;

const uint8_t OLED_ADDRESS = 0x3C;
const uint8_t TOP_BUTTON = A7;      // 10k to 5V, button to GND
const uint8_t SELECT_BUTTON = 4;    // button to GND
const uint8_t BOTTOM_BUTTON = 2;    // button to GND

const __FlashStringHelper* names[3] = {F("TOP    "), F("SELECT "), F("BOTTOM ")};
uint16_t count[3] = {0, 0, 0};
bool wasPressed[3] = {false, false, false};

void setup() {
  Serial.begin(115200);
  pinMode(SELECT_BUTTON, INPUT_PULLUP);
  pinMode(BOTTOM_BUTTON, INPUT_PULLUP);
  delay(1000);

  Wire.begin();
  Wire.setClock(100000);
  Wire.setWireTimeout(25000, true);

  oled.begin(&SH1106_128x64, OLED_ADDRESS);
  oled.setFont(Adafruit5x7);
  oled.clear();
  oled.print(F("3 BUTTON TEST"));
}

void loop() {
  int a7 = analogRead(TOP_BUTTON);
  bool pressed[3] = {
    a7 < 500,
    digitalRead(SELECT_BUTTON) == LOW,
    digitalRead(BOTTOM_BUTTON) == LOW
  };

  for (uint8_t i = 0; i < 3; i++) {
    if (pressed[i] && !wasPressed[i]) {
      count[i]++;
      Serial.print(names[i]);
      Serial.println(F("pressed"));
    }
    wasPressed[i] = pressed[i];

    oled.setCursor(0, 2 + i);
    oled.print(names[i]);
    oled.print(pressed[i] ? F("ON  ") : F("OFF "));
    oled.print(count[i]);
    oled.clearToEOL();
  }

  oled.setCursor(0, 6);
  oled.print(F("A7 VALUE: "));
  oled.print(a7);
  oled.clearToEOL();

  delay(50);
}
