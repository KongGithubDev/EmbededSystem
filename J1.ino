#include <Wire.h>
#include <Adafruit_MLX90614.h>

#define TRIG D5
#define ECHO D6
#define LEVEL_PIN D7
#define PUMP D8

Adafruit_MLX90614 mlx = Adafruit_MLX90614();

float handThreshold = 10.0;
unsigned long pumpDuration = 800;
unsigned long lastTriggerTime = 0;
bool pumpActive = false;

float readDistance() {
  digitalWrite(TRIG, LOW);
  delayMicroseconds(2);
  digitalWrite(TRIG, HIGH);
  delayMicroseconds(10);
  digitalWrite(TRIG, LOW);
  long duration = pulseIn(ECHO, HIGH, 30000);
  float distance = duration * 0.034 / 2;
  return distance;
}

void setup() {
  Serial.begin(115200);

  pinMode(TRIG, OUTPUT);
  pinMode(ECHO, INPUT);
  pinMode(LEVEL_PIN, INPUT);
  pinMode(PUMP, OUTPUT);

  digitalWrite(PUMP, LOW);

  Wire.begin(D2, D1);
  mlx.begin();
}

void loop() {

  float distance = readDistance();
  float bodyTemp = mlx.readObjectTempC();
  bool gelLow = digitalRead(LEVEL_PIN) == LOW;

  Serial.print("Distance: ");
  Serial.print(distance);
  Serial.print(" cm | Temp: ");
  Serial.print(bodyTemp);
  Serial.print(" C | Gel Low: ");
  Serial.println(gelLow);

  if (gelLow) {
    digitalWrite(PUMP, LOW);
  }
  else {
    if (distance > 0 && distance < handThreshold && !pumpActive) {
      digitalWrite(PUMP, HIGH);
      pumpActive = true;
      lastTriggerTime = millis();
    }

    if (pumpActive && millis() - lastTriggerTime >= pumpDuration) {
      digitalWrite(PUMP, LOW);
      pumpActive = false;
    }
  }

  delay(100);
}