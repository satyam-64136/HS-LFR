// B-FLOW R6 - All Buttons Test
// Arduino Nano
// Serial Monitor: 9600 baud

#define UP_BUTTON A7
#define SELECT_BUTTON 3
#define DOWN_BUTTON 2
#define STBY 4

bool lastUp = false;
bool lastSelect = false;
bool lastDown = false;

bool upTested = false;
bool selectTested = false;
bool downTested = false;
bool testComplete = false;

void setup() {
  Serial.begin(9600);

  pinMode(SELECT_BUTTON, INPUT_PULLUP);
  pinMode(DOWN_BUTTON, INPUT_PULLUP);

  pinMode(STBY, OUTPUT);
  digitalWrite(STBY, LOW);

  pinMode(LED_BUILTIN, OUTPUT);

  Serial.println("===== B-FLOW BUTTON TEST =====");
  Serial.println("Press each button individually");
  Serial.println("UP     -> A7");
  Serial.println("SELECT -> D3");
  Serial.println("DOWN   -> D2");
  Serial.println("==============================");
}

void loop() {

  int analogValue = analogRead(UP_BUTTON);

  bool up = analogValue < 500;
  bool selectBtn = digitalRead(SELECT_BUTTON) == LOW;
  bool down = digitalRead(DOWN_BUTTON) == LOW;

  // UP BUTTON
  if (up != lastUp) {
    delay(25);

    if ((analogRead(UP_BUTTON) < 500) == up) {
      lastUp = up;

      if (up) {
        Serial.println("UP PRESSED");
      } else {
        Serial.println("UP RELEASED");
        upTested = true;
      }
    }
  }

  // SELECT BUTTON
  if (selectBtn != lastSelect) {
    delay(25);

    if ((digitalRead(SELECT_BUTTON) == LOW) == selectBtn) {
      lastSelect = selectBtn;

      if (selectBtn) {
        Serial.println("SELECT PRESSED");
      } else {
        Serial.println("SELECT RELEASED");
        selectTested = true;
      }
    }
  }

  // DOWN BUTTON
  if (down != lastDown) {
    delay(25);

    if ((digitalRead(DOWN_BUTTON) == LOW) == down) {
      lastDown = down;

      if (down) {
        Serial.println("DOWN PRESSED");
      } else {
        Serial.println("DOWN RELEASED");
        downTested = true;
      }
    }
  }

  // Built-in LED indication
  digitalWrite(LED_BUILTIN, lastUp || lastSelect || lastDown);

  // Test completion
  if (upTested && selectTested && downTested && !testComplete) {
    Serial.println("==============================");
    Serial.println("ALL 3 BUTTONS TESTED!");
    Serial.println("==============================");

    testComplete = true;
  }
}