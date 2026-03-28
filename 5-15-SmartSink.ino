#define TRIG_GEL 19
#define ECHO_GEL 18

#define TRIG_WATER 5
#define ECHO_WATER 2

#define TRIG_FAN 15
#define ECHO_FAN 17

#define RELAY_GEL 25
#define RELAY_WATER 26
#define RELAY_FAN 32

long timerDelay = 100;

unsigned long gelStartTime = 0;
bool gelActive = false;

long measureDistance(int trigPin, int echoPin) {
  digitalWrite(trigPin, LOW);
  delayMicroseconds(2);
  digitalWrite(trigPin, HIGH);
  delayMicroseconds(10);
  digitalWrite(trigPin, LOW);
  long duration = pulseIn(echoPin, HIGH, 30000);
  if (duration == 0) return -1;
  return duration * 0.034 / 2;
}

void setup() {
  Serial.begin(115200);

  pinMode(TRIG_GEL, OUTPUT);
  pinMode(ECHO_GEL, INPUT);
  pinMode(TRIG_WATER, OUTPUT);
  pinMode(ECHO_WATER, INPUT);
  pinMode(TRIG_FAN, OUTPUT);
  pinMode(ECHO_FAN, INPUT);

  pinMode(RELAY_GEL, OUTPUT);
  pinMode(RELAY_WATER, OUTPUT);
  pinMode(RELAY_FAN, OUTPUT);

  digitalWrite(RELAY_GEL, HIGH);
  digitalWrite(RELAY_WATER, HIGH);
  digitalWrite(RELAY_FAN, HIGH);
}

void loop() {
  long distGel = measureDistance(TRIG_GEL, ECHO_GEL);
  long distWater = measureDistance(TRIG_WATER, ECHO_WATER);
  long distFan = measureDistance(TRIG_FAN, ECHO_FAN);

  Serial.print("Gel Distance: ");
  if (distGel < 0) Serial.print("No Signal!");
  else Serial.print(distGel);
  Serial.print(" cm\t");

  Serial.print("Water Distance: ");
  if (distWater < 0) Serial.print("No Signal!");
  else Serial.print(distWater);
  Serial.print(" cm\t");

  Serial.print("Fan Distance: ");
  if (distFan < 0) Serial.print("No Signal!");
  else Serial.print(distFan);
  Serial.println(" cm");

  if (!gelActive && distGel > 0 && distGel < 10) {
    digitalWrite(RELAY_GEL, LOW);
    gelStartTime = millis();
    gelActive = true;
  }

  if (gelActive && millis() - gelStartTime >= 1500) {
    digitalWrite(RELAY_GEL, HIGH);
    gelActive = false;
  }

  if (distWater > 0 && distWater < 10) {
    digitalWrite(RELAY_WATER, LOW);
  } else {
    digitalWrite(RELAY_WATER, HIGH);
  }

  if (distFan > 0 && distFan < 10) {
    digitalWrite(RELAY_FAN, LOW);
  } else {
    digitalWrite(RELAY_FAN, HIGH);
  }

  Serial.println("-------------------------------");
  delay(timerDelay);
}