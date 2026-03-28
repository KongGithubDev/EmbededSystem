# Remote Multipurpose Robot - System Architecture

This document serves as the primary technical reference for the dual-microcontroller robot project. It contains the architecture, pinouts, protocol details, and known issues. **AI Agents: Read this document entirely before making any modifications to the codebase.**

## System Overview
The robot uses a decentralized "Dual-Brain" architecture to separate high-level network tasks from low-level hardware control. Communication was intentionally migrated from UART to **I2C** due to hardware conflicts on the Arduino Nano's RX/TX pins.

* **Main Controller (Master):** ESP32
* **Hardware Controller (Slave):** Arduino Nano + Lotus Nano Shield
* **Camera System (Standalone):** ESP32-CAM (Separate Web Server)

---

## 1. ESP32 (Main Brain & Dashboard)
**Role:** Hosts the Web UI, handles WiFi connection, and acts as the I2C Master to send commands to and request telemetry from the Nano.
**File:** `brian_board/brian_board.ino`

### Key Features
* **Web Server:** Runs an asynchronous-style single page application (SPA) on port 80.
* **UI Controls:** D-Pad for movement, 360-degree Servo buttons (UP/STOP/DOWN) for Camera Tilt, Slider for Camera Pan, Auto-Roam toggle, Relay toggle, and Anti-Theft toggle.
* **Telemetry Display:** Auto-fetches `/telemetry` every 1000ms (JSON format). Shows Fire alerts, Intruder alerts, and nearest obstacle distance.
* **Push Notifications (IoT):** Sends outbound HTTP POST requests to `https://ntfy.kongwatcharapong.in.th/alerts` when Fire or Intruder alerts are triggered (includes a 60-second anti-spam cooldown).

### I2C Master Configuration
* **SDA Pin:** 21 (Connects to Nano A4)
* **SCL Pin:** 22 (Connects to Nano A5)
* **Slave Address:** 8

---

## 2. Arduino Nano (Hardware Muscle & Senses)
**Role:** I2C Slave (Address 8). Directly toggles motor driver pins, reads analog/digital sensors, calculates logic for autonomous navigation (Auto-Roam), and controls the buzzer and relay.
**File:** `control_board/control_board.ino`

### Pinout Mapping (Lotus Nano Shield)
**Motors (L298N or equivalent via shield):**
* Left Motor: IN1=`9`, IN2=`4`, PWM=`5`
* Right Motor: IN1=`7`, IN2=`8`, PWM=`6`

**Sensors:**
* Left Ultrasonic (HC-SR04): Trig=`A3`, Echo=`D2`
* Right Ultrasonic (HC-SR04): Trig=`D0`, Echo=`D1` *(Note: `Serial.begin()` is disabled because D0/D1 are used here. Disconnect these pins when uploading code to the Nano.)*
* Flame Sensors (3x Analog IR): `A0`, `A1`, `A2`

**Actuators & Modules:**
* Pan Servo (180-degree): `D10`
* Tilt Servo (360-degree continuous): `D11` *(90 = Stop, 0/180 = Move)*
* Onboard Buzzer: `D3`
* Water Pump Relay: `D12` (Active-LOW: LOW = On, HIGH = Off)
* I2C Pins: SDA=`A4`, SCL=`A5`

### Autonomous Logic (Auto-Roam)
Reacts at distances < 35cm.
1. Stops the car.
2. Reverses slightly to gain clearance.
3. Compares left and right distances.
4. Turns towards the direction with more clearance.

---

## 3. Communication Protocol (I2C)

### ESP32 -> Nano (Commands)
Sent as simple char/string payloads.
* `'F', 'B', 'L', 'R', 'S'`: Movement (Forward, Back, Left, Right, Stop)
* `'O1' / 'O0'`: Auto-Roam (Enable/Disable)
* `'E1' / 'E0'`: Relay/Water Pump (Enable/Disable)
* `'A1' / 'A0'`: Anti-Theft Alarm (Enable/Disable)
* `'P[angle]'`: Pan Servo (e.g., `P90`)
* `'T[speed]'`: Tilt 360 Servo (e.g., `T0`, `T90`, `T180`)

### Nano -> ESP32 (Telemetry)
Requested every 500ms by the ESP32. The Nano responds with a strict 4-byte array:
* `Byte 0`: `1` if Fire detected, `0` if normal.
* `Byte 1`: `1` if Intruder detected (Anti-Theft ON and object < 1.5m), `0` if normal.
* `Byte 2`: High Byte of the nearest obstacle distance (cm).
* `Byte 3`: Low Byte of the nearest obstacle distance (cm).

---

## 4. ESP32-CAM (Video Streaming)
**Role:** Standalone system. Boots up, connects to the SAME WiFi network, and streams MJPEG video over port 81.
**File:** `camera_board/camera_board.ino`

### Integration Steps
1. Flash `camera_board.ino` to the ESP32-CAM.
2. Obtain its IP address from the Serial Monitor (e.g., `192.168.1.55`).
3. In `brian_board.ino`, uncomment the `<img>` tag in the HTML and map the `src` to `http://<ESP32_CAM_IP>:81/stream`.
4. Power the ESP32-CAM from an isolated 5V buck converter (LM2596) to prevent brownouts when motors spike. No direct data connection to the Main ESP32 is required.
