IoT Climate Monitoring and Control System
An ESP32-S3-based IoT prototype for environmental monitoring, automatic ventilation control, and real-time alerts. The system measures temperature and relative humidity, monitors gas and smoke levels, detects infrared radiation with a YG1006 sensor, controls a 5 V DC fan and an active buzzer, and transmits telemetry over Wi-Fi using MQTT.

Author: Moisés Gallardo
Project Demonstration

Watch the full project demonstration on YouTube
[![IoT Climate Monitoring System](media/video-thumbnail.jpg.png)](https://youtu.be/54S3yAZ5cBY)

[Watch the full project demonstration on YouTube](https://youtu.be/54S3yAZ5cBY)

The video presents the physical prototype, its sensors and actuators, the tested operating conditions, MQTT communication, and the Node-RED dashboard.
Project Overview
![Complete IoT prototype](media/project-overview.jpg.jpeg)
The ESP32-S3 DevKitC-1 is the main controller. It periodically reads the sensors, evaluates the configured conditions, controls a 5 V DC fan and an active buzzer, and publishes telemetry over Wi-Fi using MQTT.

An Eclipse Mosquitto broker receives the MQTT messages. Node-RED subscribes to the telemetry topic, processes the JSON payload, and updates a FlowFuse Dashboard with measurement gauges and system-status indicators.
Main Features
- Temperature and relative-humidity monitoring with a DHT22 sensor.
- Gas and smoke indication using an MQ-2 sensor.
- Infrared detection using a YG1006 sensor.
- Automatic fan control using PWM and a MOSFET module.
- Audible alerts with different patterns and priority levels.
- Wi-Fi connectivity and MQTT telemetry publishing.
- Automatic Wi-Fi and MQTT reconnection handling.
- Real-time visualization through Node-RED and FlowFuse Dashboard.
- An auxiliary Arduino-based infrared emitter circuit for testing the YG1006 sensor.
System Architecture
The system is organized into four stages: data acquisition, local processing and control, IoT communication, and dashboard visualization.
```mermaid
flowchart LR
    A[DHT22] --> E[ESP32-S3]
    B[MQ-2] --> E
    C[YG1006] --> E
    E --> F[MOSFET + 5V Fan]
    E --> G[Active Buzzer]
    E -->|Wi-Fi / MQTT| H[Mosquitto Broker]
    H -->|MQTT subscription| I[Node-RED]
    I --> J[FlowFuse Dashboard]
```
Telemetry path: ESP32-S3 → Wi-Fi → MQTT (Mosquitto) → Node-RED → FlowFuse Dashboard.
Hardware Components
Component	Purpose
ESP32-S3 DevKitC-1	Main microcontroller and communication interface
DHT22	Temperature and relative-humidity measurement
MQ-2	Gas and smoke indication through an analog output
YG1006	Infrared detection through a digital output
SW-M221 MOSFET module	Electronic switching and PWM control of the fan
5 V DC fan	Ventilation actuator
Active buzzer	Audible alerts
Auxiliary Arduino board and IR emitter	Infrared stimulus for YG1006 testing
The MQ-2 module is powered at 5 V. Its analog output is connected to the ESP32-S3 ADC through a voltage divider made with two 10 kΩ resistors. This reduces the signal voltage before it reaches the microcontroller input. The firmware reconstructs the MQ-2 module's analog output voltage for telemetry.
Hardware Implementation
ESP32-S3 Controller and Sensor Connections
![ESP32-S3 implementation](media/esp32-implementation.jpg.jpeg)
The ESP32-S3 performs sensor acquisition, decision logic, fan and buzzer control, and MQTT communication.

Auxiliary Arduino Infrared Test Circuit
![Arduino infrared emitter test circuit](media/arduino-ir-test.jpg.jpeg)
A separate Arduino-based test circuit drives an infrared emitter at 38 kHz using a push button. It is used as a test stimulus for the YG1006 sensor; it is not part of the ESP32-S3 firmware or the system's normal operating architecture.

Hardware Pin Configuration
The connection reference is available in [pinout.md](hardware/pinout.md).
ESP32-S3
Component	ESP32-S3 GPIO	Signal
DHT22	GPIO 4	Digital data
YG1006	GPIO 5	Digital input (active LOW)
MQ-2	GPIO 6	Analog input (ADC)
MOSFET module	GPIO 7	PWM output
Active buzzer	GPIO 8	Digital output
Auxiliary Infrared Test Circuit
Component	Arduino pin	Function
IR emitter	Pin 3	38 kHz output using tone()
Push button	Pin 2	Toggle input using INPUT_PULLUP
The auxiliary infrared test program is uploaded separately from the ESP32-S3 firmware.
System Operation
Automatic Ventilation Control
The fan is controlled according to the temperature measured by the DHT22.
Measured temperature	Fan command
Below 25 °C	OFF (0% PWM)
From 25 °C to below 30 °C	Approximately 50% PWM (value 128/255)
30 °C or higher	100% PWM (value 255/255)
The PWM signal uses a frequency of 1 kHz and an 8-bit resolution. When the fan starts from rest, the firmware applies a 600 ms startup boost at full PWM before switching to the requested speed. If the DHT22 reading is invalid, the fan command is set to OFF.
Temperature and Relative-Humidity Monitoring
The DHT22 is read every 2.5 seconds. The firmware evaluates a high-humidity condition when relative humidity is at or above 60% RH. This condition activates the corresponding periodic buzzer alert.
MQ-2 Gas and Smoke Indication
The MQ-2 measurement process has two initial stages:
1. Warm-up: 60 seconds after system startup.
2. Reference calibration: an 8-second sampling period, with samples taken every 200 ms to calculate the initial reference value.
During normal operation, the firmware averages 10 analog readings. The detection logic uses two thresholds relative to the calibration reference:
- Alert activation: reference + 300 ADC counts.
- Alert deactivation: reference + 180 ADC counts.
This hysteresis helps prevent repeated alert toggling when the reading fluctuates near the threshold. The MQ-2 provides a relative indication; this implementation does not calculate a calibrated gas concentration in ppm.
YG1006 Infrared Detection
The YG1006 digital output is read by the ESP32-S3. A LOW logic level is interpreted by the firmware as an infrared detection event and activates the highest-priority buzzer alert.

The sensor responds to infrared radiation and does not uniquely identify fire. The auxiliary infrared emitter is used to test the sensor response under controlled conditions.
Audible Alerts and Priority
The active buzzer uses different timing patterns for the detected conditions.
Condition	Buzzer pattern	Priority
YG1006 infrared detection	Continuous sound	1 (highest)
MQ-2 gas/smoke alert	250 ms every 2 seconds	2
Relative humidity at or above 60% RH	250 ms every 5 seconds	3
Only the highest-priority active alert is reproduced at a time.
MQTT Communication
The ESP32-S3 connects to the local Wi-Fi network and publishes a JSON telemetry message to an Eclipse Mosquitto MQTT broker.
Parameter	Configuration
Communication	Wi-Fi and MQTT
Broker	Eclipse Mosquitto
Broker port	1883
Topic	climatizacion/telemetria
Publishing interval	2 seconds
Payload format	JSON
The firmware includes Wi-Fi and MQTT reconnection handling. The broker address and credentials must be configured for the local network where the prototype is deployed.
Telemetry Payload
The published JSON includes the following fields:
Field	Description
temperatura	DHT22 temperature measurement
humedad	DHT22 relative-humidity measurement
dht_ok	Indicates whether the DHT22 reading is valid
mq2_adc	MQ-2 analog-to-digital reading
mq2_voltaje	Reconstructed MQ-2 analog output voltage
mq2_listo	Indicates whether MQ-2 warm-up and calibration are complete
mq2_alerta	MQ-2 gas/smoke alert state
flama	YG1006 infrared detection state
humedad_alta	High-relative-humidity state
ventilador_pct	Fan PWM command represented as a percentage
buzzer	Active-buzzer state
Example payload (illustrative values):
{
  "temperatura": 27.4,
  "humedad": 62.1,
  "dht_ok": true,
  "mq2_adc": 1200,
  "mq2_voltaje": 1.93,
  "mq2_listo": true,
  "mq2_alerta": false,
  "flama": false,
  "humedad_alta": true,
  "ventilador_pct": 50,
  "buzzer": true
}
Node-RED Dashboard
Node-RED subscribes to climatizacion/telemetria through an MQTT input node configured to parse JSON. A Function node validates the received payload and separates the information into nine outputs for the dashboard.

The dashboard includes five gauges:
- Temperature (°C)
- Relative humidity (%)
- MQ-2 ADC reading
- MQ-2 output voltage (V)
- Fan command (%)
It also includes four text indicators:
- Infrared detection status
- MQ-2 gas/smoke status
- High-humidity status
- Buzzer status
A Debug node is connected to the MQTT input to inspect incoming messages during testing.

The exported flow is available in [flows.json](node-red/flows.json). The MQTT broker connection is intentionally left unconfigured in the exported file. After importing the flow, configure the MQTT broker node with the address, port, and authentication details for your own Mosquitto instance, then assign that broker configuration to the MQTT input node.
Dashboard Gauge Configuration
The gauge color segments provide visual reference levels. For the MQ-2 ADC gauge, the displayed color segments are not the firmware's actual gas-detection thresholds, which are calculated relative to the startup calibration reference.
Gauge	Display range	Color segment thresholds
Temperature	0–50 °C	25 °C and 30 °C
Relative humidity	0–100%	30% and 60%
MQ-2 ADC	0–4095	1500 and 2500 ADC counts
MQ-2 voltage	0–5 V	2 V and 3.3 V
Fan command	0–100%	50% and 100%
Software and Libraries
- Arduino IDE
- C++ with Arduino framework
- Arduino-ESP32 Core 3.x
- DHT sensor library
- PubSubClient MQTT library
- ESP32 Wi-Fi library
- Eclipse Mosquitto MQTT broker
- Node.js
- Node-RED
- FlowFuse Dashboard (@flowfuse/node-red-dashboard)
Repository Structure
.
├── README.md
├── .gitignore
├── firmware/
│   └── climate_iot/
│       ├── climate_iot.ino
│       └── secrets.example.h
├── tools/
│   └── ir_emitter_test/
│       └── ir_emitter_test.ino
├── hardware/
│   └── pinout.md
├── node-red/
│   └── flows.json
└── media/
    ├── project-overview.jpg.jpeg
    ├── esp32-implementation.jpg.jpeg
    └── arduino-ir-test.jpg.jpeg
Installation and Setup
1. Prepare the ESP32-S3 Firmware
1. Install Arduino IDE and the ESP32 board support package.
2. Install the DHT sensor library and PubSubClient.
3. Copy secrets.example.h to a new file named secrets.h in the firmware/climate_iot/ sketch folder.
4. Enter the local Wi-Fi and MQTT settings in secrets.h.
5. Make sure climate_iot.ino includes #include "secrets.h" and that the original hard-coded Wi-Fi/MQTT declarations have been removed.
6. Select the ESP32-S3 DevKitC-1 board and the correct upload port.
7. Upload climate_iot.ino to the ESP32-S3.
2. Configure the MQTT Broker
1. Install and run Eclipse Mosquitto on a computer in the same local network as the ESP32-S3.
2. Configure the broker address, port, username, and password.
3. Make sure the local firewall allows the required MQTT connection.
4. Use the same broker settings in the ESP32-S3 firmware and the Node-RED MQTT broker configuration.
3. Import the Node-RED Flow
1. Install Node-RED and the FlowFuse Dashboard package (@flowfuse/node-red-dashboard).
2. Import node-red/flows.json through the Node-RED Import menu.
3. Open the MQTT input node's broker configuration and create or select a broker configuration for your Mosquitto instance.
4. Configure the broker address, port, and authentication details.
5. Deploy the flow and open the dashboard.
4. Run the Auxiliary Infrared Test
Upload tools/ir_emitter_test/ir_emitter_test.ino separately to the Arduino board used for the infrared test circuit. Press the button to toggle the 38 kHz IR emitter on and off while observing the YG1006 response.
Configuration and Security Notes
- Do not commit secrets.h or any file containing real Wi-Fi or MQTT credentials. The repository should contain only secrets.example.h.
- The .gitignore file should include **/secrets.h.
- The exported node-red/flows.json intentionally omits the MQTT broker configuration. Configure the actual broker connection after importing the flow.
- The dashboard gauge ranges and color thresholds are visual references. The firmware's operating settings are: fan medium speed at approximately 50%, high humidity at 60% RH, and reconstructed MQ-2 output voltage represented on a 0–5 V scale.
- The MQTT configuration uses port 1883 without TLS encryption. Use encrypted communication and appropriate network security controls for deployments beyond a controlled local network.
Limitations and Future Improvements
- The MQ-2 is used for relative gas/smoke indication and is not a calibrated ppm measurement device in this implementation.
- The YG1006 responds to infrared radiation and may react to sources other than actual flames.
- The dashboard depends on the availability of the local MQTT broker, Node-RED instance, and network connection.
- MQTT communication is configured on port 1883 without TLS encryption.
- This prototype is intended for educational, monitoring, and demonstration purposes. It is not a certified fire-detection, gas-detection, or life-safety system.
Possible future improvements include historical data storage, remote notifications, configurable thresholds through the dashboard, and encrypted MQTT communication.
Author
Moisés Gallardo
License
No open-source license is provided in this repository at this time. All rights remain with the author.
