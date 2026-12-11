[readme_md (2).md](https://github.com/user-attachments/files/36207763/readme_md.2.md)
# Distributed IoT Temperature & Humidity Monitoring System

![Platform](https://img.shields.io/badge/Platform-Arduino%20%7C%20ESP32-00979D?logo=arduino&logoColor=white)
![Language](https://img.shields.io/badge/Language-C%2B%2B-00599C?logo=cplusplus&logoColor=white)
![Protocol](https://img.shields.io/badge/Protocol-HTTP%20%7C%20NTP%20%7C%20UART-blue)
![License](https://img.shields.io/badge/License-MIT-green)

A wireless, dual-node IoT environmental monitoring system developed as an engineering thesis project at the **Faculty of Electronics, Telecommunications and Informatics, Gdańsk University of Technology** (*Field of study: Electronics and Telecommunications, Specialization: Optoelectronics*).

Designed and tested at the **Laboratory for the Synthesis of Innovative Materials and Elements**, the system measures ambient temperature and relative humidity at two independent points and streams timestamped telemetry to a personal computer for long-term archiving.

> **Refactoring Note:** The firmware in this repository has been refactored from the original engineering thesis prototype to include English documentation, non-blocking UI/network execution (`millis()`), safe network configuration placeholders, and automatic Wi-Fi reconnection.

## System Architecture

The system operates in a **Master–Slave** topology over a local Wi-Fi network:

```mermaid
flowchart LR
    subgraph SlaveNode ["Slave Node (Arduino NANO ESP32)"]
        DHT_S["DHT22 Sensor (D2)"] --> NANO["Arduino NANO ESP32"]
    end

    subgraph MasterNode ["Master Node (Arduino UNO R4 WiFi)"]
        DHT_M["DHT22 Sensor (D2)"] --> UNO["Arduino UNO R4 WiFi"]
        LCD["DFRobot 16x2 LCD Shield\n(D4-D10, A0)"] <--> UNO
    end

    NANO -- "HTTP GET /update\n(Wi-Fi Port 80)" --> UNO
    NTP["NTP Server\n(pool.ntp.org)"] -. "UTC + CET/CEST" .-> UNO
    UNO -- "CSV Stream\n(UART 9600 baud)" --> PC["PC Data Logger\n(CoolTermWin)"]
```

## Hardware & Wiring

### Bill of Materials (BOM)
* **Master Node (Host):** Arduino UNO R4 WiFi (Renesas RA4M1 + ESP32-S3)
* **Slave Node (Client):** Arduino NANO ESP32 (compatible with Arduino NANO 33 IoT)
* **Sensors:** 2× Aosong DHT22 (AM2302) digital temperature & humidity sensor modules
* **User Interface:** DFRobot LCD Keypad Shield v1.1 (16×2 character LCD display + 5 programmable analog pushbuttons)
* **Enclosures:** Custom snap-fit cases and sensor mounts designed in **Autodesk Fusion 360** and 3D printed

### Pinout Configuration

| Component | Signal / Function | Arduino UNO R4 (Master) | Arduino NANO ESP32 (Slave) |
| :--- | :--- | :---: | :---: |
| **DHT22 Sensor** | Data (`OUT`) | `D2` | `D2` |
| **DHT22 Sensor** | Power / Ground | `5V` / `GND` | `3.3V` (or `5V`) / `GND` |
| **LCD Shield** | Data & Control (`RS, EN, D4–D7`) | `D8, D9, D4, D5, D6, D7` | — |
| **LCD Shield** | Analog Keypad Ladder | `A0` | — |

## Key Features

* **Dual-Point Wireless Telemetry:** Polls local and remote DHT22 sensors and aggregates readings on the Master node via lightweight HTTP GET requests (`/update?temp=XX.XX&hum=YY.YY`).
* **Real-Time Local & Web Monitoring:** Displays live readings from both the Master (`M:`) and Slave (`S:`) nodes on the 16×2 LCD screen and serves a status overview page on HTTP port `80`.
* **On-Device Threshold Filtering:** Uses the LCD shield pushbuttons (`UP`/`DOWN` for temperature in `0.1 °C` steps, `RIGHT`/`LEFT` for humidity in `1.0 %` steps) to adjust sensitivity thresholds (`tempThreshold`, `humThreshold`). Serial logging is triggered only when environmental fluctuations exceed these thresholds, minimizing redundant data during steady-state conditions.
* **NTP Time Sync & Automatic DST:** Synchronizes time via `pool.ntp.org` and dynamically switches between CET (`UTC+1`) and CEST (`UTC+2`) based on the European Union Daylight Saving Time schedule (last Sunday of March / October).
* **CSV Data Archiving:** Streams semicolon-delimited telemetry over UART (`9600 baud`) ready for direct capture in **CoolTermWin** or post-processing in Python/MATLAB.

### Sample Serial CSV Output

```csv
timestamp;label;measurement_id;temp_uno;hum_uno;temp_nano;hum_nano
11:38:13;measurement;0;22.80;51.60;21.20;56.40
11:38:18;measurement;1;22.90;52.20;21.40;56.70
11:38:23;measurement;2;22.90;52.90;21.50;56.80
```

## Repository Structure

```text
├── arduino_uno_master/
│   └── arduino_uno_master.ino     # Master firmware (HTTP server, LCD UI, NTP sync, threshold filter, CSV logger)
├── arduino_nano_slave/
│   └── arduino_nano_slave.ino     # Slave firmware (DHT22 polling & HTTP telemetry transmission)
└── README.md
```

## Getting Started

### 1. Required Arduino Libraries

Install the following libraries via the **Arduino IDE Library Manager**:
* `DHT sensor library` by Adafruit (plus `Adafruit Unified Sensor`)
* `NTPClient` by Fabrice Weinberg
* `LiquidCrystal` (built-in)
* `WiFiS3` (included with the *Arduino UNO R4 Boards* core)

### 2. Deployment Steps

1. **Flash the Master Node:** Open `arduino_uno_master/arduino_uno_master.ino`, set `wifiSsid` (and uncomment `wifiPass` if your Wi-Fi network requires a password), and upload to the **Arduino UNO R4 WiFi**.
2. **Retrieve Master IP:** Open the Serial Monitor at `9600 baud` and note the assigned local IP address (e.g., `192.168.0.104`).
3. **Flash the Slave Node:** Open `arduino_nano_slave/arduino_nano_slave.ino`, update `WIFI_SSID` and `MASTER_HOST_IP` with the Master's IP address, and upload to the **Arduino NANO ESP32**.
4. **Start Logging:** Connect the Master node to a PC and record the incoming Serial stream using **CoolTermWin** (or any serial terminal) saved as a `.csv` file.
