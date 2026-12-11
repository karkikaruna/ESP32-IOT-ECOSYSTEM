# ESP32 IoT Ecosystem

This repository contains three ESP32-based IoT projects. The projects explore sensor monitoring, wireless communication between microcontrollers, and distributed IoT systems using MQTT.

Each project focuses on a different approach to collecting, transmitting, processing, and displaying sensor data.

## Projects Overview

| Project | Description | Main Technology |
|---|---|---|
| Project 1 | Single ESP32 sensor monitoring dashboard | ESP32, Wi-Fi, Web Server |
| Project 2 | Wireless communication between two ESP32 boards | ESP-NOW |
| Project 3 | Multi-device IoT swarm system | ESP32, MQTT, Mosquitto |

---

# Project 1: ESP32-Based Sensor Monitoring Dashboard

## Overview

The first project focuses on building a sensor monitoring system using a single ESP32. The ESP32 interfaces with multiple sensors, collects their readings, and displays the information through a web-based dashboard.

The dashboard is hosted directly on the ESP32, allowing users to access sensor readings through a local Wi-Fi network without requiring an internet connection.

The system also includes support for connecting to an existing Wi-Fi network, providing a foundation for internet-based monitoring.

## Sensors

The project supports the following sensors:

- DHT11: Measures temperature and humidity.
- IR Sensor: Detects nearby obstacles.
- Gas Sensor: Monitors gas levels.
- BMP280: Measures temperature and atmospheric pressure.
- Soil Moisture Sensor: Measures the moisture level in soil.

## Features

- Real-time sensor monitoring.
- Web-based dashboard hosted on the ESP32.
- Local access through the ESP32 Wi-Fi access point.
- Optional connection to an existing Wi-Fi network.
- Individual sensor testing modes.
- Combined testing mode for multiple sensors.
- Stores previous sensor readings using ESP32 Preferences.

## How It Works

1. The sensors are connected to the ESP32.
2. The ESP32 reads and processes the sensor values.
3. The web server provides the dashboard and sensor data.
4. Users connect to the ESP32 network and open the dashboard in a browser.
5. The dashboard periodically requests updated sensor readings.

## Setup

1. Open the Project1 folder in PlatformIO.
2. Connect the required sensors to the ESP32.
3. Configure the sensor testing mode in `sensordashboard.cpp`.
4. Build and upload the program.
5. Connect to the ESP32 access point.

Default Wi-Fi credentials:

```text
SSID: week3dash
Password: 12345678
```

6. Open the following address in your browser:

```text
http://192.168.4.1
```

To use an existing Wi-Fi network, configure the `WIFI_SSID` and `WIFI_PASSWORD` variables in the source code.

**Note:** Local dashboard access works without internet. Internet-based access from outside the local network requires additional networking or cloud integration.

---

# Project 2: ESP32-to-ESP32 Wireless Sensor Communication

## Overview

The second project explores direct wireless communication between two ESP32 boards.

Instead of connecting all sensors to one ESP32, this project separates data collection and data monitoring into two devices.

The first ESP32 acts as the transmitter. It collects sensor readings and sends them wirelessly to the second ESP32 using ESP-NOW.

The receiving ESP32 processes the incoming data and hosts a web-based dashboard where users can monitor the transmitted sensor information.

## System Architecture

**Transmitter ESP32**

- Interfaces with the connected sensors.
- Collects sensor readings.
- Organizes the readings into a structured data packet.
- Transmits the packet using ESP-NOW.
- Maintains a sequence number for transmitted packets.

**Receiver ESP32**

- Receives data packets from the transmitter.
- Processes the received sensor information.
- Tracks received packets and communication status.
- Hosts a web dashboard.
- Displays the latest available sensor readings.

## Sensors

The current transmitter implementation uses:

- IR Sensor: Obstacle detection.
- BMP280: Temperature and atmospheric pressure measurements.

The data packet also contains fields for DHT11, gas, and soil moisture readings, which are reserved for future sensor integration.

## Features

- Direct communication between two ESP32 boards.
- ESP-NOW wireless communication.
- No MQTT broker required.
- No external Wi-Fi router required for ESP-NOW communication.
- Structured sensor data transmission.
- Packet sequence tracking.
- Receiver-side web dashboard.
- Wireless data monitoring without an internet connection.

## How It Works

1. The transmitter initializes the connected sensors.
2. It reads the sensor values at regular intervals.
3. The readings are organized into a data packet.
4. ESP-NOW sends the packet to the receiver.
5. The receiver processes the packet and updates its stored sensor readings.
6. Users access the receiver's web dashboard to view the latest data.

## Setup

1. Open the `Project2` folder.
2. Upload `transmitter.cpp` to the first ESP32.
3. Upload `receiver.cpp` to the second ESP32.
4. Configure the receiver's MAC address in the transmitter code:

```cpp
const char* RECEIVER_MAC_ADDRESS = "YOUR_RECEIVER_MAC";
```

5. Make sure both ESP32 boards use the same Wi-Fi channel.
6. Power on both devices.

The receiver creates a Wi-Fi access point.

Default credentials:

```text
SSID: ESP32_SENSOR_MONITOR
Password: 12345678
```

7. Connect your laptop or phone to the receiver's Wi-Fi network.
8. Open:

```text
http://192.168.4.1
```

The dashboard will display the sensor information received from the transmitter.

**Note:** The current implementation supports local monitoring. Internet-based dashboard access is not yet implemented. ESP-NOW handles communication between the two ESP32 boards independently of the dashboard connection.

---

# Project 3: ESP32-Based Swarm IoT System Using Master-Slave Architecture

## Overview

The third project focuses on building a distributed IoT system using multiple ESP32 boards.

Unlike the previous projects, where one ESP32 handles sensor collection or communication, this project distributes responsibilities across multiple devices.

The system follows a master-slave architecture in which individual ESP32 boards perform specific tasks and communicate through an MQTT broker.

A master ESP32 receives information from slave devices, monitors their status, processes sensor data, and sends commands when required.

This approach demonstrates the basic concepts of swarm IoT systems, where multiple connected devices exchange information and work together.

## System Architecture

The system currently includes the following device roles:

### 1. Master ESP32

- Connects to the MQTT broker.
- Receives sensor readings from slave devices.
- Monitors the status of connected nodes.
- Checks gas sensor readings against a configured threshold.
- Sends commands to the LED slave.
- Monitors device heartbeats.

### 2. Gas Sensor Slave

- Reads gas sensor values.
- Publishes sensor readings through MQTT.
- Sends periodic heartbeat messages.
- Reports its connection status.

### 3. DHT11 Slave

- Reads temperature and humidity.
- Publishes sensor information through MQTT.
- Sends periodic heartbeat messages.
- Reports its connection status.

### 4. LED Slave

- Receives commands from the master.
- Controls the connected LED.
- Publishes its connection status.
- Sends periodic heartbeat messages.

## Communication Technology

The project uses MQTT (Message Queuing Telemetry Transport) for communication between ESP32 devices.

Mosquitto acts as the MQTT broker. Instead of communicating directly with each other, the ESP32 devices publish and subscribe to predefined topics through the broker.

This makes it easier to add more devices and distribute responsibilities across the network.

## Features

- Multiple ESP32 devices working together.
- MQTT-based communication.
- Master-slave device architecture.
- Real-time sensor data exchange.
- Gas sensor monitoring.
- Remote LED control.
- Device online and offline monitoring.
- Heartbeat-based device monitoring.
- MQTT Last Will and Testament for connection status.
- Gas threshold detection and alert generation.
- Python-based monitoring interface.

## MQTT Topics

The devices communicate using the following MQTT topics:

| Topic | Purpose |
|---|---|
| `swarm/gas/data` | Gas sensor readings |
| `swarm/dht/data` | Temperature and humidity readings |
| `swarm/command/led` | Commands sent to the LED device |
| `swarm/status/led` | LED device connection status |
| `swarm/status/gas` | Gas device connection status |
| `swarm/status/dht` | DHT device connection status |
| `swarm/heartbeat/led` | LED device heartbeat |
| `swarm/heartbeat/gas` | Gas device heartbeat |
| `swarm/heartbeat/dht` | DHT device heartbeat |
| `swarm/alarm` | Gas alarm information |

## How It Works

1. The MQTT broker runs on a computer connected to the local network.
2. Each ESP32 connects to the Wi-Fi network and establishes an MQTT connection.
3. Slave devices collect sensor readings and publish them to their respective topics.
4. The master subscribes to the required topics and receives the published information.
5. The master monitors the connected devices through status and heartbeat messages.
6. When the gas reading exceeds the configured threshold, the master generates an alert and can send a command to the LED slave.
7. A Python application can also subscribe to MQTT topics and display incoming sensor readings and device statuses.

## MQTT Broker Setup

The project uses Mosquitto as its MQTT broker.

On Ubuntu, install Mosquitto using:

```bash
sudo apt update
sudo apt install mosquitto mosquitto-clients
```

Enable and start the broker:

```bash
sudo systemctl enable mosquitto
sudo systemctl start mosquitto
```

Check whether the broker is running:

```bash
sudo systemctl status mosquitto
```

Configure Mosquitto to accept connections from other devices on the local network.

For a basic testing setup, create a configuration file:

```bash
sudo nano /etc/mosquitto/conf.d/esp32.conf
```

Add:

```conf
listener 1883
allow_anonymous true
```

Restart the broker:

```bash
sudo systemctl restart mosquitto
```

If UFW is enabled, allow MQTT traffic:

```bash
sudo ufw allow 1883/tcp
```

Find the computer's local IP address:

```bash
hostname -I
```

Use this IP address as the MQTT broker address in the ESP32 and Python configurations.

**Note:** Anonymous access is intended only for controlled local testing. Use authentication and appropriate firewall restrictions outside a trusted testing environment.

## Configuring the ESP32 Devices

Open the source file:

```text
Project3/Gas-alerting-system/gas-alar-broker.cpp
```

Configure the Wi-Fi and MQTT settings:

```cpp
const char* WIFI_SSID = "YOUR_WIFI_NAME";
const char* WIFI_PASSWORD = "YOUR_WIFI_PASSWORD";

const char* MQTT_BROKER_IP = "YOUR_LAPTOP_IP";
const uint16_t MQTT_PORT = 1883;
```

Select the device role before uploading:

```cpp
#define ROLE_MASTER 1
#define ROLE_LED    2
#define ROLE_GAS    3
#define ROLE_DHT    4
```

For example, to configure the master:

```cpp
#define DEVICE_ROLE ROLE_MASTER
```

Change the selected role before uploading the program to each ESP32.

All devices must use the same Wi-Fi network and MQTT broker address.

## Python MQTT Monitoring

The repository also includes a Python-based monitoring application.

It subscribes to MQTT topics and displays:

- Gas sensor readings.
- Temperature and humidity.
- LED device status.
- Gas device status.
- DHT device status.
- Heartbeat information.
- Gas alert notifications.

Navigate to:

```bash
cd Project3/Gas-alerting-system
```

Install the required library:

```bash
pip install paho-mqtt
```

Update the broker IP in `main.py` to match the computer running Mosquitto.

Run the application:

```bash
python main.py
```

## Gas Alert and WhatsApp Automation

The gas monitoring system also includes an alert mechanism.

When the received gas sensor reading exceeds the configured threshold, the Python application triggers a gas emergency notification.

The `wapp.py` script contains additional WhatsApp desktop automation functionality for initiating an audio call.

This functionality requires WhatsApp Desktop to be installed and logged in. It also depends on the desktop interface and configured button images.

The gas alert threshold should be adjusted according to the sensor calibration and actual readings.

## Additional MQTT Web Dashboard

The `Project3/dashboard` directory contains a separate web-based MQTT monitoring dashboard.

It uses Flask and MQTT to receive sensor information and display node status through a browser.

The dashboard is designed around node-based telemetry topics:

```text
swarm/node/{id}/telemetry
swarm/node/{id}/status
```

### Features

- Web-based monitoring interface.
- MQTT-based sensor data reception.
- Node-wise sensor information.
- Online and offline node monitoring.
- Automatic dashboard updates.
- Flask-based backend.

### Setup

Navigate to the dashboard directory:

```bash
cd Project3/dashboard
```

Install the dependencies:

```bash
pip install -r requirements.txt
```

Update the MQTT broker IP in `app.py`:

```python
MQTT_BROKER = "YOUR_LAPTOP_IP"
MQTT_PORT = 1883
```

Start the application:

```bash
python app.py
```

Open the dashboard:

```text
http://localhost:5000
```

Other devices on the same network can access it using:

```text
http://YOUR_LAPTOP_IP:5000
```

**Note:** The node-based web dashboard uses a separate MQTT topic structure from the gas alerting implementation. The two implementations currently operate independently and require compatible ESP32 publishers to exchange data.

---

# Hardware Requirements

The hardware requirements depend on the project being implemented.

| Component | Application |
|---|---|
| ESP32 Development Board | Main controller and communication device |
| DHT11 | Temperature and humidity monitoring |
| IR Sensor | Obstacle detection |
| Gas Sensor | Gas level monitoring |
| BMP280 | Temperature and pressure monitoring |
| Soil Moisture Sensor | Soil moisture monitoring |
| LED | Output and alert indication |
| Breadboard | Circuit prototyping |
| Jumper Wires | Hardware connections |

For Project 2, two ESP32 boards are required.

For Project 3, multiple ESP32 boards are required depending on the selected device roles.

# Software and Tools

- Arduino IDE
- PlatformIO
- ESP32 Arduino Framework
- Python 3
- Mosquitto MQTT Broker
- Flask
- Paho MQTT
- Web Browser

# Repository Structure

```text
ESP32-IOT-ECOSYSTEM/
│
├── Project1/
│   ├── sensordashboard.cpp
│   └── webpage.h
│
├── Project2/
│   ├── transmitter.cpp
│   └── receiver.cpp
│
└── Project3/
    │
    ├── Gas-alerting-system/
    │   ├── gas-alar-broker.cpp
    │   ├── main.py
    │   ├── wapp.py
    │   ├── call_button.png
    │   └── video_button.png
    │
    ├── dashboard/
    │   ├── app.py
    │   ├── index.html
    │   └── requirements.txt
    │
    └── master-slave.cpp
```

# Notes

- Configure Wi-Fi credentials and IP addresses before uploading the programs.
- Make sure the required libraries are installed.
- For Project 2, use the correct receiver MAC address.
- For Project 3, make sure all ESP32 devices can reach the MQTT broker.
- Keep the MQTT broker running while testing the MQTT-based projects.
- Sensor thresholds may need adjustment depending on the hardware.
- The two MQTT implementations in Project 3 use different topic structures and are maintained separately.

