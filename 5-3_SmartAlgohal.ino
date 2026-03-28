#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include "DHT.h"

#define DHTPIN 19
#define DHTTYPE DHT22

#define TRIG1 18
#define ECHO1 5

#define TRIG2 17
#define ECHO2 16

#define RELAY_WASH 2
#define RELAY_SPRAY 15

LiquidCrystal_I2C lcd(0x27,16,2);
DHT dht(DHTPIN, DHTTYPE);

long duration;

unsigned long lastDHT = 0;
float temp = 0;

float getDistance(int trigPin, int echoPin) {

  digitalWrite(trigPin, LOW);
  delayMicroseconds(2);

  digitalWrite(trigPin, HIGH);
  delayMicroseconds(10);
  digitalWrite(trigPin, LOW);

  duration = pulseIn(echoPin, HIGH, 30000);

  float dist = duration * 0.034 / 2;
  return dist;
}

void setup() {

  Serial.begin(115200);
  Serial.println("\n=== SMART HAND SYSTEM START ===");

  pinMode(TRIG1, OUTPUT);
  pinMode(ECHO1, INPUT);

  pinMode(TRIG2, OUTPUT);
  pinMode(ECHO2, INPUT);

  pinMode(RELAY_WASH, OUTPUT);
  pinMode(RELAY_SPRAY, OUTPUT);

  digitalWrite(RELAY_WASH, HIGH);
  digitalWrite(RELAY_SPRAY, HIGH);

  lcd.init();
  lcd.backlight();

  dht.begin();
  delay(2000);

  Serial.println("[SYSTEM] Ready");
}

void loop() {

  Serial.println("--------------------");

  if (millis() - lastDHT > 2000) {
    lastDHT = millis();
    delay(80);
    temp = dht.readTemperature();

    if (isnan(temp)) {
      Serial.println("[ERROR] DHT FAIL");
    } else {
      Serial.print("[TEMP] ");
      Serial.print(temp);
      Serial.println(" C");
    }
  }

  float dist1 = getDistance(TRIG1, ECHO1);
  delay(40);
  float dist2 = getDistance(TRIG2, ECHO2);

  Serial.print("[DIST1] ");
  Serial.print(dist1);
  Serial.print(" cm | ");

  Serial.print("[DIST2] ");
  Serial.print(dist2);
  Serial.println(" cm");

  if (dist1 < 15 && dist1 > 0) {

    Serial.println("[ACTION] WASHING");

    lcd.clear();
    lcd.setCursor(0,0);
    lcd.print("Washing...");

    digitalWrite(RELAY_WASH, LOW);
    delay(3000);
    digitalWrite(RELAY_WASH, HIGH);
  }

  else if (dist2 < 15 && dist2 > 0) {

    Serial.println("[ACTION] SPRAYING");

    lcd.clear();
    lcd.setCursor(0,0);
    lcd.print("Spraying...");

    digitalWrite(RELAY_SPRAY, LOW);
    delay(2000);
    digitalWrite(RELAY_SPRAY, HIGH);
  }

  else {

    lcd.setCursor(0,0);
    lcd.print("Temp: ");
    lcd.print(temp);
    lcd.print(" C   ");
  }

  delay(2000);
}