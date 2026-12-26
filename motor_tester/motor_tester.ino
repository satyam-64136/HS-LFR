#include <Wire.h>
#include <SSD1306Ascii.h>
#include <SSD1306AsciiWire.h>

SSD1306AsciiWire oled;

// ==========================================
// B-FLOW R6
// DESKBOT ANIMATION + MOTOR TEST
// ==========================================

const byte OLED_ADDR = 0x3C;

const byte PWMA = 9;
const byte AIN1 = 5;
const byte AIN2 = 6;

const byte PWMB = 10;
const byte BIN1 = 8;
const byte BIN2 = 7;

const byte STBY = 4;
const byte BUTTON_PIN = A7;

int motorSpeed = 1
const unsigned long testDuration = 2000;

bool running = false;
bool oledReady = false;

unsigned long motorStart = 0;

byte selected = 0;

int lastSelected = -1;
int lastFirst = -1;

byte screen[128];
byte pageY;

const char* tests[] = {
  "LEFT FORWARD",
  "LEFT REVERSE",
  "RIGHT FORWARD",
  "RIGHT REVERSE",
  "BOTH FORWARD",
  "BOTH REVERSE",
  "SPIN LEFT",
  "SPIN RIGHT"
};

const byte testCount = 8;

// ==========================================
// SMOOTH ANIMATION MATH
// ==========================================

int ease(int t, int start, int duration) {

  int u = constrain(
    t - start, 0, duration
  ) * 100L / duration;

  return (long)u * u *
         (300 - 2 * u) / 10000;
}

int blend(int a, int b, int progress) {

  return a +
    ((long)(b - a) * progress) / 100;
}

// ==========================================
// LOW MEMORY GRAPHICS
// ==========================================

void pixel(int x, int y) {

  if ((unsigned)x >= 128) return;

  if ((unsigned)(y - pageY) >= 8) return;

  screen[x] |= (1U << (y - pageY));
}

void horizontalLine(int x1, int x2, int y) {

  if (y < pageY || y >= pageY + 8) return;

  x1 = max(0, x1);
  x2 = min(127, x2);

  for (int x = x1; x <= x2; x++) {
    pixel(x, y);
  }
}

void roundedRectFill(
  int x, int y, int w, int h, int radius
) {

  if (w <= 0 || h <= 0) return;

  radius = min(radius, (w - 1) / 2);
  radius = min(radius, (h - 1) / 2);

  for (int j = pageY; j < pageY + 8; j++) {

    if (j < y || j >= y + h) continue;

    int dy = 0;

    if (j < y + radius) {

      dy = y + radius - j;
    }

    else if (j >= y + h - radius) {

      dy = j - (y + h - radius - 1);
    }

    int inset = 0;

    if (dy > 0) {

      int dx = radius;

      while (dx > 0 &&
             dx * dx + dy * dy >
             radius * radius) {

        dx--;
      }

      inset = radius - dx;
    }

    horizontalLine(
      x + inset,
      x + w - 1 - inset,
      j
    );
  }
}

// ==========================================
// EYES
// ==========================================

void drawEye(int cx, int cy, int w, int h) {

  roundedRectFill(
    cx - w / 2,
    cy - h / 2,
    w,
    h,
    9
  );
}

void drawWink(int cx, int cy) {

  for (int x = -12; x <= 12; x++) {

    int y = cy - 3 + (x * x) / 20;

    for (int k = -2; k <= 2; k++) {

      pixel(cx + x, y + k);
    }
  }
}

// ==========================================
// DESKBOT ANIMATION
// ==========================================

void drawEyes(int t) {

  int lookX = 0;
  int lookY = 0;

  int leftHeight = 36;
  int rightHeight = 36;

  int leftWidth = 26;
  int rightWidth = 26;

  // Smooth opening
  int opening = ease(t, 0, 450);

  leftHeight = blend(4, 36, opening);
  rightHeight = leftHeight;

  // Opening bounce
  int bounce =
    ease(t, 350, 150) -
    ease(t, 500, 180);

  leftHeight += bounce * 4 / 100;
  rightHeight += bounce * 4 / 100;

  // Look left
  lookX -= 11 * ease(t, 800, 300) / 100;

  // Look right
  lookX += 23 * ease(t, 1550, 400) / 100;

  // Return to centre
  lookX -= 12 * ease(t, 2400, 350) / 100;

  // Vertical movement
  lookY -= 3 * ease(t, 800, 300) / 100;

  lookY += 4 * ease(t, 1550, 400) / 100;

  lookY -= ease(t, 2400, 350) / 100;

  // Natural blink
  int blink =
    ease(t, 1350, 120) -
    ease(t, 1490, 150);

  leftHeight = blend(leftHeight, 4, blink);
  rightHeight = blend(rightHeight, 4, blink);

  // Playful wink
  int wink =
    ease(t, 3000, 200) -
    ease(t, 3650, 250);

  leftWidth += wink * 2 / 100;
  leftHeight += wink * 2 / 100;

  rightHeight = blend(
    rightHeight, 4, wink
  );

  lookY -= wink * 3 / 100;

  drawEye(
    40 + lookX,
    32 + lookY,
    leftWidth,
    leftHeight
  );

  if (wink > 85) {

    drawWink(
      88 + lookX,
      32 + lookY
    );

  } else {

    drawEye(
      88 + lookX,
      32 + lookY,
      rightWidth,
      rightHeight
    );
  }
}

// ==========================================
// SMOOTH EYES TO MENU TRANSITION
// ==========================================

void drawTransition(int t) {

  int shrink = ease(t, 4000, 450);

  int merge = ease(t, 4350, 400);

  int expand = ease(t, 4700, 350);

  int slide = ease(t, 5000, 450);

  int h = blend(36, 3, shrink);

  int w = blend(26, 14, shrink);

  int leftX = blend(40, 58, merge);
  int rightX = blend(88, 70, merge);

  int centreY = 32;

  if (t < 4750) {

    drawEye(leftX, centreY, w, h);
    drawEye(rightX, centreY, w, h);

  } else {

    int lineWidth = blend(26, 126, expand);

    int lineHeight = blend(3, 1, expand);

    int lineY = blend(32, 11, slide);

    roundedRectFill(
      64 - lineWidth / 2,
      lineY,
      lineWidth,
      lineHeight,
      1
    );

    // Second line becomes bottom divider
    if (t >= 5000) {

      int lowerY = blend(32, 51, slide);

      horizontalLine(
        64 - lineWidth / 2,
        63 + lineWidth / 2,
        lowerY
      );
    }
  }
}

// ==========================================
// OLED DATA TRANSFER
// ==========================================

bool sendBlock(
  byte prefix,
  const byte *data,
  byte count
) {

  Wire.beginTransmission(OLED_ADDR);

  Wire.write(prefix);
  Wire.write(data, count);

  return Wire.endTransmission() == 0;
}

bool displayAnimationFrame(int t) {

  for (byte page = 0; page < 8; page++) {

    pageY = page * 8;

    memset(screen, 0, sizeof(screen));

    if (t < 4000) {

      drawEyes(t);

    } else {

      drawTransition(t);
    }

    byte commands[] = {
      byte(0xB0 + page),
      0x02,
      0x10
    };

    if (!sendBlock(0x00, commands, 3)) {
      return false;
    }

    for (byte x = 0; x < 128; x += 30) {

      byte count = (x == 120) ? 8 : 30;

      if (!sendBlock(
            0x40,
            screen + x,
            count
          )) {

        return false;
      }
    }
  }

  return true;
}

// ==========================================
// BUTTON READING
// ==========================================

byte readButton() {

  int value = analogRead(BUTTON_PIN);

  if (value < 100)
    return 1; // UP

  if (value >= 180 && value <= 340)
    return 2; // SELECT

  if (value >= 420 && value <= 620)
    return 3; // DOWN

  if (value > 900)
    return 0; // NONE

  return 4; // UNKNOWN
}

// ==========================================
// STARTUP ANIMATION
// ==========================================

bool playStartup() {

  unsigned long start = millis();

  while (millis() - start < 5500UL) {

    unsigned long frameStart = millis();

    int t = frameStart - start;

    // Press any valid button to skip animation
    byte button = readButton();

    if (button >= 1 && button <= 3) {

      return displayAnimationFrame(5500);
    }

    if (!displayAnimationFrame(t)) {

      return false;
    }

    // Target 25 FPS
    while (millis() - frameStart < 40) {
      delay(1);
    }
  }

  return displayAnimationFrame(5500);
}

// ==========================================
// MOTOR CONTROL
// ==========================================

void driveMotor(
  byte in1,
  byte in2,
  byte pwm,
  int speed
) {

  digitalWrite(in1, speed > 0);
  digitalWrite(in2, speed < 0);

  analogWrite(pwm, abs(speed));
}

void stopMotors() {

  digitalWrite(STBY, LOW);

  analogWrite(PWMA, 0);
  analogWrite(PWMB, 0);

  digitalWrite(AIN1, LOW);
  digitalWrite(AIN2, LOW);

  digitalWrite(BIN1, LOW);
  digitalWrite(BIN2, LOW);

  running = false;
}

// ==========================================
// OLED CHECK
// ==========================================

bool checkOLED() {

  Wire.beginTransmission(OLED_ADDR);

  return Wire.endTransmission() == 0;
}

// ==========================================
// STATIC HEADER
// ==========================================

void drawHeader() {

  oled.set1X();

  oled.setCursor(0, 0);
  oled.print(F(" B-FLOW | MOTOR TEST"));

  oled.setCursor(0, 1);
  oled.print(F("---------------------"));

  oled.setCursor(0, 6);
  oled.print(F("---------------------"));
}

// ==========================================
// STATUS BAR
// ==========================================

void drawStatus(bool active) {

  oled.set1X();

  oled.setCursor(0, 7);

  if (active) {

    oled.print(F("RUNNING | ANY:STOP"));

  } else {

    oled.print(F("PWM:"));
    oled.print(motorSpeed);
    oled.print(F("   SEL:RUN"));
  }

  oled.clearToEOL();
}

// ==========================================
// FLICKER-FREE MENU
// ==========================================

void drawMenu() {

  if (!oledReady) return;

  oled.set1X();

  int first = selected > 3
              ? selected - 3
              : 0;

  if (first != lastFirst) {

    for (byte i = 0; i < 4; i++) {

      byte index = first + i;

      oled.setCursor(0, i + 2);

      if (index < testCount) {

        if (index == selected) {

          oled.print(F("> "));

        } else {

          oled.print(F("  "));
        }

        oled.print(tests[index]);

        oled.clearToEOL();
      }
    }

    lastFirst = first;
  }

  else if (selected != lastSelected) {

    // Remove previous arrow
    if (lastSelected >= first &&
        lastSelected < first + 4) {

      oled.setCursor(
        0,
        lastSelected - first + 2
      );

      oled.print(F(" "));
    }

    // Draw new arrow
    oled.setCursor(
      0,
      selected - first + 2
    );

    oled.print(F(">"));
  }

  lastSelected = selected;
}

// ==========================================
// START MOTOR TEST
// ==========================================

void startTest() {

  int left = 0;
  int right = 0;

  switch (selected) {

    case 0:
      left = motorSpeed;
      break;

    case 1:
      left = -motorSpeed;
      break;

    case 2:
      right = motorSpeed;
      break;

    case 3:
      right = -motorSpeed;
      break;

    case 4:
      left = motorSpeed;
      right = motorSpeed;
      break;

    case 5:
      left = -motorSpeed;
      right = -motorSpeed;
      break;

    case 6:
      left = -motorSpeed;
      right = motorSpeed;
      break;

    case 7:
      left = motorSpeed;
      right = -motorSpeed;
      break;
  }

  if (!checkOLED()) return;

  drawStatus(true);

#if defined(WIRE_HAS_TIMEOUT)

  if (Wire.getWireTimeoutFlag()) {

    Wire.clearWireTimeoutFlag();

    stopMotors();

    return;
  }

#endif

  if (!checkOLED() || readButton() != 0) {

    drawStatus(false);

    return;
  }

  driveMotor(AIN1, AIN2, PWMA, left);

  driveMotor(BIN1, BIN2, PWMB, right);

  motorStart = millis();

  running = true;

  digitalWrite(STBY, HIGH);
}

// ==========================================
// SETUP
// ==========================================

void setup() {

  // Disable motor driver during startup

  digitalWrite(STBY, LOW);
  pinMode(STBY, OUTPUT);

  pinMode(PWMA, OUTPUT);
  pinMode(AIN1, OUTPUT);
  pinMode(AIN2, OUTPUT);

  pinMode(PWMB, OUTPUT);
  pinMode(BIN1, OUTPUT);
  pinMode(BIN2, OUTPUT);

  stopMotors();

  analogReference(DEFAULT);

  // OLED initialization

  Wire.begin();

  Wire.setClock(400000UL);

#if defined(WIRE_HAS_TIMEOUT)

  Wire.setWireTimeout(25000, true);

  Wire.clearWireTimeoutFlag();

#endif

  delay(500);

  if (!checkOLED()) return;

  oled.begin(
    &SH1106_128x64,
    OLED_ADDR
  );

  Wire.setClock(400000UL);

  oled.setFont(Adafruit5x7);

  oled.ssd1306WriteCmd(0xAF);
  oled.ssd1306WriteCmd(0xA6);
  oled.ssd1306WriteCmd(0xA4);

  oled.ssd1306WriteCmd(0x81);
  oled.ssd1306WriteCmd(0xCF);

  oled.clear();

  // Play Deskbot animation

  if (!playStartup()) {

    stopMotors();

    return;
  }

  oledReady = true;

  // Transition directly into menu

  drawHeader();

  drawMenu();

  drawStatus(false);
}

// ==========================================
// MAIN LOOP
// ==========================================

void loop() {

  static byte previous = 0;
  static byte stable = 0;

  static unsigned long changedAt = 0;

  static bool waitingToStart = false;
  static bool locked = true;

  if (!oledReady) return;

  byte button = readButton();

  // ========================================
  // MOTOR RUNNING MODE
  // ========================================

  if (running) {

    // No animation or OLED communication

    if (button != 0 ||
        millis() - motorStart >= testDuration) {

      stopMotors();

      waitingToStart = false;
      locked = true;

      previous = button;
      stable = button;

      changedAt = millis();

      drawStatus(false);
    }

    return;
  }

  // ========================================
  // BUTTON DEBOUNCE
  // ========================================

  if (button != previous) {

    previous = button;

    changedAt = millis();
  }

  if (millis() - changedAt < 35) {
    return;
  }

  // Wait for button release after stopping

  if (locked) {

    if (button == 0) {

      locked = false;
      stable = 0;
    }

    return;
  }

  if (button == stable) return;

  stable = button;

  // ========================================
  // BUTTON RELEASE
  // ========================================

  if (button == 0) {

    if (waitingToStart) {

      waitingToStart = false;

      startTest();
    }

    return;
  }

  // Invalid ADC reading

  if (button == 4) {

    waitingToStart = false;

    return;
  }

  // ========================================
  // UP BUTTON
  // ========================================

  if (button == 1) {

    waitingToStart = false;

    selected =
      (selected + testCount - 1) % testCount;

    drawMenu();
  }

  // ========================================
  // DOWN BUTTON
  // ========================================

  else if (button == 3) {

    waitingToStart = false;

    selected =
      (selected + 1) % testCount;

    drawMenu();
  }

  // ========================================
  // SELECT BUTTON
  // ========================================

  else if (button == 2) {

    waitingToStart = true;
  }
}