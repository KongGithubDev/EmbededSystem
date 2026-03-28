#include <ESP32Servo.h>

#define SOIL_PIN 34
#define LDR_PIN 15
#define TRIG_PIN 18
#define ECHO_PIN 19
#define RELAY_PIN 17
#define LED_PIN 2
#define SERVO_PIN 5

Servo doorServo;

int soilThreshold = 1500;
int soilHysteresis = 150;
int lightThreshold = 1000;
int distanceThreshold = 20;

bool pumping = false;
bool doorOpen = false;

int readSoil() {
  long total = 0;
  for(int i = 0; i < 10; i++) {
    total += analogRead(SOIL_PIN);
    delay(5);
  }
  return total / 10;
}

int readLight() {
  long total = 0;
  for(int i = 0; i < 10; i++) {
    total += analogRead(LDR_PIN);
    delay(5);
  }
  return total / 10;
}

long readDistance() {
  digitalWrite(TRIG_PIN, LOW);
  delayMicroseconds(2);
  digitalWrite(TRIG_PIN, HIGH);
  delayMicroseconds(10);
  digitalWrite(TRIG_PIN, LOW);

  long duration = pulseIn(ECHO_PIN, HIGH, 30000);

  if (duration == 0) return -1;

  long distance = duration * 0.034 / 2;

  if (distance <= 0 || distance > 400) return -1;

  return distance;
}

long readDistanceStable() {
  long total = 0;
  int count = 0;

  for(int i = 0; i < 5; i++) {
    long d = readDistance();
    if (d > 0) {
      total += d;
      count++;
    }
    delay(10);
  }

  if (count == 0) return -1;

  return total / count;
}

void setup() {
  Serial.begin(115200);

  analogSetAttenuation(ADC_11db);

  pinMode(TRIG_PIN, OUTPUT);
  pinMode(ECHO_PIN, INPUT);
  pinMode(RELAY_PIN, OUTPUT);
  pinMode(LED_PIN, OUTPUT);

  digitalWrite(RELAY_PIN, HIGH);
  digitalWrite(LED_PIN, LOW);

  doorServo.attach(SERVO_PIN);
  doorServo.write(0);
}

void loop() {

  int soilValue = readSoil();
  int lightValue = readLight();
  long distance = readDistanceStable();

  Serial.print("Soil: ");
  Serial.print(soilValue);
  Serial.print(" | Light: ");
  Serial.print(lightValue);
  Serial.print(" | Distance: ");
  Serial.println(distance);

  if (!pumping && soilValue > soilThreshold) {
    digitalWrite(RELAY_PIN, LOW);
    pumping = true;
    Serial.println("เริ่มรดน้ำ");
  }

  if (pumping && soilValue < soilThreshold - soilHysteresis) {
    digitalWrite(RELAY_PIN, HIGH);
    pumping = false;
    Serial.println("ดินชื้นพอ หยุดรดน้ำ");
  }

  if (lightValue < lightThreshold) {
    digitalWrite(LED_PIN, HIGH);
  } else {
    digitalWrite(LED_PIN, LOW);
  }

  if (distance > 0 && distance <= distanceThreshold && !doorOpen) {
    doorServo.write(90);
    doorOpen = true;
    Serial.println("เปิดประตู");
  }

  if ((distance == -1 || distance > distanceThreshold) && doorOpen) {
    doorServo.write(0);
    doorOpen = false;
    Serial.println("ปิดประตู");
  }

  delay(200);
}