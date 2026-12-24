// Dyoraa 16-channel sensor test — Arduino Nano
// Serial Monitor baud rate: 115200

const byte SIGNAL_PIN = A0;
const byte SELECT_PINS[4] = {A1, A2, A3, 4};

uint16_t readings[16];

uint16_t readSensor(byte channel) {
  // Select one of the 16 multiplexer channels.
  for (byte bit = 0; bit < 4; bit++) {
    digitalWrite(SELECT_PINS[bit],
                 (channel >> bit) & 1);
  }

  // Conservative settling time for bench testing.
  delayMicroseconds(1000);

  analogRead(SIGNAL_PIN);  // Discard first conversion.

  uint32_t total = 0;
  for (byte sample = 0; sample < 8; sample++) {
    total += analogRead(SIGNAL_PIN);
  }

  return total / 8;
}

void setup() {
  Serial.begin(115200);
  analogReference(DEFAULT);
  pinMode(SIGNAL_PIN, INPUT);

  for (byte bit = 0; bit < 4; bit++) {
    pinMode(SELECT_PINS[bit], OUTPUT);
    digitalWrite(SELECT_PINS[bit], LOW);
  }

  delay(300);
  Serial.println(F("Dyoraa sensor test: raw readings 0-1023"));
}

void loop() {
  for (byte channel = 0; channel < 16; channel++) {
    readings[channel] = readSensor(channel);
  }

  for (byte channel = 0; channel < 16; channel++) {
    Serial.print(F("CH"));
    Serial.print(channel);
    Serial.print('=');
    Serial.print(readings[channel]);

    if (channel < 15) Serial.print(F("  "));
  }

  Serial.println();
  delay(300);
}