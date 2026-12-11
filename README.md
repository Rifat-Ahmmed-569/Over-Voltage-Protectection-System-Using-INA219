# DC Over-Voltage Protection System Using INA219

<img width="2000" height="1414" alt="Robotics   IoT project service flyer (1)" src="https://github.com/user-attachments/assets/9c387457-343c-4d9b-b68a-c0a2af8659b5" />


An Arduino UNO-based intelligent DC power protection system designed to monitor voltage, current, power consumption, and temperature in real time. The system automatically disconnects the power supply and load when abnormal electrical or thermal conditions are detected.

The project uses an INA219 current and voltage sensor, a 10K NTC thermistor, two relay/SSR output channels, an OLED display, a buzzer, and an LED indicator bar to provide real-time monitoring and automatic protection.

## Project Overview

The system continuously monitors the electrical and thermal conditions of a DC power supply. When voltage, current, or temperature exceeds predefined safety thresholds, the controller activates the protection mechanism and disconnects the corresponding outputs.

It also includes a startup animation, sensor stabilization, warning indicators, fault detection, and automatic recovery functionality.

## Key Features

- **Real-Time Voltage Monitoring:** Measures DC input voltage using the INA219.
- **Current Monitoring:** Measures load current in milliamperes.
- **Power Monitoring:** Calculates and displays power consumption.
- **Temperature Monitoring:** Uses a 10K NTC thermistor to monitor temperature.
- **Over-Voltage Protection:** Disconnects outputs when voltage reaches the configured threshold.
- **Over-Current Protection:** Detects excessive current and activates protection.
- **Over-Temperature Protection:** Disconnects outputs when temperature becomes unsafe.
- **Dual Output Control:** Independently controls two relay/SSR channels.
- **Sequential Output Activation:** Introduces a delay between activating the two outputs.
- **OLED Monitoring:** Displays live measurements and system status.
- **LED Status Indicators:** Displays operating conditions through a six-LED indicator bar.
- **Audible Alerts:** Uses a buzzer for warning and fault notifications.
- **Startup Animation:** Includes an animated boot sequence with LED effects and sound.
- **Automatic Recovery:** Restores outputs after monitored conditions remain within safe limits for the configured recovery period.
- **Fail-Safe Initialization:** Keeps outputs OFF if the INA219 sensor cannot be initialized.

## Hardware Components

| Component | Purpose |
|---|---|
| Arduino UNO | Main microcontroller |
| INA219 | Voltage, current, and power monitoring |
| 10K NTC Thermistor | Temperature monitoring |
| 10K Resistor | Thermistor voltage divider |
| 2-Channel 5V SSR/Relay Module | Dual output control |
| SH1106 128×64 OLED | Real-time monitoring |
| Active Buzzer | Audible warnings |
| 6 LEDs | System status indication |
| Resistors | LED current limiting |
| DC Power Supply | Input power source |

## Pin Configuration

| Component | Arduino UNO Pin |
|---|---|
| INA219 SDA | A4 |
| INA219 SCL | A5 |
| NTC Thermistor | A2 |
| Relay/SSR Channel 1 | A0 |
| Relay/SSR Channel 2 | A1 |
| Active Buzzer | A3 |
| LED 1 | D2 |
| LED 2 | D3 |
| LED 3 | D4 |
| LED 4 | D5 |
| LED 5 | D6 |
| LED 6 | D7 |
| OLED CS | D10 |
| OLED DC | D9 |
| OLED RESET | D8 |
| OLED SCK | D13 |
| OLED MOSI | D11 |

## Protection Thresholds

The following values are configured in firmware and can be modified according to the intended application.

| Parameter | Warning Threshold | Protection Threshold | Recovery Threshold |
|---|---:|---:|---:|
| Voltage | 13.8V | 14.5V | 13.0V |
| Current | 1500mA | 1800mA | Below 1500mA |
| Temperature | 55°C | 70°C | 55°C |

**Note:** These are the current firmware settings, not universal safety ratings. Adjust them according to the power supply, load, wiring, sensor calibration, and component specifications.

## System Operating Logic

The firmware uses a state-based protection architecture.

### 1. Startup State
- Both outputs remain OFF.
- OLED startup animation runs.
- INA219 initializes.
- Sensors are sampled and stabilized.
- The system waits for a stable input voltage.

### 2. Normal State
- Continuously monitors voltage, current, and temperature.
- Updates the OLED display.
- Controls the LED bar according to the input voltage.
- Keeps the buzzer OFF.
- Activates the two outputs sequentially.

### 3. Warning State
- Activates when voltage, current, or temperature reaches its warning threshold.
- Displays a warning message.
- Produces intermittent buzzer alerts.
- Changes the LED indicator pattern.

### 4. Fault State
- Activates when a protection threshold is exceeded.
- Immediately commands both outputs OFF.
- Activates the buzzer and fault LED pattern.
- Displays the detected fault information.
- Tracks the total number of protection events.

### 5. Automatic Recovery
- Checks whether all monitored parameters have returned to safe limits.
- Requires the conditions to remain safe for the configured recovery period.
- Restores the system and activates the outputs sequentially.

## Firmware Architecture

The firmware is organized into functional modules:

| Function | Responsibility |
|---|---|
| `readSensors()` | Reads INA219 and thermistor measurements |
| `readTemperatureC()` | Calculates temperature using the Beta equation |
| `evaluateTrips()` | Checks protection thresholds |
| `runProtection()` | Executes the state-based protection logic |
| `outputsOff()` | Disconnects both outputs |
| `outputsOnSequenced()` | Activates outputs with a time delay |
| `serviceOutputs()` | Manages delayed output activation |
| `updateIndicators()` | Controls LEDs and buzzer |
| `drawDisplay()` | Updates OLED information |
| `bootAnimation()` | Runs the startup animation |
| `printSerial()` | Sends diagnostic information over serial |

## Software Requirements

- Arduino IDE or PlatformIO
- Arduino UNO board support
- Adafruit INA219 Library
- U8g2 Graphics Library
- Wire Library
- SPI Library

## Installation

1. Clone or download this repository.
2. Open the Arduino firmware in Arduino IDE.
3. Install the Adafruit INA219 and U8g2 libraries.
4. Connect the hardware according to the pin configuration.
5. Select Arduino UNO as the target board.
6. Upload the firmware.
7. Open Serial Monitor at 115200 baud to inspect sensor measurements and system status.

## Startup Animation Demo

The following video demonstrates the startup animation that will be played when the system powers on or reboots.

https://github.com/Rifat-Ahmed-569/DC-Over-Voltage-Protectection-System-Using-INA219/blob/main/video/WhatsApp%20Video%202026-12-11%20at%207.17.36%20AM.mp4

[▶ Watch Startup Animation](video/WhatsApp%20Video%202026-12-11%20at%207.17.36%20AM.mp4)

## Repository

[DC Over-Voltage Protection System Using INA219](https://github.com/Rifat-Ahmed-569/DC-Over-Voltage-Protectection-System-Using-INA219)

## Future Improvements

- Data logging using an SD card.
- Wireless monitoring using ESP32.
- Remote fault notifications.
- Configurable protection thresholds.
- Improved sensor calibration.
- Web-based real-time monitoring dashboard.

## Safety Considerations

This project is a prototype for DC power monitoring and protection.

- Verify the voltage and current ratings of the relay/SSR modules before connecting a load.
- Ensure the switching devices are suitable for DC loads. Many AC SSRs cannot safely switch DC.
- Use appropriately rated fuses and wiring.
- Verify that the relay contacts or SSR outputs fail safely under the intended fault conditions.
- Test protection behavior with a current-limited DC supply before connecting valuable equipment.

**Important:** Software-controlled protection should not be treated as a substitute for properly rated hardware protection.

---

**Developed by:** [Rifat Ahmmed](https://github.com/Rifat-Ahmed-569)

*Building practical electronics, embedded systems, and intelligent hardware solutions.*
