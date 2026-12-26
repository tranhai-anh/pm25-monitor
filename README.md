# PM2.5 Monitor

A low-cost air monitor that stands beside a window at home in Quang Yen, Vietnam. It records PM2.5 every minute, keeps the data when WiFi is lost, and sends it to ThingSpeak later.

![The monitor beside a window](3_monitor_at_window.jpg)

## Parts

![Parts](1_parts.jpg)

| Part | Job | ESP32 pin |
|---|---|---|
| ESP32 DevKit V1 | Main board | |
| Plantower-type laser dust sensor | PM1.0, PM2.5, PM10 | TX to GPIO16 |
| DHT11 | Temperature, humidity | GPIO17 |
| MQ-2 | Gas and smoke | GPIO35, through two 10 kΩ resistors |
| 0.96" OLED (SSD1306) | Display | SDA GPIO21, SCK GPIO22 |

![Circuit on a breadboard](2_circuit.jpg)

## How to run

1. Open `may_do_bui_05.ino` in Arduino IDE and install the libraries listed at the top of the file.
2. Fill in your own WiFi name, WiFi password, ThingSpeak channel number and write API key. **Never upload these to GitHub.**
3. Choose the board "ESP32 Dev Module" and upload. Hold the BOOT button if the upload does not start.

## Data

`data_2026-12-23_to_26.csv` is exported from ThingSpeak.

| Column | Meaning |
|---|---|
| field1 | Temperature (°C) |
| field2 | Humidity (%) |
| field3 | Gas level (%) |
| field4 | PM1.0 (µg/m³) |
| field5 | PM2.5 (µg/m³) |
| field6 | PM10 (µg/m³) |
| field7 | AQI (US breakpoints, live value) |

## Limits

- Not calibrated against a reference instrument.
- In three full-hour comparisons it read 7 to 22 µg/m³ higher than the local IQAir station.
- It stands indoors, so household activity affects the readings.

## Credits

- Built, wired and tested by Tran Hai Anh
- Supervisor: Mr. Le Chi Tuyen, who provided the parts and guidance

**Status:** in progress. Data collection started on 24 December 2026 and is planned to run until about early January 2027.
