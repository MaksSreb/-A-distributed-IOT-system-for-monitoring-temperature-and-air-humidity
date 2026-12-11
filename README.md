Distributed IoT System for Temperature and Air Humidity Monitoring

An engineering thesis project developed at the Faculty of Electronics, Telecommunications and Informatics, Gdańsk University of Technology (Field of study: Electronics and Telecommunications, Specialization: Optoelectronics).

Project Overview

The goal of this project was to design and implement a wireless, distributed IoT measurement system to monitor environmental conditions at the Laboratory for the Synthesis of Innovative Materials and Elements. The system measures ambient temperature and relative humidity at two independent points and logs the timestamped data to a personal computer.

System Architecture & Hardware

The system consists of two measurement nodes communicating wirelessly over a local Wi-Fi network using a host–client architecture:
• Main Node (Host): Arduino UNO R4 WiFi (featuring the ESP32-S3 module)
• Secondary Node (Client): Arduino NANO ESP32 (or Arduino NANO 33 IoT)
• Sensors: 2x DHT22 temperature and humidity sensor modules (connected to digital pin D2)
• User Interface: DFRobot LCD Keypad Shield v1.1 (16x2 character LCD display with 5 programmable pushbuttons)
• Enclosures: Custom protective cases designed in Autodesk Fusion 360 and 3D printed

Key Features

• Wireless Data Transmission: Reads temperature and humidity from two independent DHT22 sensors and transmits measurements from the client node to the host over Wi-Fi.
• Real-Time Monitoring: Displays live readings from both nodes alongside the current time (synchronized via NTP with automatic daylight saving time adjustment) on the LCD screen.
• Threshold-Based Data Filtering: Serial transmission and logging are triggered only when temperature or humidity fluctuations exceed user-defined sensitivity thresholds (czuloscT, czuloscH), minimizing redundant data during stable conditions.
• On-Device Configuration: Allows real-time adjustment of measurement sensitivity thresholds using the physical buttons on the LCD shield.
• Data Archiving: Streams formatted CSV measurements via UART/Serial to a PC for long-term logging (tested with CoolTermWin).

Repository Structure

• /Arduino_UNO_Host – Source code for the main node (Wi-Fi host, LCD & keypad handling, NTP time sync, threshold logic, and serial output)
• /Arduino_NANO_Client – Source code for the secondary node (DHT22 sensor polling and Wi-Fi data transmission)
