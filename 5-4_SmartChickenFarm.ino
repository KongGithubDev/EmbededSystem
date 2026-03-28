#include <WiFi.h>
#include <WebServer.h>
#include <time.h>
#include <ESP32Servo.h>
#include <DHT.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
#define OLED_RESET -1

Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, OLED_RESET);

#define DHTPIN 4
#define DHTTYPE DHT11

#define BUTTON_PIN 17
#define SERVO_DOOR_PIN 19
#define SERVO_FEEDER_PIN 18

Servo servoDoor;
Servo servoFeeder;
DHT dht(DHTPIN, DHTTYPE);
WebServer server(80);

// ---------- WIFI ----------
const char* ssid = "Wifi";
const char* password = "12345678";

IPAddress local_IP(192,168,1,50);
IPAddress gateway(192,168,1,1);
IPAddress subnet(255,255,255,0);
IPAddress dns(8,8,8,8);

#define GMT_OFFSET_SEC 25200

// ---------- DOOR ----------
bool doorOpen = false;
int doorOpenAngle = 100;
int doorCloseAngle = 10;

// ---------- FEEDER ----------
int servoStop = 1500;
int servoCW = 1650;

int feedHour = 8;
int feedMinute = 0;
int lastFeedDay = -1;
bool feedingNow = false;

// ---------- BUTTON ----------
bool buttonState = LOW;
bool lastButtonReading = LOW;
unsigned long lastDebounceTime = 0;
const unsigned long debounceDelay = 50;

// ---------- OLED ----------
void updateOLED(float h, float t) {

  display.clearDisplay();
  display.setTextSize(1);
  display.setTextColor(SSD1306_WHITE);

  display.setCursor(0,0);
  display.print("IP:");
  display.println(WiFi.localIP());

  display.setCursor(0,10);
  display.print("Door:");
  display.println(doorOpen ? "OPEN" : "CLOSED");

  display.setCursor(0,20);
  display.print("Feed:");
  if(feedHour<10) display.print("0");
  display.print(feedHour);
  display.print(":");
  if(feedMinute<10) display.print("0");
  display.println(feedMinute);

  display.setCursor(0,30);
  display.print("H:");
  display.print(h);
  display.print("% T:");
  display.print(t);
  display.print("C");

  display.display();
}

// ---------- FEED ----------
void feedNow() {

  if(feedingNow) return;
  feedingNow = true;

  Serial.println("Feeding START");

  servoFeeder.writeMicroseconds(servoCW);
  delay(2000);
  servoFeeder.writeMicroseconds(servoStop);

  Serial.println("Feeding DONE");

  feedingNow = false;
}

// ---------- DOOR ----------
void toggleDoor() {

  doorOpen = !doorOpen;

  if (doorOpen) {
    servoDoor.write(doorOpenAngle);
    Serial.println("Door OPEN");
  } else {
    servoDoor.write(doorCloseAngle);
    Serial.println("Door CLOSED");
  }
}

// ---------- WEB UI ----------
void handleRoot() {

String html = R"rawliteral(
<!DOCTYPE html>
<html>
<head>
<meta name="viewport" content="width=device-width, initial-scale=1">
<style>
body{
font-family:Arial;
background:linear-gradient(135deg,#1e3c72,#2a5298);
color:white;text-align:center;padding-top:40px;
}
.card{
background:white;color:black;padding:25px;
border-radius:15px;width:320px;margin:auto;
box-shadow:0 8px 20px rgba(0,0,0,0.3);
}
button{
padding:12px 20px;margin:8px;border:none;
border-radius:8px;font-size:16px;cursor:pointer;
}
.open{background:#27ae60;color:white;}
.close{background:#c0392b;color:white;}
.feed{background:#f39c12;color:white;}
.save{background:#2980b9;color:white;}
input{padding:8px;width:60px;margin:5px;text-align:center;}
</style>
</head>
<body>
<div class="card">
<h2>ESP32 Smart Feeder</h2>

<form action="/settime">
<input type="number" name="hour" min="0" max="23" placeholder="HH">
:
<input type="number" name="minute" min="0" max="59" placeholder="MM">
<br>
<button class="save">Save Time</button>
</form>

<br>

<a href="/door?state=open"><button class="open">Open Door</button></a>
<a href="/door?state=close"><button class="close">Close Door</button></a>
<br>
<a href="/feed"><button class="feed">Feed Now</button></a>

</div>
</body>
</html>
)rawliteral";

  server.send(200,"text/html",html);
}

void handleDoor() {

  String state = server.arg("state");

  if(state=="open" && !doorOpen) toggleDoor();
  if(state=="close" && doorOpen) toggleDoor();

  server.sendHeader("Location","/");
  server.send(303);
}

void handleFeed() {
  feedNow();
  server.sendHeader("Location","/");
  server.send(303);
}

void handleSetTime() {

  if(server.hasArg("hour") && server.hasArg("minute")){
    feedHour = server.arg("hour").toInt();
    feedMinute = server.arg("minute").toInt();

    Serial.print("New Feed Time: ");
    Serial.print(feedHour);
    Serial.print(":");
    Serial.println(feedMinute);
  }

  server.sendHeader("Location","/");
  server.send(303);
}

// ---------- SETUP ----------
void setup() {

  Serial.begin(115200);

  pinMode(BUTTON_PIN, INPUT_PULLUP);

  WiFi.config(local_IP,gateway,subnet,dns);
  WiFi.begin(ssid,password);

  Serial.print("Connecting WiFi");
  while(WiFi.status()!=WL_CONNECTED){
    delay(500);
    Serial.print(".");
  }

  Serial.println("\nWiFi Connected");
  Serial.println(WiFi.localIP());

  configTime(GMT_OFFSET_SEC,0,"pool.ntp.org");

  servoDoor.attach(SERVO_DOOR_PIN);
  servoFeeder.attach(SERVO_FEEDER_PIN);
  servoFeeder.writeMicroseconds(servoStop);

  dht.begin();
  display.begin(SSD1306_SWITCHCAPVCC,0x3C);

  server.on("/",handleRoot);
  server.on("/door",handleDoor);
  server.on("/feed",handleFeed);
  server.on("/settime",handleSetTime);

  server.begin();
}

// ---------- LOOP ----------
void loop() {

  server.handleClient();

  // BUTTON
  bool reading = digitalRead(BUTTON_PIN);

  if(reading != lastButtonReading)
    lastDebounceTime = millis();

  if((millis()-lastDebounceTime)>debounceDelay){

    if(reading != buttonState){
      buttonState = reading;

      if(buttonState == LOW){
        Serial.println("Button Pressed");
        toggleDoor();
        UpdateOLED();
      }
    }
  }

  lastButtonReading = reading;

  // AUTO FEED
  struct tm timeinfo;
  if(getLocalTime(&timeinfo)){

    if(timeinfo.tm_hour == feedHour &&
       timeinfo.tm_min == feedMinute &&
       timeinfo.tm_mday != lastFeedDay){

        Serial.println("AUTO FEED");
        feedNow();
        lastFeedDay = timeinfo.tm_mday;
    }
  }

  // SENSOR + OLED
  static unsigned long lastUpdate=0;

  if(millis()-lastUpdate>3000){
    lastUpdate=millis();

    UpdateOLED();
  }
}

void UpdateOLED() {
  float h = dht.readHumidity();
  float t = dht.readTemperature();

  if(!isnan(h)&&!isnan(t)){
    updateOLED(h,t);
  }
}