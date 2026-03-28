#include <Wire.h>
#include <Adafruit_MLX90614.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

#define TRIG 18
#define ECHO 5
#define LEVEL_PIN 19
#define PUMP 15

#define RELAY_ON true
#define RELAY_OFF false

#define LED_PIN 2
#define LED_ON LOW
#define LED_OFF HIGH

#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64

Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, -1);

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

  if (duration == 0) return -1;

  return duration * 0.034 / 2;
}

void setup() {
  Serial.begin(115200);
  delay(2000);

  pinMode(TRIG, OUTPUT);
  pinMode(ECHO, INPUT);
  pinMode(LEVEL_PIN, INPUT);
  pinMode(LED_PIN, OUTPUT);

  delay(200);

  RelayControl(PUMP, RELAY_OFF);
  digitalWrite(LED_PIN, LED_OFF);

  // Wire.begin(15, 17);
  mlx.begin();

  // ===== OLED INIT =====
  if(!display.begin(SSD1306_SWITCHCAPVCC, 0x3C)) {
    Serial.println("OLED not found");
    while(true);
  }

  display.clearDisplay();
  display.setTextSize(1);
  display.setTextColor(SSD1306_WHITE);
}

void loop() {

  float distance = readDistance();
  float bodyTemp = mlx.readObjectTempC();

  bool gelLow = digitalRead(LEVEL_PIN) == LOW;
  bool gelAvailable = !gelLow;

  Serial.print("Distance: ");
  Serial.print(distance);
  Serial.print(" cm | Temp: ");
  Serial.print(bodyTemp);
  Serial.print(" C | Gel Available: ");
  Serial.print(gelAvailable);

  if (gelAvailable) {
    digitalWrite(LED_PIN, LED_ON);
  } else {
    digitalWrite(LED_PIN, LED_OFF);
  }

  if (!gelAvailable) {
    RelayControl(PUMP, RELAY_OFF);
    pumpActive = false;
  }
  else {

    if (distance > 0 && distance < handThreshold && !pumpActive) {
      RelayControl(PUMP, RELAY_ON);
      pumpActive = true;
      lastTriggerTime = millis();
    }

    if (pumpActive && millis() - lastTriggerTime >= pumpDuration) {
      RelayControl(PUMP, RELAY_OFF);
      pumpActive = false;
    }
  }

  Serial.print(" C | PUMP Available: ");
  Serial.println(pumpActive ? "Yes" : "No");

  // ===== OLED DISPLAY =====
  display.clearDisplay();

  display.setCursor(0,0);
  display.print("Temp: ");
  display.print(bodyTemp,1);
  display.println(" C");

  display.print("Dist: ");
  display.print(distance,1);
  display.println(" cm");

  display.print("Gel: ");
  display.println(gelAvailable ? "OK" : "EMPTY");

  display.print("Pump: ");
  display.println(pumpActive ? "RUN" : "STOP");

  display.display();

  delay(100);
}


int RelayControl(int GPIO, bool enable) { //Fix Bugs
  Serial.printf("[RELAY] Pin: %d set to: %s\n", GPIO, enable ? "OUTPUT (Active)" : "INPUT (Inactive)");

  if(enable) {
    pinMode(GPIO, OUTPUT);
  } else {
    pinMode(GPIO, INPUT);
  }
  return 0; 
}