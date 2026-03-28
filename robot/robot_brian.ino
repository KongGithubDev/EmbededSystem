#include <ArduinoJson.h>
#include <HTTPClient.h>
#include <WebServer.h>
#include <WiFi.h>
#include <Wire.h>

// ===========================
// Enter your WiFi credentials
// ===========================
const char *ssid = "Kong_Wifi";
const char *password = "-";

WebServer server(80);

// I2C Address of Nano
#define NANO_I2C_ADDR 8

// Telemetry state
bool isFire = false;
bool isTheft = false;
int currentDistance = 0;
bool alarmEnabled = false;
bool autoRoamEnabled = false;
bool relayEnabled = false;

String cameraIP = "192.168.1.101";

// Notification state
unsigned long lastFireAlertTime = 0;
unsigned long lastTheftAlertTime = 0;
const unsigned long ALERT_COOLDOWN_MS =
    60000; // 1 minute cooldown to prevent spam

void sendNtfyAlert(String title, String message, String tags, String priority) {
  if (WiFi.status() == WL_CONNECTED) {
    HTTPClient http;
    http.begin("https://ntfy.kongwatcharapong.in.th/alerts");
    http.addHeader("Title", title);
    http.addHeader("Priority", priority);
    http.addHeader("Tags", tags);

    int httpResponseCode = http.POST(message);
    if (httpResponseCode > 0) {
      Serial.printf("Ntfy Alert Sent! Response: %d\n", httpResponseCode);
    } else {
      Serial.printf("Ntfy Error: %d\n", httpResponseCode);
    }
    http.end();
  }
}

// HTML Content (Premium UI) -- iframe used for camera stream
const char *INDEX_HTML PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html lang="en">
<head>
    <meta charset="UTF-8">
    <meta name="viewport" content="width=device-width, initial-scale=1.0">
    <title>Robot Control Center</title>
    <link href="https://fonts.googleapis.com/css2?family=Outfit:wght@300;500;700&display=swap" rel="stylesheet">
    <style>
        :root {
            --bg-color: #0f172a;
            --panel-bg: rgba(30, 41, 59, 0.7);
            --primary: #3b82f6;
            --primary-hover: #2563eb;
            --danger: #ef4444;
            --success: #10b981;
            --warning: #f59e0b;
            --text-main: #f8fafc;
            --text-muted: #94a3b8;
        }
        * { box-sizing: border-box; font-family: 'Outfit', sans-serif; }
        body {
            margin: 0; padding: 20px;
            background: var(--bg-color); color: var(--text-main);
            display: flex; flex-direction: column; align-items: center;
            min-height: 100vh;
        }
        h1 { margin-bottom: 5px; font-weight: 700; color: #fff; text-shadow: 0 0 10px rgba(59,130,246,0.5); }
        .grid-container {
            display: grid; grid-template-columns: 1fr; gap: 20px;
            width: 100%; max-width: 1000px; margin-top: 20px;
        }
        @media (min-width: 768px) {
            .grid-container { grid-template-columns: 1fr 1fr; }
        }
        .panel {
            background: var(--panel-bg);
            border-radius: 16px; padding: 20px;
            backdrop-filter: blur(12px); border: 1px solid rgba(255,255,255,0.1);
            box-shadow: 0 4px 30px rgba(0, 0, 0, 0.5);
        }
        .d-pad {
            display: grid; grid-template-columns: repeat(3, 80px); grid-gap: 10px;
            justify-content: center; margin-top: 20px;
        }
        .btn {
            background: rgba(255, 255, 255, 0.05); border: 1px solid rgba(255,255,255,0.1);
            color: white; border-radius: 12px; height: 80px; font-size: 24px;
            cursor: pointer; transition: all 0.2s;
            display: flex; align-items: center; justify-content: center;
        }
        .btn:active { transform: scale(0.95); background: var(--primary); }
        .btn-up { grid-column: 2; }
        .btn-left { grid-column: 1; }
        .btn-stop { grid-column: 2; border: 1px solid var(--danger); color: var(--danger); font-weight: bold; }
        .btn-stop:active { background: var(--danger); color: white; }
        .btn-right { grid-column: 3; }
        .btn-down { grid-column: 2; }

        .status-row {
            display: flex; justify-content: space-between; align-items: center;
            padding: 12px 0; border-bottom: 1px solid rgba(255,255,255,0.05);
        }
        .status-row:last-child { border-bottom: none; }
        .badge {
            padding: 5px 12px; border-radius: 20px; font-size: 14px; font-weight: bold;
        }
        .badge.safe { background: rgba(16, 185, 129, 0.2); color: var(--success); }
        .badge.alert { background: rgba(239, 68, 68, 0.2); color: var(--danger); animation: pulse 1s infinite alternate; }

        @keyframes pulse {
            0% { box-shadow: 0 0 0 0 rgba(239, 68, 68, 0.7); }
            100% { box-shadow: 0 0 10px 5px rgba(239, 68, 68, 0); }
        }

        .switch {
            position: relative; display: inline-block; width: 50px; height: 26px;
        }
        .switch input { opacity: 0; width: 0; height: 0; }
        .slider {
            position: absolute; cursor: pointer; top: 0; left: 0; right: 0; bottom: 0;
            background-color: #334155; transition: .4s; border-radius: 34px;
        }
        .slider:before {
            position: absolute; content: ""; height: 18px; width: 18px; left: 4px; bottom: 4px;
            background-color: white; transition: .4s; border-radius: 50%;
        }
        input:checked + .slider { background-color: var(--primary); }
        input:checked + .slider:before { transform: translateX(24px); }

        .switch.warning input:checked + .slider { background-color: var(--warning); }

        .video-container {
          width: 100%;
          height: 300px;
          background: #000;
          border-radius: 12px;
          overflow: hidden;
          position: relative;
          border: 1px solid rgba(255,255,255,0.1);
          margin-bottom: 20px;
      }

      .video-container iframe {
          width: 100%;
          height: 100%;
          border: none;
          transform: scale(1.2);
          transform-origin: center;
      }

        .slider-container { margin-top: 20px; }
        .slider-container label { display: block; margin-bottom: 5px; color: var(--text-muted); }
        input[type=range] { width: 100%; accent-color: var(--primary); }

    </style>
</head>
<body>
    <h1>Robot Command</h1>
    <p style="color: var(--text-muted); margin-top:0;">Remote Operation Subsystem</p>

    <div class="grid-container">
        <!-- Controls Panel -->
        <div class="panel">
            <h3 style="margin-top:0; color:var(--primary);">Movement</h3>

            <div class="status-row">
                <span>Auto-Roam Mode</span>
                <label class="switch warning">
                    <input type="checkbox" id="autoToggle" onchange="toggleAuto(this.checked)">
                    <span class="slider"></span>
                </label>
            </div>

            <div class="d-pad">
                <button class="btn btn-up" onmousedown="sendCommand('F')" onmouseup="sendCommand('S')" ontouchstart="sendCommand('F')" ontouchend="sendCommand('S')">▲</button>
                <button class="btn btn-left" onmousedown="sendCommand('L')" onmouseup="sendCommand('S')" ontouchstart="sendCommand('L')" ontouchend="sendCommand('S')">◀</button>
                <button class="btn btn-stop" onclick="sendCommand('S')">STOP</button>
                <button class="btn btn-right" onmousedown="sendCommand('R')" onmouseup="sendCommand('S')" ontouchstart="sendCommand('R')" ontouchend="sendCommand('S')">▶</button>
                <button class="btn btn-down" onmousedown="sendCommand('B')" onmouseup="sendCommand('S')" ontouchstart="sendCommand('B')" ontouchend="sendCommand('S')">▼</button>
            </div>

            <div class="status-row" style="margin-top: 20px;">
                <span>ระบบพ่นน้ำ (Water Pump)</span>
                <label class="switch">
                    <input type="checkbox" id="relayToggle" onchange="toggleRelay(this.checked)">
                    <span class="slider"></span>
                </label>
            </div>

            <div class="slider-container">
                <label>Camera Pan</label>
                <input type="range" min="0" max="180" value="90" oninput="sendServo('P', this.value)">
            </div>
            <div class="slider-container">
                <label>Camera Tilt (360° Servo)</label>
                <div style="display: flex; gap: 10px; margin-top: 5px;">
                    <button class="btn" style="flex:1; height: 50px; font-size: 18px;" onmousedown="sendServo('T', 180)" onmouseup="sendServo('T', 90)" ontouchstart="sendServo('T', 180)" ontouchend="sendServo('T', 90)">UP</button>
                    <button class="btn" style="flex:1; height: 50px; font-size: 18px; border-color: var(--danger); color: var(--danger);" onclick="sendServo('T', 90)">STOP</button>
                    <button class="btn" style="flex:1; height: 50px; font-size: 18px;" onmousedown="sendServo('T', 0)" onmouseup="sendServo('T', 90)" ontouchstart="sendServo('T', 0)" ontouchend="sendServo('T', 90)">DOWN</button>
                </div>
            </div>
        </div>

        <!-- Telemetry & Video Panel -->
        <div class="panel">
            <div class="video-container">
                <iframe id="camStream" src="" scrolling="no"></iframe>
                <div class="slider-container" style="position:absolute; right:12px; top:12px; width:320px;">
                  <label>Camera IP Address</label>
                  <div style="display:flex; gap:10px;">
                      <input id="camIpInput" type="text" placeholder="192.168.1.101"
                      style="flex:1; padding:8px; border-radius:6px; border:none;">
                      <button class="btn" style="height:40px;" onclick="setCameraIP()">SET</button>
                  </div>
              </div>
            </div>

            <h3 style="margin-top:0; color:var(--success);">Telemetry & Security</h3>

            <div class="status-row">
                <span>Anti-Theft System</span>
                <label class="switch">
                    <input type="checkbox" id="alarmToggle" onchange="toggleAlarm(this.checked)">
                    <span class="slider"></span>
                </label>
            </div>

            <div class="status-row">
                <span>Fire Detection</span>
                <span id="fireStatus" class="badge safe">NORMAL</span>
            </div>

            <div class="status-row">
                <span>Intruder Alert</span>
                <span id="theftStatus" class="badge safe">CLEAR</span>
            </div>

            <div class="status-row">
                <span>Nearest Obstacle</span>
                <span id="distStatus" style="color: var(--text-muted); font-family: monospace;">--- cm</span>
            </div>
        </div>
    </div>

    <script>
        function sendCommand(cmd) { fetch('/cmd?c=' + cmd); }
        function sendServo(axis, val) { fetch('/cmd?c=' + axis + val); }
        function toggleAlarm(enabled) { fetch('/cmd?c=A' + (enabled ? '1' : '0')); }
        function toggleAuto(enabled) { fetch('/cmd?c=O' + (enabled ? '1' : '0')); }
        function toggleRelay(enabled) { fetch('/cmd?c=E' + (enabled ? '1' : '0')); }

        function setCameraIP() {
          const ip = document.getElementById("camIpInput").value;
          fetch('/setcam?ip=' + encodeURIComponent(ip))
          .then(() => {
              document.getElementById("camStream").src = "http://" + ip + "/";
          }).catch(e => console.log('SetCam err', e));
      }

      function loadCamera() {
          fetch('/camip')
          .then(r => r.text())
          .then(ip => {
              // Ensure non-empty
              if(ip && ip.trim().length > 0) {
                  document.getElementById("camStream").src = "http://" + ip + "/";
                  document.getElementById("camIpInput").value = ip;
              }
          }).catch(e => console.log('Load cam ip err', e));
      }

      window.onload = loadCamera;

        // Periodic telemetry fetch
        setInterval(() => {
            fetch('/telemetry')
                .then(r => r.json())
                .then(data => {
                    const fireEl = document.getElementById('fireStatus');
                    if(data.fire) { fireEl.className = 'badge alert'; fireEl.innerText = 'FIRE DETECTED!'; }
                    else { fireEl.className = 'badge safe'; fireEl.innerText = 'NORMAL'; }

                    const theftEl = document.getElementById('theftStatus');
                    if(data.alarmEnabled) {
                        document.getElementById('alarmToggle').checked = true;
                        if(data.theft) { theftEl.className = 'badge alert'; theftEl.innerText = 'INTRUDER!'; }
                        else { theftEl.className = 'badge safe'; theftEl.innerText = 'ARMED / CLEAR'; }
                    } else {
                        document.getElementById('alarmToggle').checked = false;
                        theftEl.className = 'badge'; theftEl.innerText = 'OFF';
                        theftEl.style.background = 'rgba(255,255,255,0.1)';
                        theftEl.style.color = 'var(--text-muted)';
                    }

                    document.getElementById('autoToggle').checked = data.autoRoamEnabled;
                    document.getElementById('relayToggle').checked = data.relayEnabled;
                    document.getElementById('distStatus').innerText = data.distance + ' cm';
                })
                .catch(e => console.log('Telemetry err'));
        }, 1000);
    </script>
</body>
</html>
)rawliteral";

void setup() {
  Serial.begin(115200); // Debugging via USB

  // Initialize I2C Bus as Master (SDA=21, SCL=22)
  Wire.begin();

  WiFi.mode(WIFI_STA);
  WiFi.begin(ssid, password);
  Serial.println("Connecting to WiFi...");

  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.println("\nWiFi Connected.");
  Serial.print("Web Server IP: ");
  Serial.println(WiFi.localIP());

  // ====== ROUTES ======
  server.on("/", []() { server.send(200, "text/html", INDEX_HTML); });

  // Handle ?c=F commands
  server.on("/cmd", []() {
    if (server.hasArg("c")) {
      String c = server.arg("c");

      // Send command over I2C
      Wire.beginTransmission(NANO_I2C_ADDR);
      Wire.print(c);
      byte error = Wire.endTransmission();

      if (error == 0) {
        Serial.println("I2C SENT: " + c);
      } else {
        Serial.print("I2C ERROR NO: ");
        Serial.println(error);
      }

      if (c == "A1")
        alarmEnabled = true;
      else if (c == "A0")
        alarmEnabled = false;
      else if (c == "O1")
        autoRoamEnabled = true;
      else if (c == "O0")
        autoRoamEnabled = false;
      else if (c == "E1")
        relayEnabled = true;
      else if (c == "E0")
        relayEnabled = false;

      server.send(200, "text/plain", "OK");
    } else {
      server.send(400, "text/plain", "Bad Request");
    }
  });

  // Return telemetry JSON
  server.on("/telemetry", []() {
    DynamicJsonDocument doc(256);
    doc["fire"] = isFire;
    doc["theft"] = isTheft;
    doc["distance"] = currentDistance;
    doc["alarmEnabled"] = alarmEnabled;
    doc["autoRoamEnabled"] = autoRoamEnabled;
    doc["relayEnabled"] = relayEnabled;

    String out;
    serializeJson(doc, out);
    server.send(200, "application/json", out);
  });

  server.on("/camip", []() {
    server.send(200, "text/plain", cameraIP);
  });

  // Set camera IP
  server.on("/setcam", []() {
    if (server.hasArg("ip")) {
      cameraIP = server.arg("ip");
      Serial.println("Camera IP set to: " + cameraIP);
      server.send(200, "text/plain", "OK");
    } else {
      server.send(400, "text/plain", "No IP");
    }
  });

  server.begin();
}

void loop() {
  server.handleClient();

  // Read Telemetry from Nano via I2C every 500ms
  static unsigned long lastI2cTime = 0;
  if (millis() - lastI2cTime > 500) {
    lastI2cTime = millis();

    // Request 4 bytes: [isFire] [isTheft] [distHigh] [distLow]
    Wire.requestFrom(NANO_I2C_ADDR, 4);

    if (Wire.available() == 4) {
      isFire = (Wire.read() == 1);
      isTheft = (Wire.read() == 1);
      byte highB = Wire.read();
      byte lowB = Wire.read();
      currentDistance = (highB << 8) | lowB;

      // Handle Push Notifications
      unsigned long currentMillis = millis();

      // Fire Alert
      if (isFire && (currentMillis - lastFireAlertTime >= ALERT_COOLDOWN_MS ||
                     lastFireAlertTime == 0)) {
        sendNtfyAlert("🔥 FIRE EMERGENCY!",
                      "Flame sensors have detected a possible fire at the "
                      "robot's location! Dispatch units immediately.",
                      "fire,rotating_light", "urgent");
        lastFireAlertTime = currentMillis;
      }

      // Intruder Alert
      if (isTheft && alarmEnabled &&
          (currentMillis - lastTheftAlertTime >= ALERT_COOLDOWN_MS ||
           lastTheftAlertTime == 0)) {
        sendNtfyAlert("🚨 INTRUDER DETECTED!",
                      "Anti-theft radar triggered by movement within " +
                          String(currentDistance) + " cm of the robot.",
                      "warning,policeman", "high");
        lastTheftAlertTime = currentMillis;
      }
    }
  }
}
