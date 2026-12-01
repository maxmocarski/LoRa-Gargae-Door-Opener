#include <Arduino.h>

constexpr int radioRx = 6;  // ESP32 GPIO6 connects to LoRa TXD
constexpr int radioTx = 7;  // ESP32 GPIO7 connects to LoRa RXD
constexpr unsigned long radioBaud = 9600;
constexpr unsigned long debounceMs = 30;

struct Button {
  int pin;
  char number;
  bool lastReading;
  bool stableState;
  unsigned long changedAt;
};

Button buttons[] = {
  {0, '1', HIGH, HIGH, 0},  // Button 1 between GPIO0 and GND
  {1, '2', HIGH, HIGH, 0}   // Button 2 between GPIO1 and GND
};

void setup() {
  Serial.begin(115200);
  Serial1.begin(radioBaud, SERIAL_8N1, radioRx, radioTx);

  for (Button &button : buttons) {
    pinMode(button.pin, INPUT_PULLUP);
    button.lastReading = digitalRead(button.pin);
    button.stableState = button.lastReading;
  }

  Serial.println("TX ready");
}

void loop() {
  unsigned long now = millis();

  for (Button &button : buttons) {
    bool reading = digitalRead(button.pin);

    if (reading != button.lastReading) {
      button.lastReading = reading;
      button.changedAt = now;
    }

    if (reading != button.stableState &&
        now - button.changedAt >= debounceMs) {
      button.stableState = reading;

      if (reading == LOW) {
        Serial1.write(button.number);
        Serial.printf("Sent button %c\n", button.number);
      }
    }
  }

  while (Serial1.available()) {
    int reply = Serial1.read();

    if (reply == 'A' || reply == 'B') {
      int buttonNumber = (reply == 'A') ? 1 : 2;
      Serial.printf("Receiver acknowledged button %d\n", buttonNumber);
    } else {
      Serial.printf("Unexpected radio byte 0x%02X\n", reply);
    }
  }
}
