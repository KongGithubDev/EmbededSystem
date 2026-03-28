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

#define RELAY_PIN 5
#define TEMP_THRESHOLD 35

Servo servoDoor;
Servo servoFeeder;
DHT dht(DHTPIN, DHTTYPE);
WebServer server(80);

const char* ssid = "Wifi";
const char* password = "12345678";

#define GMT_OFFSET_SEC 25200

bool doorOpen = false;
int doorOpenAngle = 100;
int doorCloseAngle = 10;

int servoStop = 1500;
int servoCW = 1650;

int feedHour = 8;
int feedMinute = 0;
int lastFeedDay = -1;

bool feedingNow = false;
unsigned long feedStartMillis = 0;
const unsigned long feedDuration = 2000;

bool buttonState = HIGH;
bool lastButtonReading = HIGH;
unsigned long lastDebounceTime = 0;
const unsigned long debounceDelay = 50;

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

void startFeeding() {
  if(feedingNow) return;
  feedingNow = true;
  feedStartMillis = millis();
  servoFeeder.writeMicroseconds(servoCW);
}

void processFeeding() {
  if(!feedingNow) return;
  if(millis() - feedStartMillis >= feedDuration) {
    servoFeeder.writeMicroseconds(servoStop);
    feedingNow = false;
  }
}

void toggleDoor() {
  doorOpen = !doorOpen;
  if (doorOpen) {
    servoDoor.write(doorOpenAngle);
  } else {
    servoDoor.write(doorCloseAngle);
  }
}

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
  server.send(303,"text/plain","Redirecting");
}

void handleFeed() {
  startFeeding();
  server.sendHeader("Location","/");
  server.send(303,"text/plain","Redirecting");
}

void handleSetTime() {
  if(server.hasArg("hour") && server.hasArg("minute")){
    feedHour = server.arg("hour").toInt();
    feedMinute = server.arg("minute").toInt();
  }
  server.sendHeader("Location","/");
  server.send(303,"text/plain","Redirecting");
}

void setup() {
  Serial.begin(115200);

  pinMode(BUTTON_PIN, INPUT_PULLUP);
  RelayControl(RELAY_PIN, 0);

  WiFi.begin(ssid,password);
  while(WiFi.status()!=WL_CONNECTED){
    delay(500);
  }

  configTime(GMT_OFFSET_SEC, 0, "pool.ntp.org");

  struct tm timeinfo;
  while(!getLocalTime(&timeinfo)){
    Serial.println("Waiting for NTP time sync...");
    delay(500);
  }
  Serial.println("Time synchronized");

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

void loop() {

  server.handleClient();
  processFeeding();

  bool reading = digitalRead(BUTTON_PIN);

  if(reading != lastButtonReading)
    lastDebounceTime = millis();

  if((millis()-lastDebounceTime)>debounceDelay){
    if(reading != buttonState){
      buttonState = reading;
      if(buttonState == LOW){
        toggleDoor();
      }
    }
  }

  lastButtonReading = reading;

  struct tm timeinfo;
  if(getLocalTime(&timeinfo)){
    Serial.printf("Time: %02d:%02d:%02d\n",
                  timeinfo.tm_hour,
                  timeinfo.tm_min,
                  timeinfo.tm_sec);

    if(timeinfo.tm_hour == feedHour &&
      timeinfo.tm_min == feedMinute &&
      timeinfo.tm_sec < 5 &&
      timeinfo.tm_mday != lastFeedDay){

        Serial.println("Feeding time!");
        startFeeding();
        lastFeedDay = timeinfo.tm_mday;
    }
  }

  static unsigned long lastUpdate=0;
  if(millis()-lastUpdate>3000){
    lastUpdate=millis();
    float h = dht.readHumidity();
    float t = dht.readTemperature();
    if(!isnan(h)&&!isnan(t)){
      updateOLED(h,t);
    }
    if(t >= TEMP_THRESHOLD){
      RelayControl(RELAY_PIN, 1);
    } else {
      RelayControl(RELAY_PIN, 0);
    }
  }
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