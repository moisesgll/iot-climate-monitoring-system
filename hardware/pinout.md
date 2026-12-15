
# Hardware Connections

## Main Controller: ESP32-S3 DevKitC-1

| Component | GPIO | Signal Type |
|---|---:|---|
| DHT22 | GPIO 4 | Digital |
| YG1006 | GPIO 5 | Digital Input |
| MQ-2 | GPIO 6 | Analog Input (ADC) |
| MOSFET SW-M221 | GPIO 7 | PWM Output |
| Active Buzzer | GPIO 8 | Digital Output |

## Auxiliary Infrared Emitter Circuit

The infrared emitter is controlled by a separate Arduino program.

| Component | Arduino Pin |
|---|---:|
| Infrared LED | Digital Pin 3 |
| Push Button | Digital Pin 2 |

The infrared emitter generates a 38 kHz signal to test the YG1006 sensor.

## Additional Hardware

- 5V DC ventilation fan.
- SW-M221 MOSFET module.
- Two 10 kΩ resistors used as a voltage divider for the MQ-2 analog output.
- Common ground between the connected circuits.
