const byte ROWS = 4;
const byte COLS = 4;
const char NO_KEY = '\0';
const char MULTIPLE_KEYS = '\x01';
const unsigned long DEBOUNCE_MS = 25;

const char keys[ROWS][COLS] = {
  {'1', '2', '3', 'A'},
  {'4', '5', '6', 'B'},
  {'7', '8', '9', 'C'},
  {'*', '0', '#', 'D'}
};

// Connect by keypad signal (R1-R4, C1-C4), using the keypad's pinout.
const byte rowPins[ROWS] = {2, 3, 4, 5};
const byte colPins[COLS] = {6, 7, 8, 9};

char lastSample = NO_KEY;
char stableKey = NO_KEY;
unsigned long sampleChangedAt = 0;

char scanKeypad() {
  char detectedKey = NO_KEY;
  for (byte col = 0; col < COLS; ++col) {
    // Only the selected column drives LOW. The other columns stay high impedance.
    digitalWrite(colPins[col], LOW);
    pinMode(colPins[col], OUTPUT);
    delayMicroseconds(10);

    for (byte row = 0; row < ROWS; ++row) {
      if (digitalRead(rowPins[row]) == LOW) {
        detectedKey = detectedKey == NO_KEY ? keys[row][col] : MULTIPLE_KEYS;
      }
    }
    pinMode(colPins[col], INPUT);
  }
  return detectedKey;
}

void setup() {
  Serial.begin(9600);
  for (byte pin : rowPins) {
    pinMode(pin, INPUT_PULLUP);
  }
  for (byte pin : colPins) {
    pinMode(pin, INPUT);
  }
}

void loop() {
  const char key = scanKeypad();
  const unsigned long now = millis();
  if (key != lastSample) {
    lastSample = key;
    sampleChangedAt = now;
  }
  if (key == stableKey || now - sampleChangedAt < DEBOUNCE_MS) {
    return;
  }

  const bool wasReleased = stableKey == NO_KEY;
  stableKey = key;
  if (wasReleased && key != NO_KEY && key != MULTIPLE_KEYS) {
    Serial.print(F("KEY|"));
    Serial.println(key);
  }
}
