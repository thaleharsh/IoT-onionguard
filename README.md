# Smart Onion Storage System

A low-cost **ESP32-based monitoring and automatic ventilation prototype** for onion storage. It measures temperature, humidity and a raw air-quality value, shows them on an LCD and on a web dashboard hosted by the ESP32 itself, and starts a buzzer and a ventilation fan when a limit is crossed.

> B.Tech final-year project, Department of Electronics & Telecommunication Engineering, Dr. Babasaheb Ambedkar Technological University (DBATU), Lonere, 2026–2027.

![Prototype](docs/prototype.png)

## Why this project

Stored onions can be lost to sprouting, rotting and weight loss when temperature, humidity and ventilation are not controlled. Many small storage sheds are checked only by eye. This project shows that sensing, alerting and automatic ventilation can be combined on one inexpensive board.

## Features

- Temperature and relative humidity with a **DHT22**, read every 2 seconds
- Supplementary air-quality reading with an **MQ-135** (raw ADC value, not calibrated, not in ppm)
- Limits: **35 °C**, **80 % RH**, raw gas value **1500** (preliminary, easy to change in the code)
- When any limit is exceeded: **buzzer ON, LCD alert, 5 V fan ON** through a relay
- **16×2 LCD** with rotating readings and alert messages
- **Web dashboard** served by the ESP32 on the local Wi-Fi network (no cloud, no internet needed), refreshing every 2 seconds
- Safe handling of a failed DHT22: error message, no false temperature or humidity alert

![Block diagram](docs/block_diagram.png)

## Hardware

| Component | Role |
|---|---|
| ESP32 development board | Controller, Wi-Fi, web server |
| DHT22 | Temperature and humidity |
| MQ-135 module | Air-quality indication (analog) |
| 16×2 LCD (HD44780) | Local display |
| Buzzer | Audible alert |
| 2-channel relay module (1 used) | Switches the fan supply |
| 5 V DC fan + separate regulated 5 V supply | Ventilation |

### Pin connections

| Device | Signal | ESP32 pin |
|---|---|---|
| DHT22 | Data | GPIO 4 |
| MQ-135 | Analog output | GPIO 32 |
| Buzzer | Signal | GPIO 13 |
| Relay | IN2 | GPIO 25 |
| LCD | RS, E | GPIO 21, 22 |
| LCD | D4, D5, D6, D7 | GPIO 18, 19, 23, 5 |

The fan is powered **only** from the separate 5 V supply through the relay contacts. Keep the MQ-135 output within the ESP32's 3.3 V ADC limit (use a resistor divider if the module can output more), and check whether your relay module switches on with a HIGH or a LOW input (`RELAY_ON` / `RELAY_OFF` in the code). A circuit diagram is in `docs/circuit_diagram.png`.

## Getting started

1. Install the **Arduino IDE** and the **ESP32 board package** (Espressif).
2. Install the libraries **LiquidCrystal** and **DHTesp** (Library Manager).
3. Open `firmware/onion_storage/onion_storage.ino`.
4. Change your Wi-Fi name and password near the top of the file (2.4 GHz networks only):
   ```cpp
   const char* WIFI_SSID = "YOUR_WIFI_NAME";
   const char* WIFI_PASS = "YOUR_WIFI_PASSWORD";
   ```
   **Never commit your real password to GitHub.**
5. Select **ESP32 Dev Module**, choose the port and click **Upload**.
6. Open the Serial Monitor at **115200** baud, press the EN button, and wait for
   `OPEN THIS ADDRESS ON YOUR PHONE: http://...`
7. On a device connected to the same Wi-Fi, open that address (or `http://onion.local`).

## Dashboard

![Dashboard](docs/dashboard.png)

Shows temperature, humidity, gas value, fan and buzzer state, a short live trend, and a status banner. A cartoon "watchdog" changes its expression with the condition of the store.

## Test results (prototype enclosure)

| Test | Result |
|---|---|
| DHT22 over one day (08:00–18:00) | 26.8–32.4 °C and 57–68 % RH; LCD and serial values agree (humidity within 0.6 % RH) |
| MQ-135 | 465 in clean air → 1645 near a vapour source (limit crossed) → 710 after removal |
| Alert logic | All 7 test cases behaved as specified |
| Relay and fan | Fan started about 1.0–1.2 s after an alert and stopped about 1.3–1.5 s after readings returned to normal |
| Dashboard | 7 of 8 tests passed; opening the page on one phone returned an error (not yet fixed) |

![DHT22 readings](docs/dht22_plot.png)
![LCD alert](docs/lcd_alert.png)

## Limitations

- Tested only in a small cardboard enclosure, **without onions**. No storage trial was done, so there is **no claim** about shelf life or loss reduction.
- Limits are preliminary. The DHT22 was not compared with a reference instrument. The MQ-135 is uncalibrated and not selective.
- One fan only; the fan switches off as soon as a reading drops below its limit (no hysteresis).
- The dashboard works on the local network only and keeps no permanent record.

## Future work

Controlled storage trial · hysteresis and minimum fan run time · external sensor for outside air · second fan · MQ-135 calibration · data logging and remote notifications · solar power with battery.

## Authors

- **Harsh Dhananjay Thale**
- **Anushka Mahendra Patil**

Guide: **Prof. Tejas U. Mahagaonkar**, Department of Electronics & Telecommunication Engineering, DBATU, Lonere.

## License

MIT License, see [LICENSE](LICENSE).
