# LoRa-Gargae-Door-Opener
Garage door opener project to make my garage doors open and close from farther away more reliably. It uses a transmitter module that sends a long-range sub-GHz signal (around 915mhz MHz) to a receiver node inside the garage, which then outputs a 315 MHz signal to trigger the garage door opener. 

## How it works

1. Pressing a handheld button sends a request for door 1 or door 2.
2. The receiver generates a fresh random challenge. The handheld signs the challenge and the selected door number using HMAC-SHA256 and a shared pairing key.
3. After verifying the response, the receiver consumes the challenge and closes the selected remote-button contact for 300 ms. Holding down a handheld button produces one request.
4. The original garage remote transmits its usual command. The opener determines whether the door opens, stops, or closes. The firmware has no door-position sensor.

Authentication covers the LoRa link. The original remote still uses the opener’s existing fixed-code protocol.

## Hardware and pin assignments

| Connection | Handheld ESP32-C3 SuperMini | Indoor NodeMCU ESP8266 |
|---|---|---|
| LoRa `TXD` → controller receive pin | GPIO6 | D1 / GPIO5 |
| LoRa `RXD` ← controller transmit pin | GPIO7 | D3 / GPIO0 |
| LoRa `GND` | ESP32 ground | NodeMCU ground |
| Door 1 | Button between GPIO0 and GND | D5 / GPIO14 → isolated driver input |
| Door 2 | Button between GPIO1 and GND | D6 / GPIO12 → isolated driver input |

The handheld was built around two AAA batteries and a 3.3 V boost converter. The original radio pair was the DX-LR32-900T22D. Both sketches expect UART LoRa modules configured for **9600 baud, 8N1, transparent transmission**, with matching radio channels and air rates.

The final receiver firmware requires **active-HIGH, normally-open isolated contact drivers** compatible with 3.3 V GPIO. Each isolated contact connects across one button on the original remote, which keeps its own battery. Use a 10 kΩ pull-down on each driver input to keep it off during reset. The earlier blue CC1101 transmitter is unused by this firmware.

## Sketches

| Sketch | Board | Purpose |
|---|---|---|
| `TransmitterTest.ino` | ESP32-C3 | Sends a button number and prints any acknowledgment |
| `ReceiverTest.ino` | ESP8266 | Prints the received button number and replies over LoRa |
| `Handheld.ino` | ESP32-C3 | Sends authenticated button requests |
| `Receiver.ino` | ESP8266 | Verifies requests and pulses the original remote’s button contacts |

Use the two test sketches together or the two authenticated sketches together. Each Arduino sketch belongs in its own folder named after the `.ino` file.

## Verify the LoRa link

Leave the garage trigger disconnected during this step.

1. Upload `TransmitterTest.ino` to the handheld. In Arduino IDE, select **ESP32C3 Dev Module** and enable **USB CDC On Boot**.
2. Upload `ReceiverTest.ino` to the indoor board. Select **NodeMCU 1.0 (ESP-12E Module)**.
3. Open both USB Serial Monitors at **115200 baud**. Press and release button 1.

| Monitor | Expected output | What it confirms |
|---|---|---|
| Handheld | `Sent button 1` | The ESP32 detected the press and wrote to its UART |
| Receiver | `Received button 1` | The message reached the indoor controller |
| Handheld | `Receiver acknowledged button 1` | The wireless link worked in both directions |

Repeat with button 2. The test sketches only exchange radio messages and leave the garage outputs unused.

## Set up the authenticated firmware

Install **Crypto by Rhys Weatherley** through Arduino Library Manager. Place a copy of `GarageProtocol.h` and a private `secrets.h` beside each authenticated `.ino` file.

Generate one pairing key on your computer. On Windows with Python installed:

    py -c "import secrets; print(secrets.token_hex(32))"

Paste the same generated key into both copies of `secrets.h`:

    #pragma once
    #define GARAGE_PAIRING_KEY "PASTE_YOUR_64_CHARACTER_HEX_KEY_HERE"

Add `secrets.h` to `.gitignore` before committing. A blank `secrets.example.h` can be included in the repository. The firmware does not need the garage opener’s DIP code.

Upload `Handheld.ino` and `Receiver.ino` to their respective boards. Set `DOOR_2_ENABLED` to `false` in `Receiver.ino` for a one-door installation. Before connecting the original remote, verify that each isolated output closes once for the selected button and stays open during reset.

In the authenticated firmware, `Authorization sent for button 1` means the handheld sent its signed response. `Pressed original remote button 1` means the receiver verified that response and energized the contact driver. Actual door movement must be observed separately.

## Mermaid Diagram

```mermaid
sequenceDiagram
    autonumber
    title Two-button LoRa garage remote
    actor User
    participant Handheld as ESP32-C3 handheld
    participant Receiver as NodeMCU receiver
    participant Remote as Original garage remote
    participant Opener as Garage opener

    User->>Handheld: Press button 1 or 2
    Handheld->>Receiver: Request selected button over LoRa
    Receiver->>Receiver: Generate a fresh random challenge
    Receiver-->>Handheld: Send challenge and button number
    Handheld->>Receiver: Return HMAC for challenge and button number
    Receiver->>Receiver: Verify HMAC and challenge expiry

    alt Valid response to the pending challenge
        Receiver->>Receiver: Mark challenge as used
        Receiver->>Remote: Close selected button contact for 300 ms
        Remote->>Opener: Transmit fixed-code command
    else Invalid, expired, or replayed response
        Receiver->>Receiver: Keep both button contacts open
    end
```

    
