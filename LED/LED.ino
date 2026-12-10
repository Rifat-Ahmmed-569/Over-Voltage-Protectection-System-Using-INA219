
void setup() {
  for (int pin = 2; pin <= 7; pin++) {
    pinMode(pin, OUTPUT);
  }

  randomSeed(analogRead(A0));
}

void allOff() {
  for (int pin = 2; pin <= 7; pin++) {
    digitalWrite(pin, LOW);
  }
}

void loop() {

  // 1. Running LED Chase
  for (int pin = 2; pin <= 7; pin++) {
    allOff();
    digitalWrite(pin, HIGH);
    delay(120);
  }

  // 2. Reverse Running Chase
  for (int pin = 7; pin >= 2; pin--) {
    allOff();
    digitalWrite(pin, HIGH);
    delay(120);
  }

  // 3. Alternating LED Groups
  for (int i = 0; i < 5; i++) {
    for (int pin = 2; pin <= 7; pin++) {
      digitalWrite(pin, (pin % 2 == 0) ? HIGH : LOW);
    }
    delay(200);

    for (int pin = 2; pin <= 7; pin++) {
      digitalWrite(pin, (pin % 2 == 0) ? LOW : HIGH);
    }
    delay(200);
  }

  // 4. All LEDs Flash
  for (int i = 0; i < 4; i++) {
    for (int pin = 2; pin <= 7; pin++)
      digitalWrite(pin, HIGH);

    delay(150);

    allOff();
    delay(150);
  }

  // 5. Random LED Party
  for (int i = 0; i < 25; i++) {
    allOff();

    int randomPin = random(2, 8);
    digitalWrite(randomPin, HIGH);

    delay(100);
  }

  // 6. Final Celebration
  for (int pin = 2; pin <= 7; pin++) {
    digitalWrite(pin, HIGH);
  }

  delay(500);
  allOff();
  delay(300);
}
