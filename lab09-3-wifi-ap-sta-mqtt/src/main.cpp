#include <Arduino.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <Preferences.h>
#include <SPIFFS.h>
#include <FS.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <PubSubClient.h>
#include <WebServer.h>
#include <ArduinoJson.h>

// ---------------- 1. ขาอุปกรณ์ ----------------
#define POT_PIN 36
#define LED_PIN 5
#define SW2_PIN 32
#define SW3_PIN 33
#define SW4_PIN 34

// ---------------- 2-4. Wi-Fi (STA + AP) and MQTT HiveMQ Cloud ----------------
// Credentials live in include/secrets.h (not committed).
// Copy include/secrets.example.h to include/secrets.h and fill in your own values.
#include "secrets.h"

// STA: ไปเกาะเน็ตเขา
const char* sta_ssid = WIFI_SSID;
const char* sta_password = WIFI_PASSWORD;

// AP: ปล่อยเน็ตเอง
const char* ap_ssid = AP_SSID;
const char* ap_password = AP_PASSWORD;
WebServer server(80); // สร้าง Web Server พอร์ต 80

const char* mqtt_server = MQTT_HOST;
const int mqtt_port = 8883;
const char* mqtt_user = MQTT_USER;
const char* mqtt_password = MQTT_PASSWORD;
const char* base_topic = MQTT_BASE_TOPIC;

String topic_data = String(base_topic) + "/data";
String topic_cmd = String(base_topic) + "/cmd";
String topic_status = String(base_topic) + "/status";

WiFiClientSecure espClient;
PubSubClient client(espClient);
unsigned long lastMsgTime = 0;
unsigned long lastReconnectAttempt = 0;

// ---------------- 5. จอ OLED และตัวแปรระบบ ----------------
#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, -1);

Preferences preferences;
bool ledState = false;
uint8_t pwmValue = 0;
bool loggingState = true;
unsigned long logCount = 0;

const int pwmChannel = 0;
const int pwmFreq = 5000;
const int pwmResolution = 8;

bool lastSW2 = HIGH, lastSW3 = HIGH, lastSW4 = HIGH;
unsigned long pressTimeSW4 = 0;
bool isPressingSW4 = false;
unsigned long lastDebounceTime = 0;
const unsigned long debounceDelay = 50;


// ================= หน้าเว็บ HTML (Pink Theme ของ Lab 9B) =================
const char index_html[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html lang="en">
<head>
  <meta charset="UTF-8" />
  <meta name="viewport" content="width=device-width, initial-scale=1.0" />
  <title>ESP32 Lab 09C - AP/STA Web Server</title>
  <style>
    :root { --bg: #fdf2f8; --card: #ffffff; --text: #4c1d95; --muted: #db2777; --line: #fbcfe8; --ok: #10b981; --bad: #f43f5e; --accent: #ec4899; --accent-hover: #db2777; --shadow: 0 4px 15px rgba(236, 72, 153, 0.15); }
    * { box-sizing: border-box; } body { margin: 0; font-family: 'Segoe UI', Tahoma, Geneva, Verdana, sans-serif; background: var(--bg); color: var(--text); } .wrap { max-width: 1100px; margin: 0 auto; padding: 24px; } .top { display: flex; justify-content: space-between; align-items: flex-start; gap: 16px; margin-bottom: 18px; } h1 { margin: 0 0 6px; font-size: 28px; color: #831843; font-weight: 800; } .sub { color: var(--muted); font-size: 14px; font-weight: 600; } .pill { display: inline-flex; align-items: center; gap: 8px; border: 1px solid var(--line); background: var(--card); border-radius: 999px; padding: 8px 14px; font-size: 14px; font-weight: bold; white-space: nowrap; box-shadow: var(--shadow); } .dot { width: 12px; height: 12px; border-radius: 50%; background: var(--bad); } .dot.ok { background: var(--ok); box-shadow: 0 0 8px var(--ok); } .grid { display: grid; grid-template-columns: repeat(4, 1fr); gap: 16px; } .card { background: var(--card); border: 1px solid var(--line); border-radius: 16px; padding: 18px; min-height: 108px; box-shadow: var(--shadow); transition: transform 0.2s; } .card:hover { transform: translateY(-3px); border-color: var(--accent); } .label { color: var(--muted); font-size: 13px; font-weight: 700; text-transform: uppercase; margin-bottom: 10px; letter-spacing: 0.5px; } .value { font-size: 30px; font-weight: 800; word-break: break-word; color: #831843; } .unit { font-size: 14px; font-weight: 600; color: #f472b6; } .section { margin-top: 20px; background: var(--card); border: 1px solid var(--line); border-radius: 16px; padding: 20px; box-shadow: var(--shadow); } .section h2 { font-size: 20px; margin: 0 0 16px; color: #831843; border-bottom: 2px solid #fce7f3; padding-bottom: 8px; } .row { display: flex; flex-wrap: wrap; align-items: center; gap: 12px; margin: 12px 0; } button { border: 0; border-radius: 12px; padding: 12px 18px; background: var(--accent); color: white; font-weight: bold; cursor: pointer; transition: all 0.2s; } button:hover { background: var(--accent-hover); transform: scale(1.02); } button.secondary { background: #fdf2f8; color: #db2777; border: 1px solid #fbcfe8; } button.secondary:hover { background: #fce7f3; } button.danger { background: #ffe4e6; color: #e11d48; border: 1px solid #fecdd3; } button.danger:hover { background: #fecdd3; } input[type="range"] { width: min(420px, 100%); accent-color: var(--accent); } .kv { display: grid; grid-template-columns: 180px 1fr; gap: 10px 16px; font-size: 15px; } .kv div:nth-child(odd) { color: var(--muted); font-weight: 600; } .kv div:nth-child(even) { font-weight: bold; color: #831843; } .note { margin-top: 16px; padding: 14px; background: #fdf2f8; border: 1px solid #fbcfe8; border-radius: 12px; font-size: 13px; color: #9d174d; } #logContent { background: #fff1f2; color: #831843; padding: 16px; border-radius: 12px; border: 1px solid #fecdd3; max-height: 250px; overflow-y: auto; font-size: 13px; font-family: monospace; white-space: pre-wrap; margin-top: 12px; } @media (max-width: 850px) { .grid { grid-template-columns: repeat(2, 1fr); } } @media (max-width: 520px) { .wrap { padding: 14px; } .grid { grid-template-columns: 1fr; } .top { flex-direction: column; } .kv { grid-template-columns: 1fr; } }
  </style>
</head>
<body>
<div class="wrap">
  <div class="top">
    <div><h1>ESP32 Lab 09C</h1><div class="sub">Wi-Fi AP/STA + Web Server + MQTT</div></div>
    <div class="pill"><span id="statusDot" class="dot"></span><span id="serverStatus">DISCONNECTED</span></div>
  </div>
  <div class="grid">
    <div class="card"><div class="label">ADC (POT)</div><div class="value"><span id="adc">0</span> <span class="unit">/ 4095</span></div></div>
    <div class="card"><div class="label">POT Voltage</div><div class="value"><span id="potVoltage">0.00</span> <span class="unit">V</span></div></div>
    <div class="card"><div class="label">Saved PWM</div><div class="value"><span id="pwm">0</span> <span class="unit">/ 255</span></div></div>
    <div class="card"><div class="label">PWM Equivalent</div><div class="value"><span id="pwmVoltage">0.00</span> <span class="unit">V</span></div></div>
    <div class="card"><div class="label">LED</div><div class="value" id="led">OFF</div></div>
    <div class="card"><div class="label">Logging</div><div class="value" id="logging">OFF</div></div>
    <div class="card"><div class="label">Log Count</div><div class="value" id="logCount">0</div></div>
    <div class="card"><div class="label">Uptime</div><div class="value" id="uptime">00:00</div></div>
  </div>
  <div class="section">
    <h2>Network Status</h2>
    <div class="kv">
      <div>AP SSID</div><div id="apSSID">-</div><div>AP IP Address</div><div id="apIP">-</div>
      <div>STA IP (Internet)</div><div id="staIP">-</div><div>MQTT Connected</div><div id="mqttState">-</div>
    </div>
  </div>
  <div class="section">
    <h2>Remote Control</h2>
    <div class="row">
      <button onclick="postCommand('/api/led')">Toggle LED</button>
      <button class="secondary" onclick="postCommand('/api/logging')">Toggle Logging</button>
      <button class="danger" onclick="if(confirm('Delete all records in log.csv?')) postCommand('/api/delete-log')">Delete Log</button>
    </div>
    <div class="row">
      <strong style="color:#db2777;">PWM:</strong>
      <input id="pwmSlider" type="range" min="0" max="255" value="0" oninput="handleSlider(this.value)">
      <span id="sliderValue" style="font-weight:bold; color:#831843; width:30px;">0</span>
      <button onclick="savePWM()">Save PWM</button>
    </div>
  </div>
  <div class="section">
    <h2>SPIFFS Log Data (/log.csv)</h2>
    <div class="row"><button onclick="fetchLog()">Refresh Log</button><button class="secondary" onclick="window.open('/log.csv', '_blank')">Open in New Tab</button></div>
    <pre id="logContent">กำลังโหลดข้อมูล Log...</pre>
  </div>
</div>
<script>
let lockSlider = false;
let syncLockTimer = null;
function handleSlider(val) {
  document.getElementById('sliderValue').textContent = val;
  lockSlider = true; 
  clearTimeout(syncLockTimer);
  syncLockTimer = setTimeout(() => { lockSlider = false; }, 5000); 
}
function savePWM() {
  const val = document.getElementById('pwmSlider').value;
  postCommand('/api/pwm?value=' + val);
  clearTimeout(syncLockTimer);
  lockSlider = false;
}
function setConnected(ok) {
  document.getElementById('statusDot').className = ok ? 'dot ok' : 'dot';
  document.getElementById('serverStatus').textContent = ok ? 'CONNECTED' : 'DISCONNECTED';
  document.getElementById('serverStatus').style.color = ok ? 'var(--ok)' : 'var(--bad)';
}
function render(d) {
  document.getElementById('adc').textContent = d.adc ?? 0;
  document.getElementById('potVoltage').textContent = Number(d.potVoltage ?? 0).toFixed(2);
  document.getElementById('pwm').textContent = d.pwm ?? 0;
  document.getElementById('pwmVoltage').textContent = Number(d.pwmVoltage ?? 0).toFixed(2);
  document.getElementById('led').textContent = d.led ? 'ON' : 'OFF';
  document.getElementById('logging').textContent = d.logging ? 'ON' : 'OFF';
  document.getElementById('logCount').textContent = d.logCount ?? 0;
  document.getElementById('uptime').textContent = d.uptime ?? '-';
  document.getElementById('apSSID').textContent = d.apSSID ?? '-';
  document.getElementById('apIP').textContent = d.apIP ?? '-';
  document.getElementById('staIP').textContent = d.staIP ?? '-';
  document.getElementById('mqttState').textContent = d.mqtt ? 'YES' : 'NO';
  if (!lockSlider) {
    document.getElementById('pwmSlider').value = d.pwm ?? 0;
    document.getElementById('sliderValue').textContent = d.pwm ?? 0;
  }
}
async function updateStatus() {
  try {
    const response = await fetch('/api/status', { cache: 'no-store' });
    if (!response.ok) throw new Error('HTTP error');
    const data = await response.json();
    render(data);
    setConnected(true);
  } catch (e) { setConnected(false); }
}
async function postCommand(url) {
  try {
    await fetch(url, { method: 'POST' });
    if(url.includes('delete-log')) document.getElementById('logContent').textContent = "Time,ADC,PWM,Voltage,LED_State\n";
    updateStatus();
  } catch (e) { setConnected(false); }
}
async function fetchLog() {
  try {
    document.getElementById('logContent').textContent = "กำลังโหลดข้อมูล...";
    const res = await fetch('/log.csv', { cache: 'no-store' });
    if(res.ok) {
      const text = await res.text();
      const logEl = document.getElementById('logContent');
      logEl.textContent = text || "ไม่มีข้อมูลใน Log";
      logEl.scrollTop = logEl.scrollHeight;
    }
  } catch(e) {}
}
updateStatus();
setInterval(updateStatus, 1000); 
fetchLog();
</script>
</body>
</html>
)rawliteral";


// ================= ระบบบันทึก Log =================
void appendLog(int adc, int pwm, float vol, bool state) {
  if (!loggingState) return;
  File file = SPIFFS.open("/log.csv", FILE_APPEND);
  if (file) {
    unsigned long t = millis() / 1000;
    char timeStr[6];
    sprintf(timeStr, "%02ld:%02ld", (t / 60) % 100, t % 60);
    char logLine[64];
    sprintf(logLine, "%s,%d,%d,%.2f,%s", timeStr, adc, pwm, vol, state ? "ON" : "OFF");
    file.println(logLine);
    file.close();
    logCount++;
  }
}


// ================= ระบบ Web Server API =================
void handleRoot() { server.send(200, "text/html", index_html); }

void handleStatus() {
  int potValue = analogRead(POT_PIN);
  unsigned long t = millis() / 1000;
  char timeStr[6];
  sprintf(timeStr, "%02ld:%02ld", (t / 60) % 100, t % 60);

  StaticJsonDocument<256> doc;
  doc["adc"] = potValue;
  doc["potVoltage"] = (potValue / 4095.0) * 3.3;
  doc["pwm"] = pwmValue;
  doc["pwmVoltage"] = (pwmValue / 255.0) * 3.3;
  doc["led"] = ledState;
  doc["logging"] = loggingState;
  doc["logCount"] = logCount;
  doc["uptime"] = timeStr;
  doc["apSSID"] = ap_ssid;
  doc["apIP"] = WiFi.softAPIP().toString();
  doc["staIP"] = WiFi.status() == WL_CONNECTED ? WiFi.localIP().toString() : "--";
  doc["mqtt"] = client.connected();

  String jsonResponse;
  serializeJson(doc, jsonResponse);
  server.send(200, "application/json", jsonResponse);
}

void processCommandAction(String cmd, int val = -1) {
  int potValue = analogRead(POT_PIN);
  float vol = (potValue / 4095.0) * 3.3;

  if (cmd == "led") {
    ledState = !ledState;
    preferences.putBool("ledState", ledState);
    if (ledState) ledcWrite(pwmChannel, 255 - pwmValue); else ledcWrite(pwmChannel, 255);
    appendLog(potValue, pwmValue, vol, ledState);
  } else if (cmd == "logging") {
    loggingState = !loggingState;
  } else if (cmd == "pwm" && val >= 0) {
    pwmValue = val;
    preferences.putUChar("pwmValue", pwmValue);
    if (ledState) ledcWrite(pwmChannel, 255 - pwmValue);
    appendLog(potValue, pwmValue, vol, ledState);
  } else if (cmd == "deleteLog") {
    SPIFFS.remove("/log.csv");
    File file = SPIFFS.open("/log.csv", FILE_WRITE);
    if (file) { file.println("Time,ADC,PWM,Voltage,LED_State"); file.close(); }
    logCount = 0;
  }
}

void handleToggleLed() { processCommandAction("led"); server.send(200, "text/plain", "OK"); }
void handleToggleLogging() { processCommandAction("logging"); server.send(200, "text/plain", "OK"); }
void handleSavePwm() {
  if (server.hasArg("value")) processCommandAction("pwm", server.arg("value").toInt());
  server.send(200, "text/plain", "OK");
}
void handleDeleteLog() { processCommandAction("deleteLog"); server.send(200, "text/plain", "OK"); }
void handleGetLog() {
  File file = SPIFFS.open("/log.csv", "r");
  if (!file) { server.send(404, "text/plain", "Not found"); return; }
  server.streamFile(file, "text/csv");
  file.close();
}


// ================= ระบบ MQTT HiveMQ =================
void mqttCallback(char* topic, byte* payload, unsigned int length) {
  String messageTemp;
  for (int i = 0; i < length; i++) messageTemp += (char)payload[i];
  
  StaticJsonDocument<256> doc;
  if (deserializeJson(doc, messageTemp)) return;

  String cmd = doc["cmd"].as<String>();
  if (cmd == "pwm" && doc.containsKey("value")) {
    processCommandAction(cmd, doc["value"].as<int>());
  } else {
    processCommandAction(cmd);
  }
}

boolean mqttReconnect() {
  String clientId = "ESP32Client-" + String(random(0xffff), HEX);
  if (client.connect(clientId.c_str(), mqtt_user, mqtt_password, topic_status.c_str(), 0, true, "offline")) {
    client.publish(topic_status.c_str(), "online", true); 
    client.subscribe(topic_cmd.c_str()); 
    return true;
  }
  return false;
}

void handleMQTT() {
  if (WiFi.status() != WL_CONNECTED) return; 
  if (!client.connected()) {
    if (millis() - lastReconnectAttempt > 5000) { 
      lastReconnectAttempt = millis();
      if (mqttReconnect()) lastReconnectAttempt = 0;
    }
  } else {
    client.loop();
  }
}

void publishData() {
  if (!client.connected()) return;
  if (millis() - lastMsgTime > 1000) { 
    lastMsgTime = millis();
    int potValue = analogRead(POT_PIN);
    
    StaticJsonDocument<512> doc;
    doc["adc"] = potValue;
    doc["voltage"] = (potValue / 4095.0) * 3.3;
    doc["pwm"] = pwmValue;
    doc["led"] = ledState; 
    doc["logging"] = loggingState;
    doc["logCount"] = logCount;
    
    char timeStr[6];
    sprintf(timeStr, "%02ld:%02ld", (millis() / 1000 / 60) % 100, (millis() / 1000) % 60);
    doc["uptime"] = timeStr;
    doc["staConnected"] = true;
    doc["staIP"] = WiFi.localIP().toString();
    doc["rssi"] = WiFi.RSSI();
    doc["mqtt"] = true;

    char jsonBuffer[512];
    serializeJson(doc, jsonBuffer);
    client.publish(topic_data.c_str(), jsonBuffer);
  }
}


// ================= SETUP =================
void setup() {
  Serial.begin(115200);

  pinMode(SW2_PIN, INPUT); pinMode(SW3_PIN, INPUT); pinMode(SW4_PIN, INPUT);
  pinMode(LED_PIN, OUTPUT);
  ledcSetup(pwmChannel, pwmFreq, pwmResolution);
  ledcAttachPin(LED_PIN, pwmChannel);

  if (!display.begin(SSD1306_SWITCHCAPVCC, 0x3C)) Serial.println(F("OLED failed"));
  display.clearDisplay(); display.setTextColor(WHITE);

  preferences.begin("ledPref", false);
  ledState = preferences.getBool("ledState", false);
  pwmValue = preferences.getUChar("pwmValue", 0);
  if (ledState) ledcWrite(pwmChannel, 255 - pwmValue); else ledcWrite(pwmChannel, 255);

  if (!SPIFFS.begin(true)) {
    Serial.println("SPIFFS Mount Failed");
  } else {
    if (!SPIFFS.exists("/log.csv")) {
      File file = SPIFFS.open("/log.csv", FILE_WRITE);
      file.println("Time,ADC,PWM,Voltage,LED_State"); file.close();
    } else {
      File file = SPIFFS.open("/log.csv", FILE_READ);
      if (file) {
        file.readStringUntil('\n'); 
        while (file.available()) {
          String line = file.readStringUntil('\n');
          line.trim();
          if (line.length() > 0) logCount++;
        }
        file.close();
      }
    }
  }

  // หัวใจของ Lab 9C: สั่งให้เป็นทั้งคนเกาะเน็ต (STA) และคนปล่อยเน็ต (AP)
  WiFi.mode(WIFI_AP_STA);
  WiFi.softAP(ap_ssid, ap_password);
  WiFi.begin(sta_ssid, sta_password);
  Serial.print("AP IP: "); Serial.println(WiFi.softAPIP());

  // ผูก Route Web Server
  server.on("/", HTTP_GET, handleRoot);
  server.on("/api/status", HTTP_GET, handleStatus);
  server.on("/api/led", HTTP_POST, handleToggleLed);
  server.on("/api/logging", HTTP_POST, handleToggleLogging);
  server.on("/api/pwm", HTTP_POST, handleSavePwm);
  server.on("/api/delete-log", HTTP_POST, handleDeleteLog);
  server.on("/log.csv", HTTP_GET, handleGetLog);
  server.begin();

  // ผูกค่าย MQTT
  espClient.setInsecure(); 
  client.setServer(mqtt_server, mqtt_port);
  client.setCallback(mqttCallback);
}


// ================= LOOP =================
void loop() {
  int potValue = analogRead(POT_PIN);
  float currentVoltage = (potValue / 4095.0) * 3.3;

  server.handleClient(); // บริการคนเข้า Web Server
  handleMQTT();          // รักษาการเชื่อมต่อ MQTT
  publishData();         // อัปเดตข้อมูลขึ้น Dashboard HiveMQ

  // อ่านปุ่มกดบนบอร์ด
  bool sw2 = digitalRead(SW2_PIN);
  bool sw3 = digitalRead(SW3_PIN);
  bool sw4 = digitalRead(SW4_PIN);

  if (millis() - lastDebounceTime > debounceDelay) {
    if (sw2 == LOW && lastSW2 == HIGH) {
      processCommandAction("led");
      lastDebounceTime = millis();
    }
    if (sw3 == LOW && lastSW3 == HIGH) {
      processCommandAction("pwm", map(potValue, 0, 4095, 0, 255));
      lastDebounceTime = millis();
    }
    if (sw4 == LOW && lastSW4 == HIGH) { pressTimeSW4 = millis(); isPressingSW4 = true; }
    
    if (isPressingSW4 && sw4 == LOW) {
      if (millis() - pressTimeSW4 >= 3000) {
        processCommandAction("deleteLog");
        isPressingSW4 = false;
      }
    }
    if (sw4 == HIGH && lastSW4 == LOW) {
      if (isPressingSW4) { 
        unsigned long pressDuration = millis() - pressTimeSW4;
        if (pressDuration > 50 && pressDuration < 3000) processCommandAction("logging");
      }
      isPressingSW4 = false;
      lastDebounceTime = millis();
    }
  }
  
  lastSW2 = sw2; lastSW3 = sw3; lastSW4 = sw4;

  // อัปเดตหน้าจอ OLED
  static unsigned long lastDisplayTime = 0;
  if (millis() - lastDisplayTime > 100) {
    display.clearDisplay();
    display.setCursor(0, 0);
    
    int currentPwmNow = map(potValue, 0, 4095, 0, 255);
    
    // บรรทัด 1: เวลา, POT
    display.printf("%02ld:%02ld    POT: %04d\n\n", (millis() / 1000 / 60) % 100, (millis() / 1000) % 60, potValue);
    
    // บรรทัด 2: NOW, SAVE
    display.printf("NOW : %03d (%.2fV)\n", currentPwmNow, (currentPwmNow / 255.0) * 3.3);
    display.printf("SAVE: %03d (%.2fV)\n\n", pwmValue, (pwmValue / 255.0) * 3.3);
    
    // บรรทัด 3: แสดงสถานะการเกาะเน็ตบ้าน (STA) และ เซิร์ฟเวอร์ MQTT
    if (WiFi.status() == WL_CONNECTED) display.printf("STA:OK | MQTT:%s\n", client.connected() ? "OK" : "--");
    else display.printf("STA:-- | MQTT:--\n");
    
    // บรรทัด 4: แสดงสถานะ LED และ จำนวน Log
    display.printf("LED:%s | LOG:%04ld\n", ledState ? "ON " : "OFF", logCount);
    
    display.display();
    lastDisplayTime = millis();
  }
}