#include <Arduino.h>
#include <SoftwareSerial.h>

constexpr int RADIO_RX = D1;  // From LoRa TXD
constexpr int RADIO_TX = D3;  // To LoRa RXD
constexpr uint32_t RADIO_BAUD = 9600;

EspSoftwareSerial::UART radio;

void setup() {
  Serial.begin(115200);
  radio.begin(RADIO_BAUD, SWSERIAL_8N1, RADIO_RX, RADIO_TX);
  Serial.println("RX ready");
}

void loop() {
  while (radio.available()) {
    int request = radio.read();

    if (request == '1' || request == '2') {
      Serial.printf("Received button %c\n", request);

      // Give the handheld radio time to switch back to receive mode.
      delay(100);

      char reply = (request == '1') ? 'A' : 'B';
      radio.write(reply);
    } else {
      Serial.printf("Unexpected radio byte 0x%02X\n", request);
    }
  }
}
