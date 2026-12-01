#include <Arduino.h>

constexpr int RADIO_RX = 6;  // From LoRa TXD
constexpr int RADIO_TX = 7;  // To LoRa RXD
constexpr uint32_t RADIO_BAUD = 9600;
constexpr uint32_t DEBOUNCE_MS = 35;

struct Button {
  int pin;
  char number;
  bool lastReading;
  bool stableState;
  uint32_t changedAt;
};

Button buttons[] = {
  {0, '1', HIGH, HIGH, 0},
  {1, '2', HIGH, HIGH, 0}
};

void setup() {
  Serial.begin(115200);
  Serial1.begin(RADIO_BAUD, SERIAL_8N1, RADIO_RX, RADIO_TX);

  for (Button &button : buttons) {
    pinMode(button.pin, INPUT_PULLUP);
    button.lastReading = digitalRead(button.pin);
    button.stableState = button.lastReading;
  }

  Serial.println("TX ready");
}

void loop() {
  uint32_t now = millis();

  for (Button &button : buttons) {
    bool reading = digitalRead(button.pin);

    if (reading != button.lastReading) {
      button.lastReading = reading;
      button.changedAt = now;
    }

    if (reading != button.stableState &&
        now - button.changedAt >= DEBOUNCE_MS) {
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
