#include <WiFi.h>
#include <HTTPClient.h>
#include <Wire.h>
#include <Adafruit_BME280.h>
#include <Adafruit_SSD1306.h>
#include <ESP32Servo.h>
#include <ArduinoJson.h>

#define WIFI_SSID "Wifi"
#define WIFI_PASS "12345678"

#define API_URL "NGROK/air_alert"

#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64

#define SERVO_PIN 18

HardwareSerial PMSerial(2);
Adafruit_BME280 bme;
Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, -1);
Servo maskServo;

int PM1, PM25, PM10;
String lastStatus = "NONE";
bool maskReleased = false;

// ================= WIFI =================
void connectWiFi() {
  Serial.print("WiFi Connecting");
  WiFi.begin(WIFI_SSID, WIFI_PASS);

  while (WiFi.status() != WL_CONNECTED) {
    Serial.print(".");
    delay(500);
  }

  Serial.println("\nWiFi Connected");
}

// ================= PM7003 =================
bool readPM() {
  if (!PMSerial.available()) return false;

  if (PMSerial.read() != 0x42) return false;
  if (PMSerial.read() != 0x4D) return false;

  uint8_t buffer[30];
  PMSerial.readBytes(buffer, 30);

  PM1  = buffer[4] << 8 | buffer[5];
  PM25 = buffer[6] << 8 | buffer[7];
  PM10 = buffer[8] << 8 | buffer[9];

  return true;
}

// ================= STATUS =================
String getStatus(int pm) {
  if (pm <= 100) return "SAFE";
  else if (pm <= 125) return "WARNING";
  else return "DANGER";
}

// ================= SERVO =================
void releaseMask() {
  if (maskReleased) return;

  Serial.println("Releasing MASK!");

  maskServo.write(120);
  delay(1500);
  maskServo.write(0);

  maskReleased = true;
}

// ================= OLED =================
void updateOLED(float t, float h, String status) {
  display.clearDisplay();
  display.setTextSize(1);
  display.setCursor(0,0);

  display.println("AIR MONITOR");
  display.print("Temp: "); display.println(t);
  display.print("Hum : "); display.println(h);
  display.print("PM2.5: "); display.println(PM25);
  display.print("Status: "); display.println(status);

  display.display();
}

// ================= API =================
void sendAPI(float t, float h, String status, bool mask) {

  if (WiFi.status() != WL_CONNECTED) return;

  HTTPClient http;
  http.begin(API_URL);
  http.addHeader("Content-Type", "application/json");

  StaticJsonDocument<256> doc;
  doc["temperature"] = t;
  doc["humidity"] = h;
  doc["pm25"] = PM25;
  doc["status"] = status;
  doc["mask"] = mask;

  String json;
  serializeJson(doc, json);

  Serial.println("Sending JSON:");
  Serial.println(json);

  int code = http.POST(json);
  Serial.print("HTTP Code: ");
  Serial.println(code);

  http.end();
}

// ================= SETUP =================
void setup() {

  Serial.begin(115200);
  delay(2000);

  Wire.begin(21,22);

  PMSerial.begin(9600, SERIAL_8N1, 16, 17);

  if (!bme.begin(0x76)) {
    Serial.println("BME280 ERROR");
    while(1);
  }

  if (!display.begin(SSD1306_SWITCHCAPVCC, 0x3C)) {
    Serial.println("OLED FAIL");
    while(1);
  }

  maskServo.attach(SERVO_PIN);
  maskServo.write(0);

  connectWiFi();

  Serial.println("SYSTEM READY");
}

// ================= LOOP =================
void loop() {

  float temp = bme.readTemperature();
  float hum  = bme.readHumidity();

  if (readPM()) {

    Serial.println("----- AIR QUALITY -----");
    Serial.printf("PM2.5 : %d ug/m3\n", PM25);

    String status = getStatus(PM25);

    updateOLED(temp, hum, status);

    // แจ้งเตือนเมื่อสถานะเปลี่ยน
    if (status != lastStatus) {

      bool release = false;

      if (status == "DANGER") {
        releaseMask();
        release = true;
      }

      sendAPI(temp, hum, status, release);
      lastStatus = status;
    }
  }

  delay(3000);
}
