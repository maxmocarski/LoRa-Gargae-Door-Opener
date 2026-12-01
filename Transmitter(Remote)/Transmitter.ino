#include <Arduino.h>
#include "GarageProtocol.h"

// ---------- Transmitter settings, Change before flashing ----------
constexpr int DOOR_1_BUTTON = 0;  // Button between GPIO0 and GND
constexpr int DOOR_2_BUTTON = 1;  // Button between GPIO1 and GND
constexpr int RADIO_RX = 6;       // From LoRa TXD
constexpr int RADIO_TX = 7;       // To LoRa RXD
constexpr uint32_t RADIO_BAUD = 9600;
constexpr uint32_t DEBOUNCE_MS = 35;
// ---------------------------------------------------------------------

Garage::LineReader incoming;
uint8_t lastRaw = 0;
uint8_t stable = 0;
uint32_t changedAt = 0;
bool buttonsArmed = false;
char pendingDoor = '\0';
uint32_t requestAt = 0;

uint8_t readButtons() {
  uint8_t mask = 0;
  if (digitalRead(DOOR_1_BUTTON) == LOW) mask |= 1;
  if (digitalRead(DOOR_2_BUTTON) == LOW) mask |= 2;
  return mask;
}

void pollButtons() {
  uint32_t now = millis();
  uint8_t raw = readButtons();

  if (raw != lastRaw) {
    lastRaw = raw;
    changedAt = now;
  }
  if (now - changedAt < DEBOUNCE_MS || raw == stable) return;
  stable = raw;

  if (stable == 0) {
    buttonsArmed = true;
    return;
  }

  bool canSend = buttonsArmed && !pendingDoor && stable != 3;
  buttonsArmed = false;
  if (!canSend) return;

  pendingDoor = (stable == 1) ? '1' : '2';
  requestAt = now;
  Serial1.printf("Q%c\n", pendingDoor);
  Serial.printf("Requested remote button %c\n", pendingDoor);
}

void setup() {
  Serial.begin(115200);
  Serial1.begin(RADIO_BAUD, SERIAL_8N1, RADIO_RX, RADIO_TX);
  pinMode(DOOR_1_BUTTON, INPUT_PULLUP);
  pinMode(DOOR_2_BUTTON, INPUT_PULLUP);

  lastRaw = stable = readButtons();
  buttonsArmed = (stable == 0);
  changedAt = millis();
  Serial.println("Handheld ready");
}

void loop() {
  if (pendingDoor && millis() - requestAt >= Garage::timeoutMs) {
    pendingDoor = '\0';
    Serial.println("Receiver challenge timed out");
  }

  pollButtons();

  while (incoming.next(Serial1)) {
    const char *line = incoming.text();
    if (!pendingDoor || line[0] != 'C') continue;

    const char *body = line + 1;
    if (!Garage::validChallenge(body) || body[0] != pendingDoor) continue;

    char tag[Garage::tagChars + 1];
    Garage::makeTag(body, tag);
    // Each physical press can authorize only one challenge.
    char door = pendingDoor;
    pendingDoor = '\0';
    Serial1.printf("P%s%s\n", body, tag);
    Serial.printf("Authorization sent for button %c\n", door);
  }
}
