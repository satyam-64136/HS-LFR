#include <Wire.h>
#include <SSD1306Ascii.h>
#include <SSD1306AsciiWire.h>

SSD1306AsciiWire oled;

const uint8_t PWMA = 9, AIN1 = 5, AIN2 = 6;
const uint8_t PWMB = 10, BIN1 = 8, BIN2 = 7;
const uint8_t STBY = 3;

// speed: -255 to 255
void drive(uint8_t in1, uint8_t in2, uint8_t pwm, int speed) {
  digitalWrite(in1, speed > 0);
  digitalWrite(in2, speed < 0);
  analogWrite(pwm, abs(speed));
}

void run(const char* label, int left, int right) {
  Serial.println(label);
  oled.setCursor(0, 3);
  oled.print(label);
  oled.clearToEOL();
  oled.setCursor(0, 5);
  oled.print(F("L: "));
  oled.print(left);
  oled.print(F("  R: "));
  oled.print(right);
  oled.clearToEOL();
  drive(AIN1, AIN2, PWMA, left);
  drive(BIN1, BIN2, PWMB, right);
  delay(3000);
  oled.setCursor(0, 3);
  oled.print(F("STOP"));
  oled.clearToEOL();
  drive(AIN1, AIN2, PWMA, 0);
  drive(BIN1, BIN2, PWMB, 0);
  delay(1000);
}

void setup() {
  Serial.begin(115200);
  for (uint8_t p = 3; p <= 10; p++) {
    if (p != 4) pinMode(p, OUTPUT);   // D4 is the Select button
  }
  digitalWrite(STBY, HIGH);
  delay(2000);

  Wire.begin();
  Wire.setClock(100000);
  Wire.setWireTimeout(25000, true);
  oled.begin(&SH1106_128x64, 0x3C);
  oled.setFont(Adafruit5x7);
  oled.clear();
  oled.print(F("MOTOR DRIVER TEST"));
}

void loop() {
  run("A forward", 150, 0);
  run("A reverse", -150, 0);
  run("B forward", 0, 150);
  run("B reverse", 0, -150);
}