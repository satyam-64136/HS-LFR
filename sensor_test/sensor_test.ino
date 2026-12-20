// Dyoraa 16-channel sensor board - bench test + live calibration (Arduino Nano)
// Needs the library "SSD1306Ascii" (Library Manager). Works without the OLED too (Serial 115200).
//
// Wiring (Nano):
//   sensor GND -> GND      sensor VCC -> 5V      sensor Cin -> A0
//   sensor S0 -> A1        S1 -> A2              S2 -> A3        S3 -> D4
//   OLED GND -> GND        OLED VCC -> 5V (or 3V3 if the module says 3.3V only)
//   OLED SDA -> A4         OLED SCL -> A5
//   MODE button: D2 to GND        CAL button: D11 to GND
#include <Wire.h>
#include "SSD1306Ascii.h"
#include "SSD1306AsciiWire.h"

#define OLED_ADDR 0x3C            // some modules use 0x3D
#define OLED_IS_SH1106 1          // 1 = SH1106 chip (most 1.3 inch modules), 0 = SSD1306 chip (0.96 inch modules)

const uint8_t SIG = A0;
const uint8_t SEL[4] = {A1, A2, A3, 4};   // S0, S1, S2, S3
const uint8_t BTN_MODE = 2;               // switches the screen
const uint8_t BTN_CAL  = 11;              // starts / stops calibration

SSD1306AsciiWire oled;

const uint16_t MIN_RANGE = 80;            // calibration needs at least this much min-to-max range, else shown as --
const int16_t LINE_MARGIN = 60;           // LINE view: a sensor is 100 when it reads this much above its white baseline
uint16_t base[16];                        // white baseline per sensor (LINE view)
int8_t lineVal[16];                       // LINE view result: 0 or 100, or -1 = no headroom (white already near 1023)
const uint16_t BASE_MAX = 940;            // LINE view: a sensor whose white baseline is above this cannot show black
bool hasBase = false;
bool cmdMode = false, cmdCal = false;     // set by serial commands 'm' and 'c' (same as pressing the buttons)

uint16_t raw[16], snap[16], vmin[16], vmax[16];
bool calibrating = false;
uint8_t screen = 0;                       // 0 = raw 0-1023, 1 = calibrated 0-100, 2 = HOLD (frozen), 3 = LINE 0/100
uint32_t lastDraw = 0, lastPrint = 0;

bool reverseScan = false;                 // 'r' in Serial Monitor: scan 15 -> 0 instead of 0 -> 15
uint16_t settleUs = 20;                   // 'd' in Serial Monitor: toggles 20 us / 1000 us settle time

void scan() {
  for (uint8_t n = 0; n < 16; n++) {
    uint8_t ch = reverseScan ? (15 - n) : n;
    for (uint8_t b = 0; b < 4; b++) digitalWrite(SEL[b], (ch >> b) & 1);
    delayMicroseconds(settleUs);          // let the multiplexer settle
    analogRead(SIG);                      // throw-away read
    uint16_t sum = 0;
    for (uint8_t k = 0; k < 4; k++) sum += analogRead(SIG);   // average 4 reads to cut noise
    raw[ch] = sum >> 2;
  }
}

// Measures the Nano's real supply voltage (mV) using the internal 1.1 V reference.
uint16_t readVccmV() {
  ADMUX = _BV(REFS0) | _BV(MUX3) | _BV(MUX2) | _BV(MUX1);
  delay(2);
  ADCSRA |= _BV(ADSC);
  while (bit_is_set(ADCSRA, ADSC));
  uint32_t r = ADC;
  return (uint16_t)(1125300UL / r);
}

// Send 'f': reads ONE channel (8) as fast as possible (300 samples) and prints a short summary:
// min/max/mean, number of up/down swings and an estimated flicker frequency in Hz,
// then every 10th sample on one line. Send 'F' to print all 300 samples, one per line
// (for the Serial Plotter). Mains lamps flicker at 100 Hz.
void flickerTest(uint8_t ch, bool full) {
  static uint16_t buf[300];
  for (uint8_t b = 0; b < 4; b++) digitalWrite(SEL[b], (ch >> b) & 1);
  delay(2);
  analogRead(SIG);
  uint32_t t0 = micros();
  for (uint16_t i = 0; i < 300; i++) buf[i] = analogRead(SIG);
  uint32_t dt = micros() - t0;

  uint16_t mn = 1023, mx = 0;
  uint32_t sum = 0;
  for (uint16_t i = 0; i < 300; i++) {
    if (buf[i] < mn) mn = buf[i];
    if (buf[i] > mx) mx = buf[i];
    sum += buf[i];
  }
  uint16_t mean = sum / 300;
  uint16_t hyst = (mx - mn) / 8;
  bool above = buf[0] > mean;
  uint16_t cross = 0;
  for (uint16_t i = 1; i < 300; i++) {
    if (above && buf[i] + hyst < mean) { above = false; cross++; }
    else if (!above && buf[i] > mean + hyst) { above = true; cross++; }
  }
  Serial.print(F("flicker ch ")); Serial.print(ch);
  Serial.print(F(" | us/sample ")); Serial.print(dt / 300);
  Serial.print(F(" | min,max,mean ")); Serial.print(mn); Serial.print(',');
  Serial.print(mx); Serial.print(','); Serial.println(mean);
  if (mx - mn < 20) {
    Serial.println(F("flat (range under 20): no flicker on this channel"));
  } else {
    Serial.print(F("swings: ")); Serial.print(cross);
    Serial.print(F(" | approx Hz: ")); Serial.println((uint32_t)cross * 500000UL / dt);
  }
  if (full) {
    for (uint16_t i = 0; i < 300; i++) Serial.println(buf[i]);
  } else {
    for (uint16_t i = 0; i < 300; i += 10) { Serial.print(buf[i]); Serial.print(i < 290 ? ',' : '\n'); }
  }
  Serial.println(F("done"));
}

// Send 'v': measures the 5 V supply 300 times in a row (about 30 ms) and prints min/max in mV.
// A p-p ripple above about 50 mV means the power supply itself is noisy (check USB/charger).
void vccRippleTest() {
  ADMUX = _BV(REFS0) | _BV(MUX3) | _BV(MUX2) | _BV(MUX1);
  delay(5);
  ADCSRA |= _BV(ADSC);
  while (bit_is_set(ADCSRA, ADSC));          // throw-away conversion
  uint16_t mn = 9999, mx = 0;
  for (uint16_t i = 0; i < 300; i++) {
    ADCSRA |= _BV(ADSC);
    while (bit_is_set(ADCSRA, ADSC));
    uint16_t mv = (uint16_t)(1125300UL / ADC);
    if (mv < mn) mn = mv;
    if (mv > mx) mx = mv;
  }
  Serial.print(F("Vcc mV min,max,p-p: "));
  Serial.print(mn); Serial.print(','); Serial.print(mx); Serial.print(',');
  Serial.println(mx - mn);
}

// Send 't' in the Serial Monitor: 5 s capture, prints mean/min/max/spread per channel.
// Keep the sensor and paper completely still. Small spread = stable sensor.
void stabilityTest() {
  uint16_t mn[16], mx[16];
  uint32_t sum[16];
  uint16_t n = 0;
  uint16_t vccMin = 9999, vccMax = 0;
  uint32_t ts = micros();
  scan();
  uint32_t scanUs = micros() - ts;
  for (uint8_t i = 0; i < 16; i++) { mn[i] = 1023; mx[i] = 0; sum[i] = 0; }
  Serial.println(F("STABILITY TEST 5 s - keep still"));
  uint32_t t0 = millis();
  while (millis() - t0 < 5000) {
    scan();
    uint16_t vcc = readVccmV();
    if (vcc < vccMin) vccMin = vcc;
    if (vcc > vccMax) vccMax = vcc;
    for (uint8_t i = 0; i < 16; i++) {
      sum[i] += raw[i];
      if (raw[i] < mn[i]) mn[i] = raw[i];
      if (raw[i] > mx[i]) mx[i] = raw[i];
    }
    n++;
  }
  Serial.println(F("ch,mean,min,max,spread"));
  for (uint8_t i = 0; i < 16; i++) {
    Serial.print(i); Serial.print(',');
    Serial.print((uint16_t)(sum[i] / n)); Serial.print(',');
    Serial.print(mn[i]); Serial.print(',');
    Serial.print(mx[i]); Serial.print(',');
    Serial.println(mx[i] - mn[i]);
  }
  Serial.print(F("scan us: ")); Serial.println(scanUs);
  Serial.print(F("Vcc mV min,max: ")); Serial.print(vccMin); Serial.print(','); Serial.println(vccMax);
  Serial.println(F("done"));
}

bool pressed(uint8_t pin, bool &last) {
  bool now = (digitalRead(pin) == LOW);
  bool edge = now && !last;
  last = now;
  return edge;
}

void num(uint16_t v) {
  if (v < 1000) oled.print(' ');
  if (v < 100) oled.print(' ');
  if (v < 10) oled.print(' ');
  oled.print(v);
}

void resetCal() {
  for (uint8_t i = 0; i < 16; i++) { vmin[i] = 1023; vmax[i] = 0; }
}

// LINE view: put all sensors over WHITE, press CAL (or send 'w') to store a baseline (32-scan average).
// Then every sensor that reads LINE_MARGIN above its own baseline shows 100 (black), the rest 0.
// The median of all 16 differences is subtracted first, so a level that drifts for ALL sensors
// together (supply or pickup noise) is cancelled.
void captureBase() {
  uint32_t sum[16];
  for (uint8_t i = 0; i < 16; i++) sum[i] = 0;
  for (uint8_t n = 0; n < 32; n++) {
    scan();
    for (uint8_t i = 0; i < 16; i++) sum[i] += raw[i];
  }
  for (uint8_t i = 0; i < 16; i++) base[i] = sum[i] / 32;
  hasBase = true;
}

void computeLine() {
  int16_t d[16], srt[16];
  uint8_t n = 0;
  for (uint8_t i = 0; i < 16; i++) {
    d[i] = (int16_t)raw[i] - (int16_t)base[i];
    if (base[i] <= BASE_MAX) srt[n++] = d[i];   // only sensors with headroom vote for the median
  }
  for (uint8_t i = 1; i < n; i++) {       // insertion sort to find the median
    int16_t k = srt[i];
    int8_t j = i - 1;
    while (j >= 0 && srt[j] > k) { srt[j + 1] = srt[j]; j--; }
    srt[j + 1] = k;
  }
  int16_t med = (n >= 4) ? srt[n / 2] : 0;
  for (uint8_t i = 0; i < 16; i++) {
    if (base[i] > BASE_MAX) lineVal[i] = -1;
    else lineVal[i] = (d[i] - med > LINE_MARGIN) ? 100 : 0;
  }
}

void draw() {
  oled.setCursor(0, 0);
  if (calibrating) oled.print(F("CALIBRATING - sweep"));
  else if (screen == 0) oled.print(F("RAW 0-1023"));
  else if (screen == 1) oled.print(F("CALIBRATED 0-100"));
  else if (screen == 3) oled.print(hasBase ? F("LINE 0/100 black=100") : F("CAL on WHITE first"));
  else oled.print(F("HOLD - MODE=next"));
  oled.clearToEOL();
  for (uint8_t r = 0; r < 4; r++) {       // each row = 4 channels: 0-3, 4-7, 8-11, 12-15
    oled.setCursor(0, 2 + r);
    for (uint8_t c = 0; c < 4; c++) {
      uint8_t i = r * 4 + c;
      uint16_t v = (screen == 2) ? snap[i] : raw[i];
      if (screen == 3) {
        if (hasBase && lineVal[i] < 0) { oled.print(F("  -- ")); continue; }
        v = hasBase ? lineVal[i] : 0;
      } else if (screen >= 1) {
        if (vmax[i] >= vmin[i] + MIN_RANGE) {
          int32_t n = ((int32_t)v - (int32_t)vmin[i]) * 100L / ((int32_t)vmax[i] - (int32_t)vmin[i]);
          v = constrain(n, 0, 100);
        } else {
          oled.print(F("  -- "));          // weak or uncalibrated channel: do not trust it
          continue;
        }
      }
      num(v);
      oled.print(' ');
    }
    oled.clearToEOL();
  }
  oled.setCursor(0, 7);
  oled.print(screen == 3 ? F("MODE=view  CAL=white") : F("MODE=view  CAL=calib"));
}

void setup() {
  Serial.begin(115200);
  for (uint8_t i = 0; i < 4; i++) pinMode(SEL[i], OUTPUT);
  pinMode(BTN_MODE, INPUT_PULLUP);
  pinMode(BTN_CAL, INPUT_PULLUP);
  resetCal();
  Wire.begin();
  Wire.setClock(400000L);
#if OLED_IS_SH1106
  oled.begin(&SH1106_128x64, OLED_ADDR);
#else
  oled.begin(&Adafruit128x64, OLED_ADDR);
#endif
  oled.setFont(Adafruit5x7);
  oled.clear();
}

void loop() {
  static bool lastMode = false, lastCal = false;
  scan();
  if (Serial.available()) {
    char c = Serial.read();
    if (c == 't') stabilityTest();
    else if (c == 'f') flickerTest(8, false);
    else if (c == 'F') flickerTest(8, true);
    else if (c == 'v') vccRippleTest();
    else if (c == 'm') cmdMode = true;
    else if (c == 'c') cmdCal = true;
    else if (c == 'w') { captureBase(); Serial.println(F("white baseline set")); }
    else if (c == 'r') { reverseScan = !reverseScan; Serial.println(reverseScan ? F("scan order: 15 -> 0") : F("scan order: 0 -> 15")); }
    else if (c == 'd') { settleUs = (settleUs == 20) ? 1000 : 20; Serial.print(F("settle us: ")); Serial.println(settleUs); }
  }

  if (calibrating) {
    for (uint8_t i = 0; i < 16; i++) {
      if (raw[i] < vmin[i]) vmin[i] = raw[i];
      if (raw[i] > vmax[i]) vmax[i] = raw[i];
    }
  }
  if (pressed(BTN_MODE, lastMode) || cmdMode) {
    cmdMode = false;
    screen = (screen + 1) % 4;
    if (screen == 2) for (uint8_t i = 0; i < 16; i++) snap[i] = raw[i];   // freeze values
    delay(20);
  }
  if (pressed(BTN_CAL, lastCal) || cmdCal) {
    cmdCal = false;
    if (screen == 3) {
      captureBase();                      // LINE view: CAL stores the white baseline
    } else {
      calibrating = !calibrating;
      if (calibrating) resetCal();
    }
    delay(20);
  }
  if (screen == 3 && hasBase) computeLine();

  uint32_t now = millis();
  if (now - lastDraw >= 250) { lastDraw = now; draw(); }
  if (screen != 2 && now - lastPrint >= 400) {   // 16 values per line, ~2 lines/sec; paused in HOLD
    lastPrint = now;
    for (uint8_t i = 0; i < 16; i++) {
      if (screen == 3 && hasBase) Serial.print((int)lineVal[i]);   // 0, 100 or -1
      else Serial.print(raw[i]);
      Serial.print(i < 15 ? ',' : '\n');
    }
  }
}