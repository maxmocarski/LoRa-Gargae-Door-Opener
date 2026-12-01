#include <Arduino.h>
#include <ESP8266WiFi.h>
#include <SoftwareSerial.h>

extern "C" {
#include <user_interface.h>
}

#include "GarageProtocol.h"

// ---------- Receiver settings ----------
constexpr int RADIO_RX = D1;           // From LoRa TXD
constexpr int RADIO_TX = D3;           // To LoRa RXD
constexpr uint32_t RADIO_BAUD = 9600;

constexpr int DOOR_1_CONTACT = D5;     // Active-HIGH isolated driver input
constexpr int DOOR_2_CONTACT = D6;     // Active-HIGH isolated driver input
constexpr bool DOOR_2_ENABLED = true;  // false for a one-door remote
constexpr uint32_t PRESS_MS = 300;
constexpr uint32_t COOLDOWN_MS = 1500;
// ---------------------------------------

EspSoftwareSerial::UART radio;
Garage::LineReader incoming;

char pendingBody[Garage::bodyChars + 1] = {};
uint32_t challengeAt = 0;
int activePin = -1;
uint32_t pressedAt = 0;
bool coolingDown = false;

void sendChallenge(char door) {
  if (door != '1' && door != '2') return;
  if (door == '2' && !DOOR_2_ENABLED) return;
  if (pendingBody[0] || activePin >= 0 || coolingDown) return;

  uint8_t nonce[16];
  if (os_get_random(nonce, sizeof(nonce)) != 0) {
    Serial.println("Random source unavailable; request dropped");
    return;
  }

  pendingBody[0] = door;
  Garage::hexEncode(nonce, sizeof(nonce), pendingBody + 1);
  challengeAt = millis();
  radio.print('C');
  radio.println(pendingBody);
}

void acceptPress(const char *packet) {
  if (!pendingBody[0] || millis() - challengeAt >= Garage::timeoutMs) return;
  if (strlen(packet) != Garage::bodyChars + Garage::tagChars) return;
  if (memcmp(packet, pendingBody, Garage::bodyChars) != 0) return;

  char expected[Garage::tagChars + 1];
  Garage::makeTag(pendingBody, expected);
  if (!Garage::tagMatches(expected, packet + Garage::bodyChars)) return;

  char door = pendingBody[0];
  pendingBody[0] = '\0';  // Consume the challenge before touching the output.
  activePin = (door == '1') ? DOOR_1_CONTACT : DOOR_2_CONTACT;
  pressedAt = millis();
  coolingDown = true;
  digitalWrite(activePin, HIGH);
  Serial.printf("Pressed original remote button %c\n", door);
}

void setup() {
  // Set the output latches LOW before enabling the drivers.
  digitalWrite(DOOR_1_CONTACT, LOW);
  digitalWrite(DOOR_2_CONTACT, LOW);
  pinMode(DOOR_1_CONTACT, OUTPUT);
  pinMode(DOOR_2_CONTACT, OUTPUT);

  Serial.begin(115200);
  WiFi.persistent(false);
  WiFi.mode(WIFI_STA);  // Enable the ESP8266 radio for its random source.
  radio.begin(RADIO_BAUD, SWSERIAL_8N1, RADIO_RX, RADIO_TX);
  Serial.println("Receiver ready");
}

void loop() {
  uint32_t now = millis();

  if (activePin >= 0 && now - pressedAt >= PRESS_MS) {
    digitalWrite(activePin, LOW);
    activePin = -1;
  }
  if (coolingDown && now - pressedAt >= COOLDOWN_MS) {
    coolingDown = false;
  }
  if (pendingBody[0] && now - challengeAt >= Garage::timeoutMs) {
    pendingBody[0] = '\0';
  }

  while (incoming.next(radio)) {
    const char *line = incoming.text();
    if (line[0] == 'Q' && strlen(line) == 2) {
      sendChallenge(line[1]);
    } else if (line[0] == 'P') {
      acceptPress(line + 1);
    }
  }
}
