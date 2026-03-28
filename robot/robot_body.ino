#include <Servo.h>
#include <Wire.h>

// ========== PINS DEFINITION ==========
// Motor Pins
#define ML1 9
#define ML2 4
#define MLPWM 5
#define MR1 7
#define MR2 8
#define MRPWM 6

// Ultrasonic HC-SR04 (Left)
#define TRIG_PIN_L A3
#define ECHO_PIN_L 2

// Ultrasonic HC-SR04 (Right)
#define TRIG_PIN_R 0 // D0
#define ECHO_PIN_R 1 // D1

// Flame Sensors (Analog)
#define FLAME1_PIN A0
#define FLAME2_PIN A1
#define FLAME3_PIN A2

// Servos
#define SERVO_PAN_PIN 10
#define SERVO_TILT_PIN 11

// Onboard Buzzer
#define BUZZER_PIN 3

// Relay
#define RELAY_PIN 12

// ========== OBJECTS & VARIABLES ==========
Servo panServo;
Servo tiltServo;

int panAngle = 90;
int tiltAngle = 90;

bool antiTheftEnabled = false;
bool autoRoamEnabled = false;
bool relayState = false;

unsigned long lastSensorRead = 0;
const int THEFT_DISTANCE_CM = 150;
const int FLAME_THRESHOLD = 500;
const int AVOIDANCE_DISTANCE_CM = 35; // Auto-roam reacts at 35cm

// I2C Buffers and State
byte telemetryData[4] = {0, 0, 0, 0}; // [isFire, isTheft, distH, distL]
volatile char cmdBuffer[16];
volatile bool newCmdReceived = false;

long readUltrasonic(int trigPin, int echoPin) {
  digitalWrite(trigPin, LOW);
  delayMicroseconds(2);
  digitalWrite(trigPin, HIGH);
  delayMicroseconds(10);
  digitalWrite(trigPin, LOW);
  long duration = pulseIn(echoPin, HIGH, 30000);
  if (duration == 0)
    return 999;
  return duration * 0.034 / 2;
}

void setup() {
  // We CANNOT use Serial.begin() because D0 (RX) and D1 (TX)
  // are now used for the Right Ultrasonic Sensor.

  // I2C Comm Setup (Slave Address 8)
  Wire.begin(8);
  Wire.onReceive(receiveEvent);
  Wire.onRequest(requestEvent);

  // Motors
  pinMode(ML1, OUTPUT);
  pinMode(ML2, OUTPUT);
  pinMode(MR1, OUTPUT);
  pinMode(MR2, OUTPUT);
  pinMode(MLPWM, OUTPUT);
  pinMode(MRPWM, OUTPUT);
  stopCar();

  // Sensors, Buzzer, Relay
  pinMode(TRIG_PIN_L, OUTPUT);
  pinMode(ECHO_PIN_L, INPUT);
  pinMode(TRIG_PIN_R, OUTPUT);
  pinMode(ECHO_PIN_R, INPUT);

  pinMode(FLAME1_PIN, INPUT);
  pinMode(FLAME2_PIN, INPUT);
  pinMode(FLAME3_PIN, INPUT);

  pinMode(BUZZER_PIN, OUTPUT);

  pinMode(RELAY_PIN, OUTPUT);
  digitalWrite(RELAY_PIN, HIGH); // Default OFF (Active-LOW Relay)

  // Servos
  panServo.attach(SERVO_PAN_PIN);
  tiltServo.attach(SERVO_TILT_PIN);
  panServo.write(panAngle);
  tiltServo.write(tiltAngle);
}

void loop() {
  // 1. Process received commands
  if (newCmdReceived) {
    processCommand(String((char *)cmdBuffer));
    newCmdReceived = false;
  }

  // 2. Periodic Sensor Read & Auto Logic (Every 100ms for quicker reaction)
  if (millis() - lastSensorRead > 100) {
    lastSensorRead = millis();
    checkSensorsAndRoam();
  }
}

// ========== I2C EVENTS ==========
void receiveEvent(int howMany) {
  int i = 0;
  while (Wire.available() && i < 15) {
    cmdBuffer[i++] = (char)Wire.read();
  }
  cmdBuffer[i] = '\0';
  newCmdReceived = true;
}

void requestEvent() { Wire.write(telemetryData, 4); }

// ========== COMMAND PROCESSING ==========
void processCommand(String cmd) {
  char action = cmd.charAt(0);

  // If in Auto Roam mode, ignore manual movement commands
  if (autoRoamEnabled &&
      (action == 'F' || action == 'B' || action == 'L' || action == 'R')) {
    return;
  }

  switch (action) {
  case 'F':
    forward();
    break;
  case 'B':
    back();
    break;
  case 'L':
    left();
    break;
  case 'R':
    right();
    break;
  case 'S':
    stopCar();
    break;
  case 'O': // Auto-Roam
    if (cmd.length() > 1) {
      autoRoamEnabled = (cmd.charAt(1) == '1');
      if (!autoRoamEnabled)
        stopCar();
    }
    break;
  case 'E': // Relay (Using E because R is Right)
    if (cmd.length() > 1) {
      relayState = (cmd.charAt(1) == '1');
      // Active-LOW relay: relayState true (ON) -> LOW, false (OFF) -> HIGH
      digitalWrite(RELAY_PIN, relayState ? LOW : HIGH);
    }
    break;
  case 'P': // Pan Angle (e.g. P120)
    if (cmd.length() > 1) {
      panAngle = cmd.substring(1).toInt();
      panServo.write(panAngle);
    }
    break;
  case 'T': // Tilt Angle (e.g. T45)
    if (cmd.length() > 1) {
      tiltAngle = cmd.substring(1).toInt();
      tiltServo.write(tiltAngle);
    }
    break;
  case 'A': // Toggle Anti-Theft
    if (cmd.length() > 1) {
      antiTheftEnabled = (cmd.charAt(1) == '1');
    }
    break;
  }
}

// ========== SENSORS & AUTO-ROAM LOGIC ==========
void checkSensorsAndRoam() {
  // --- Flame Sensors ---
  int f1 = analogRead(FLAME1_PIN);
  int f2 = analogRead(FLAME2_PIN);
  int f3 = analogRead(FLAME3_PIN);
  bool isFire = (f1 < FLAME_THRESHOLD) || (f2 < FLAME_THRESHOLD) ||
                (f3 < FLAME_THRESHOLD);

  // --- Ultrasonic Sensors ---
  long distL = readUltrasonic(TRIG_PIN_L, ECHO_PIN_L);
  long distR = readUltrasonic(TRIG_PIN_R, ECHO_PIN_R);

  // For telemetry, we send the closest distance detected
  long minDistance = min(distL, distR);

  // --- Anti-Theft ---
  bool isTheft = false;
  if (antiTheftEnabled && minDistance < THEFT_DISTANCE_CM) {
    isTheft = true;
  }

  // --- Buzzer Alarm ---
  if (isFire || isTheft) {
    tone(BUZZER_PIN, 1000);
  } else {
    noTone(BUZZER_PIN);
  }

  // --- Auto-Roam Logic ---
  if (autoRoamEnabled) {
    if (distL < AVOIDANCE_DISTANCE_CM || distR < AVOIDANCE_DISTANCE_CM) {
      // Obstacle detected!
      stopCar();
      delay(100);
      back();
      delay(400); // Back up a bit

      // Decide which way to turn based on which side is clearer
      if (distL > distR) {
        left(); // Left is clearer, turn left
      } else {
        right(); // Right is clearer, turn right
      }
      delay(350); // Turn duration
      stopCar();
      delay(100);
    } else {
      // Path is clear
      forward();
    }
  }

  // Update I2C Telemetry Buffer for ESP32 to read
  telemetryData[0] = isFire ? 1 : 0;
  telemetryData[1] = isTheft ? 1 : 0;
  telemetryData[2] = highByte((int)minDistance);
  telemetryData[3] = lowByte((int)minDistance);
}

// ========== MOTOR CONTROLS ==========
void stopCar() {
  analogWrite(MLPWM, 0);
  analogWrite(MRPWM, 0);
}

void forward() {
  digitalWrite(ML1, HIGH);
  digitalWrite(ML2, LOW);
  digitalWrite(MR1, HIGH);
  digitalWrite(MR2, LOW);
  analogWrite(MLPWM, 200);
  analogWrite(MRPWM, 200);
}

void back() {
  digitalWrite(ML1, LOW);
  digitalWrite(ML2, HIGH);
  digitalWrite(MR1, LOW);
  digitalWrite(MR2, HIGH);
  analogWrite(MLPWM, 200);
  analogWrite(MRPWM, 200);
}

void left() {
  digitalWrite(ML1, LOW);
  digitalWrite(ML2, HIGH);
  digitalWrite(MR1, HIGH);
  digitalWrite(MR2, LOW);
  analogWrite(MLPWM, 200);
  analogWrite(MRPWM, 200);
}

void right() {
  digitalWrite(ML1, HIGH);
  digitalWrite(ML2, LOW);
  digitalWrite(MR1, LOW);
  digitalWrite(MR2, HIGH);
  analogWrite(MLPWM, 200);
  analogWrite(MRPWM, 200);
}
