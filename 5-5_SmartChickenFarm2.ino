#include <DHT.h>
#include <ESP32Servo.h>

// ===== PIN =====
#define DHTPIN 4
#define DHTTYPE DHT22

#define RELAY_PIN 5
#define LED_PIN 2
#define LDR_PIN 34
#define SERVO_PIN 18

// ===== OBJECT =====
DHT dht(DHTPIN, DHTTYPE);
Servo ventServo;

// ===== SETTINGS =====
float tempON = 30.0;   // อุณหภูมิเปิดพัดลม
float tempOFF = 27.0;  // อุณหภูมิปิดพัดลม (กันเปิดปิดถี่)

int ldrThreshold = 2000; // ค่าความมืด (ปรับทีหลัง)

bool fanState = false;

void setup() {
  Serial.begin(115200);

  dht.begin();

  pinMode(RELAY_PIN, OUTPUT);
  pinMode(LED_PIN, OUTPUT);

  digitalWrite(RELAY_PIN, HIGH); // relay OFF (ส่วนใหญ่ active LOW)

  ventServo.attach(SERVO_PIN);
  ventServo.write(0); // ปิดช่องลม

  Serial.println("System Ready");
}

void loop() {

  // ===== อ่านอุณหภูมิ =====
  float temp = dht.readTemperature();
  float hum = dht.readHumidity();

  if (isnan(temp)) {
    Serial.println("DHT Error");
    delay(2000);
    return;
  }

  // ===== อ่าน LDR =====
  int ldrValue = analogRead(LDR_PIN);

  // ===== ควบคุม LED =====
  if (ldrValue < ldrThreshold) {
    digitalWrite(LED_PIN, HIGH); // มืด → เปิดไฟ
  } else {
    digitalWrite(LED_PIN, LOW);
  }

  // ===== ควบคุมพัดลม =====
  if (temp >= tempON && !fanState) {
    digitalWrite(RELAY_PIN, LOW); // เปิดพัดลม
    ventServo.write(90);          // เปิดช่องลม
    fanState = true;
  }

  if (temp <= tempOFF && fanState) {
    digitalWrite(RELAY_PIN, HIGH); // ปิดพัดลม
    ventServo.write(0);            // ปิดช่องลม
    fanState = false;
  }

  // ===== Debug =====
  Serial.print("Temp: ");
  Serial.print(temp);
  Serial.print(" C | Hum: ");
  Serial.print(hum);
  Serial.print(" % | LDR: ");
  Serial.println(ldrValue);

  delay(2000);
}