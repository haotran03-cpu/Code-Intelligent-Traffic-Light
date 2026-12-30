# Smart Traffic Light System with Ambulance Priority

A model of a four-way intersection. When an approaching ambulance transmits a 433 MHz RF signal, the system gives a green light to the ambulance's direction through a safe transition sequence, then returns to the normal cycle. An operator can monitor and control the intersection remotely through the Blynk app.

## Features

- Two-phase cycle: 10 s green, 3 s yellow, 2 s all-red.
- Three sources of priority requests: the ambulance (433 MHz RF), push buttons at the intersection, and the Blynk app.
- No abrupt light changes: the conflicting direction keeps its green for at least 4 s, then goes through yellow and all-red.
- RF packets carry a vehicle ID and a checksum, so noise and invalid codes are rejected.
- A 16x2 LCD shows the light colors of both directions and the remaining time.
- Blynk shows the current state, a countdown and an event log, and sends an event when priority is requested.

## Architecture

```mermaid
flowchart LR
    A[Ambulance<br/>Arduino Nano + FS1000A] -- 433 MHz RF --> B[Intersection<br/>Arduino Uno]
    B -- UART 9600 --> C[ESP32]
    C -- Commands N / E / X --> B
    C <-- Wi-Fi --> D[Blynk app]
    B --> E[Traffic lights + LCD]
```

| Folder | Board | Role |
|---|---|---|
| `Uno___n_giao_thong_V2` | Arduino Uno | Controls the lights, handles priority, drives the LCD |
| `esp32_giam_sat` | ESP32 | Bridge between the Uno and Blynk |
| `xe_cap_cuu` | Arduino Nano | Transmits the priority signal from the ambulance |

## Wiring

### Arduino Uno (intersection)

| Pin | Connection |
|---|---|
| D4, D5, D6 | North-South red, yellow, green |
| D7, D8, A0 | East-West red, yellow, green |
| D2 | DATA of the 433 MHz RF receiver |
| D3 | North-South priority button (to GND when pressed) |
| A3 | East-West priority button (to GND when pressed) |
| A4, A5 | SDA, SCL of the I2C LCD |
| D1 (TX) | ESP32 GPIO16, through a voltage divider |
| A2 | ESP32 GPIO17 |

### Uno and ESP32

The Uno's D1 pin outputs 5 V, so it must be stepped down to 3.3 V before reaching the ESP32. Both boards share a common GND.

```text
Uno D1 ---[1k]---+---> ESP32 GPIO16
                 |
                [2k]   (two 1k resistors in series)
                 |
                GND

ESP32 GPIO17 --------> Uno A2
```

### Arduino Nano (ambulance)

| Pin | Connection |
|---|---|
| D10 | DATA of the FS1000A |
| VIN | 9 V battery (through a switch) and VCC of the FS1000A |
| D2 | North-South priority button (to GND when pressed) |
| D3 | East-West priority button (to GND when pressed) |
| D13 | On-board LED, lit while transmitting |

The FS1000A antenna is a 17.3 cm copper wire.

## How priority works

1. When a button on the ambulance is pressed, the Nano transmits its code for 8 s, one packet every 300 ms.
2. The Uno checks the checksum and the vehicle ID (valid IDs: `0x01`, `0x02`).
3. If the ambulance's direction is already green, it stays green. Otherwise, the Uno takes the other direction through yellow and all-red before turning on the priority green.
4. Priority ends when the signal has been lost for 5 s, when it is canceled from the app, or when the priority green reaches 20 s.
5. The system goes through yellow and all-red, then gives green to the direction that was waiting.

Priority started from the app does not expire after 5 s. It is held until it is canceled or reaches 20 s. A vehicle that has just been served is ignored for 15 s if it requests the same direction again. While one direction has priority, requests from the other direction are not accepted.

## Protocols

**RF packet (24 bits):** `[vehicle ID][direction][checksum]`, where direction 0 is North-South, 1 is East-West, and `checksum = ID ^ direction ^ 0xAA`. Example for vehicle `0x01` going North-South: `0x0100AB`.

**UART between the Uno and the ESP32 (9600 baud):**

| Direction | Message | Meaning |
|---|---|---|
| Uno to ESP32 | `#S,<state>` | Light state changed |
| Uno to ESP32 | `#E,<direction>,<id>` | Priority requested (id 0 means manual) |
| Uno to ESP32 | `#X` | Priority ended |
| ESP32 to Uno | `N`, `E`, `X` | North-South priority, East-West priority, cancel |

## Blynk setup

| Virtual pin | Function |
|---|---|
| V0 | North-South green LED (0 or 255) |
| V1 | East-West green LED (0 or 255) |
| V2 | Countdown (seconds) |
| V3 | Log terminal |
| V4 | North-South priority button |
| V5 | East-West priority button |
| V6 | Cancel priority button |
| V7 | State as text |

To receive notifications, also create an event with the code `xe_cap_cuu`. If you use a different Blynk account, replace `BLYNK_TEMPLATE_ID` and `BLYNK_TEMPLATE_NAME` in `esp32_giam_sat.ino`.

## Installation

1. In the Arduino IDE, install the **esp32** board package and the **rc-switch**, **LiquidCrystal_I2C** and **Blynk** libraries.
2. Create `esp32_giam_sat/secrets.h`. Do not commit this file to GitHub:

   ```cpp
   #pragma once
   #define BLYNK_AUTH_TOKEN "your_token"
   #define WIFI_SSID "your_wifi_name"
   #define WIFI_PASS "your_wifi_password"
   ```

3. Open each folder, select the matching board and upload the code.
4. View the logs in the Serial Monitor: 9600 baud for the Uno, 115200 baud for the ESP32 and the Nano.

If the LCD shows no text, try changing the I2C address from `0x27` to `0x3F` in the Uno code.

## Author

Tran Anh Hao, Faculty of Electronics and Telecommunications, Electric Power University (Hanoi, Vietnam)
