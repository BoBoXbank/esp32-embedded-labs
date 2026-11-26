#include <Arduino.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <Preferences.h>
#include <SPIFFS.h>
#include <FS.h>
#include <WiFi.h>
#include <WebServer.h> // ไลบรารีสำหรับสร้าง Web Server บนตัว ESP32
#include <ArduinoJson.h>

// ---------------- 1. กำหนดขาอุปกรณ์ (Hardware Pins) ----------------
#define POT_PIN 36 // ขาอ่านค่า Analog จากตัวต้านทานปรับค่าได้ (0-4095)
#define LED_PIN 5  // ขาควบคุมหลอดไฟ LED
#define SW2_PIN 32 // ขาปุ่มกด SW2
#define SW3_PIN 33 // ขาปุ่มกด SW3
#define SW4_PIN 34 // ขาปุ่มกด SW4

// ---------------- 2. ตั้งค่า Wi-Fi Access Point (โหมดปล่อยสัญญาณ) ----------------
// AP name/password live in include/secrets.h (not committed); see include/secrets.example.h
#include "secrets.h"
const char* ssid = AP_SSID;         // ชื่อ Wi-Fi ที่ ESP32 จะปล่อยออกมา
const char* password = AP_PASSWORD; // รหัสผ่านสำหรับเชื่อมต่อ Wi-Fi ของ ESP32 (อย่างน้อย 8 ตัว)
WebServer server(80); // สร้างออบเจ็กต์ Web Server ทำงานที่ Port 80 (พอร์ตมาตรฐานของ HTTP)

// ---------------- 3. กำหนดค่าจอ OLED ----------------
#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, -1); // สร้างออบเจ็กต์จอ OLED

// ---------------- 4. ตัวแปรระบบ และการเก็บข้อมูล ----------------
Preferences preferences; // ตัวแปรสำหรับเก็บข้อมูลถาวรขนาดเล็ก (เปิด/ปิดไฟ, ความสว่าง)
bool ledState = false; // เก็บสถานะไฟ LED (เปิด/ปิด)
uint8_t pwmValue = 0;  // เก็บค่าความสว่าง PWM (0-255)
bool loggingState = true; // เก็บสถานะว่าเปิดระบบบันทึก Log อยู่หรือไม่
unsigned long logCount = 0; // เก็บจำนวนบรรทัดของ Log ที่บันทึกไปแล้ว

// ตั้งค่าระบบ PWM ควบคุมไฟ LED
const int pwmChannel = 0;
const int pwmFreq = 5000;
const int pwmResolution = 8; // ความละเอียด 8-bit (ค่า 0 ถึง 255)

// ---------------- 5. ตัวแปรสำหรับปุ่มกด (Debounce) ----------------
bool lastSW2 = HIGH, lastSW3 = HIGH, lastSW4 = HIGH; // เก็บสถานะปุ่มกดครั้งก่อน
unsigned long pressTimeSW4 = 0; // จับเวลาการกดแช่ของ SW4
bool isPressingSW4 = false;     // สถานะว่ากำลังกด SW4 แช่อยู่ไหม
unsigned long lastDebounceTime = 0; // เวลาล่าสุดที่มีการกดปุ่ม (ใช้กันปุ่มเบิ้ล)
const unsigned long debounceDelay = 50; // หน่วงเวลา 50ms กันสัญญาณรบกวน


// ================= 6. หน้าเว็บ HTML ฝังในตัวแปร =================
// ตัวแปร PROGMEM นี้จะนำโค้ด HTML ทั้งหมดไปเก็บไว้ใน Flash Memory (แทน RAM) เพื่อประหยัดพื้นที่
// โค้ดส่วนนี้จะถูกส่งไปแสดงผลเมื่อผู้ใช้พิมพ์ IP 192.168.4.1 บนเบราว์เซอร์
const char index_html[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html lang="en">
<head>
  <meta charset="UTF-8" />
  <meta name="viewport" content="width=device-width, initial-scale=1.0" />
  <title>ESP32 Lab 09B - AP Web Server</title>
  <style>
    /* ... (โค้ด CSS สำหรับตกแต่งธีมสีชมพู) ... */
    :root { --bg: #fdf2f8; --card: #ffffff; --text: #4c1d95; --muted: #db2777; --line: #fbcfe8; --ok: #10b981; --bad: #f43f5e; --accent: #ec4899; --accent-hover: #db2777; --shadow: 0 4px 15px rgba(236, 72, 153, 0.15); }
    * { box-sizing: border-box; } body { margin: 0; font-family: 'Segoe UI', Tahoma, Geneva, Verdana, sans-serif; background: var(--bg); color: var(--text); } .wrap { max-width: 1100px; margin: 0 auto; padding: 24px; } .top { display: flex; justify-content: space-between; align-items: flex-start; gap: 16px; margin-bottom: 18px; } h1 { margin: 0 0 6px; font-size: 28px; color: #831843; font-weight: 800; } .sub { color: var(--muted); font-size: 14px; font-weight: 600; } .pill { display: inline-flex; align-items: center; gap: 8px; border: 1px solid var(--line); background: var(--card); border-radius: 999px; padding: 8px 14px; font-size: 14px; font-weight: bold; white-space: nowrap; box-shadow: var(--shadow); } .dot { width: 12px; height: 12px; border-radius: 50%; background: var(--bad); } .dot.ok { background: var(--ok); box-shadow: 0 0 8px var(--ok); } .grid { display: grid; grid-template-columns: repeat(4, 1fr); gap: 16px; } .card { background: var(--card); border: 1px solid var(--line); border-radius: 16px; padding: 18px; min-height: 108px; box-shadow: var(--shadow); transition: transform 0.2s; } .card:hover { transform: translateY(-3px); border-color: var(--accent); } .label { color: var(--muted); font-size: 13px; font-weight: 700; text-transform: uppercase; margin-bottom: 10px; letter-spacing: 0.5px; } .value { font-size: 30px; font-weight: 800; word-break: break-word; color: #831843; } .unit { font-size: 14px; font-weight: 600; color: #f472b6; } .section { margin-top: 20px; background: var(--card); border: 1px solid var(--line); border-radius: 16px; padding: 20px; box-shadow: var(--shadow); } .section h2 { font-size: 20px; margin: 0 0 16px; color: #831843; border-bottom: 2px solid #fce7f3; padding-bottom: 8px; } .row { display: flex; flex-wrap: wrap; align-items: center; gap: 12px; margin: 12px 0; } button { border: 0; border-radius: 12px; padding: 12px 18px; background: var(--accent); color: white; font-weight: bold; cursor: pointer; transition: all 0.2s; } button:hover { background: var(--accent-hover); transform: scale(1.02); } button.secondary { background: #fdf2f8; color: #db2777; border: 1px solid #fbcfe8; } button.secondary:hover { background: #fce7f3; } button.danger { background: #ffe4e6; color: #e11d48; border: 1px solid #fecdd3; } button.danger:hover { background: #fecdd3; } input[type="range"] { width: min(420px, 100%); accent-color: var(--accent); } .kv { display: grid; grid-template-columns: 180px 1fr; gap: 10px 16px; font-size: 15px; } .kv div:nth-child(odd) { color: var(--muted); font-weight: 600; } .kv div:nth-child(even) { font-weight: bold; color: #831843; } .note { margin-top: 16px; padding: 14px; background: #fdf2f8; border: 1px solid #fbcfe8; border-radius: 12px; font-size: 13px; color: #9d174d; } #logContent { background: #fff1f2; color: #831843; padding: 16px; border-radius: 12px; border: 1px solid #fecdd3; max-height: 250px; overflow-y: auto; font-size: 13px; font-family: monospace; white-space: pre-wrap; margin-top: 12px; } @media (max-width: 850px) { .grid { grid-template-columns: repeat(2, 1fr); } } @media (max-width: 520px) { .wrap { padding: 14px; } .grid { grid-template-columns: 1fr; } .top { flex-direction: column; } .kv { grid-template-columns: 1fr; } }
  </style>
</head>
<body>
<div class="wrap">
  <!-- โครงสร้าง HTML ที่จะถูกแสดงผลบนเบราว์เซอร์ของผู้ใช้ -->
  <div class="top">
    <div><h1>ESP32 Lab 09B</h1><div class="sub">Wi-Fi Access Point + Embedded Web Server (Pink Theme)</div></div>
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
    <h2>AP Network</h2>
    <div class="kv">
      <div>AP SSID</div><div id="apSSID">-</div><div>AP IP Address</div><div id="apIP">-</div><div>Connected Clients</div><div id="clients">0</div>
    </div>
  </div>
  <div class="section">
    <h2>Remote Control</h2>
    <div class="row">
      <!-- ปุ่มสั่งงาน: เมื่อกด จะเรียกฟังก์ชัน postCommand วิ่งไปหา /api/... บนบอร์ด ESP32 -->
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
// โค้ด JavaScript ฝั่งเบราว์เซอร์ ทำหน้าที่ดึงข้อมูลจากบอร์ดและส่งคำสั่ง
let lockSlider = false;
let syncLockTimer = null;

function handleSlider(val) {
  document.getElementById('sliderValue').textContent = val;
  lockSlider = true; // ล็อกสไลเดอร์ตอนกำลังลาก
  clearTimeout(syncLockTimer);
  syncLockTimer = setTimeout(() => { lockSlider = false; }, 5000); 
}

function savePWM() {
  const val = document.getElementById('pwmSlider').value;
  postCommand('/api/pwm?value=' + val); // ส่งคำสั่งเซฟ PWM ไปที่บอร์ด
  clearTimeout(syncLockTimer);
  lockSlider = false;
}

function setConnected(ok) {
  document.getElementById('statusDot').className = ok ? 'dot ok' : 'dot';
  document.getElementById('serverStatus').textContent = ok ? 'CONNECTED' : 'DISCONNECTED';
  document.getElementById('serverStatus').style.color = ok ? 'var(--ok)' : 'var(--bad)';
}

function render(d) {
  // นำข้อมูล JSON ที่ดึงมาจากบอร์ด มายัดใส่ใน HTML ให้คนดู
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
  document.getElementById('clients').textContent = d.clients ?? 0;
  if (!lockSlider) {
    document.getElementById('pwmSlider').value = d.pwm ?? 0;
    document.getElementById('sliderValue').textContent = d.pwm ?? 0;
  }
}

async function updateStatus() {
  // ฟังก์ชันยิง Request ไปขอข้อมูลจาก /api/status ทุกๆ 1 วินาที
  try {
    const response = await fetch('/api/status', { cache: 'no-store' });
    if (!response.ok) throw new Error('HTTP error');
    const data = await response.json();
    render(data);
    setConnected(true);
  } catch (e) {
    setConnected(false);
  }
}

async function postCommand(url) {
  // ฟังก์ชันยิงคำสั่ง (POST) ไปที่ API ของบอร์ด
  try {
    await fetch(url, { method: 'POST' });
    if(url.includes('delete-log')) document.getElementById('logContent').textContent = "Time,ADC,PWM,Voltage,LED_State\n";
    updateStatus();
  } catch (e) { setConnected(false); }
}

async function fetchLog() {
  // ฟังก์ชันดาวน์โหลดไฟล์ log.csv จากบอร์ดมาแสดงในกล่อง
  try {
    document.getElementById('logContent').textContent = "กำลังโหลดข้อมูล...";
    const res = await fetch('/log.csv', { cache: 'no-store' });
    if(res.ok) {
      const text = await res.text();
      const logEl = document.getElementById('logContent');
      logEl.textContent = text || "ไม่มีข้อมูลใน Log";
      logEl.scrollTop = logEl.scrollHeight;
    }
  } catch(e) { document.getElementById('logContent').textContent = "ไม่สามารถโหลดข้อมูล Log ได้"; }
}

updateStatus();
setInterval(updateStatus, 1000); // ดึงข้อมูลใหม่ทุก 1 วินาทีแบบไม่ต้องกด Refresh หน้าเว็บ
fetchLog();
</script>
</body>
</html>
)rawliteral";


// ================= 7. ฟังก์ชันบันทึก Log =================
// ฟังก์ชันนี้จะถูกเรียกเมื่อบอร์ดมีการเปลี่ยนแปลงสถานะ (กดสวิตช์ หรือสั่งจากหน้าเว็บ)
// ทำหน้าที่เขียนข้อมูลเก็บลงไปในไฟล์ /log.csv ภายในหน่วยความจำ SPIFFS
void appendLog(int adc, int pwm, float vol, bool state) {
  if (!loggingState) return; // ถ้าไม่ได้เปิด Logging ให้ข้ามไป
  File file = SPIFFS.open("/log.csv", FILE_APPEND); // เปิดไฟล์เขียนต่อท้าย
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


// ================= 8. ฟังก์ชัน API สำหรับ Web Server =================
// ชุดฟังก์ชันเหล่านี้คือ "หลังบ้าน (Backend)" ของ ESP32 ที่รอรับคำสั่งจากหน้าเว็บ

// 8.1 ฟังก์ชัน handleRoot: ทำงานเมื่อเบราว์เซอร์เข้ามาที่ URL: http://192.168.4.1/
void handleRoot() {
  server.send(200, "text/html", index_html); // ส่งโค้ด HTML ที่ฝังไว้ข้างบนกลับไปให้เบราว์เซอร์แสดงผล
}

// 8.2 ฟังก์ชัน handleStatus: ทำงานเมื่อเบราว์เซอร์ขอข้อมูลที่ URL: http://192.168.4.1/api/status
void handleStatus() {
  int potValue = analogRead(POT_PIN);
  float potVoltage = (potValue / 4095.0) * 3.3;
  float pwmVoltage = (pwmValue / 255.0) * 3.3;
  unsigned long t = millis() / 1000;
  char timeStr[6];
  sprintf(timeStr, "%02ld:%02ld", (t / 60) % 100, t % 60);

  // นำข้อมูลฮาร์ดแวร์มาแพ็กรวมกันเป็นก้อน JSON
  StaticJsonDocument<256> doc;
  doc["adc"] = potValue;
  doc["potVoltage"] = potVoltage;
  doc["pwm"] = pwmValue;
  doc["pwmVoltage"] = pwmVoltage;
  doc["led"] = ledState;
  doc["logging"] = loggingState;
  doc["logCount"] = logCount;
  doc["uptime"] = timeStr;
  doc["apSSID"] = ssid;
  doc["apIP"] = WiFi.softAPIP().toString();
  doc["clients"] = WiFi.softAPgetStationNum(); // นับจำนวนเครื่องที่มาเกาะ Wi-Fi ของเรา

  String jsonResponse;
  serializeJson(doc, jsonResponse);
  server.send(200, "application/json", jsonResponse); // ส่งก้อน JSON คืนกลับไปให้หน้าเว็บ
}

// 8.3 ฟังก์ชันรับคำสั่ง Toggle LED จากหน้าเว็บ
void handleToggleLed() {
  ledState = !ledState; // สลับสถานะ
  preferences.putBool("ledState", ledState); // เซฟ
  if (ledState) ledcWrite(pwmChannel, 255 - pwmValue);
  else ledcWrite(pwmChannel, 255);
  
  int potValue = analogRead(POT_PIN);
  float currentVoltage = (potValue / 4095.0) * 3.3;
  appendLog(potValue, pwmValue, currentVoltage, ledState); // บันทึก Log
  
  server.send(200, "text/plain", "OK"); // ตอบกลับเบราว์เซอร์ว่าทำสำเร็จ
}

// 8.4 ฟังก์ชันรับคำสั่ง Toggle Logging จากหน้าเว็บ
void handleToggleLogging() {
  loggingState = !loggingState;
  server.send(200, "text/plain", "OK");
}

// 8.5 ฟังก์ชันรับคำสั่ง ปรับ PWM จากหน้าเว็บ
void handleSavePwm() {
  if (server.hasArg("value")) { // เช็คว่ามีค่า value แนบมากับ URL หรือไม่ (เช่น /api/pwm?value=128)
    pwmValue = server.arg("value").toInt();
    preferences.putUChar("pwmValue", pwmValue);
    if (ledState) ledcWrite(pwmChannel, 255 - pwmValue);
    
    int potValue = analogRead(POT_PIN);
    float currentVoltage = (potValue / 4095.0) * 3.3;
    appendLog(potValue, pwmValue, currentVoltage, ledState);
  }
  server.send(200, "text/plain", "OK");
}

// 8.6 ฟังก์ชันรับคำสั่ง ลบ Log
void handleDeleteLog() {
  SPIFFS.remove("/log.csv");
  File file = SPIFFS.open("/log.csv", FILE_WRITE);
  if (file) {
    file.println("Time,ADC,PWM,Voltage,LED_State");
    file.close();
  }
  logCount = 0;
  server.send(200, "text/plain", "OK");
}

// 8.7 ฟังก์ชันส่งไฟล์ log.csv ให้ดาวน์โหลด หรือเอาไปแสดงบนเว็บ
void handleGetLog() {
  File file = SPIFFS.open("/log.csv", "r");
  if (!file) {
    server.send(404, "text/plain", "File not found");
    return;
  }
  server.streamFile(file, "text/csv"); // สตรีมไฟล์ดิบๆ ส่งให้ผู้ใช้
  file.close();
}


// ================= 9. ฟังก์ชัน SETUP (ทำงาน 1 ครั้งตอนเปิดบอร์ด) =================
void setup() {
  Serial.begin(115200);

  // 9.1 ตั้งค่า I/O และ PWM ควบคุม LED
  pinMode(SW2_PIN, INPUT);
  pinMode(SW3_PIN, INPUT);
  pinMode(SW4_PIN, INPUT);
  pinMode(LED_PIN, OUTPUT);
  ledcSetup(pwmChannel, pwmFreq, pwmResolution);
  ledcAttachPin(LED_PIN, pwmChannel);

  // 9.2 เริ่มต้นจอ OLED
  if (!display.begin(SSD1306_SWITCHCAPVCC, 0x3C)) {
    Serial.println(F("OLED SSD1306 allocation failed"));
  }
  display.clearDisplay();
  display.setTextColor(WHITE);

  // 9.3 เริ่มต้น Preferences ดึงค่าไฟและ PWM เก่ามาใช้
  preferences.begin("ledPref", false);
  ledState = preferences.getBool("ledState", false);
  pwmValue = preferences.getUChar("pwmValue", 0);
  if (ledState) ledcWrite(pwmChannel, 255 - pwmValue);
  else ledcWrite(pwmChannel, 255);

  // 9.4 เริ่มต้น SPIFFS นับบรรทัดไฟล์ log
  if (!SPIFFS.begin(true)) {
    Serial.println("SPIFFS Mount Failed");
  } else {
    if (!SPIFFS.exists("/log.csv")) {
      File file = SPIFFS.open("/log.csv", FILE_WRITE);
      file.println("Time,ADC,PWM,Voltage,LED_State");
      file.close();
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

  // 9.5 ตั้งค่าให้บอร์ดกลายร่างเป็นตัวปล่อยสัญญาณ Wi-Fi (Access Point)
  WiFi.mode(WIFI_AP); // โหมด Access Point (ไม่ได้ต่อเน็ต)
  WiFi.softAP(ssid, password); // ปล่อยชื่อ Wi-Fi และรหัสผ่านที่ตั้งไว้
  Serial.print("AP IP Address: ");
  Serial.println(WiFi.softAPIP()); // แสดง IP เริ่มต้น (ปกติคือ 192.168.4.1)

  // 9.6 ผูกเส้นทาง API (Routes) ต่างๆ เข้ากับฟังก์ชันที่เตรียมไว้
  // เปรียบเสมือนตั้งโอเปอเรเตอร์ว่า ถ้ามีคนเข้า URL นี้ ให้ไปเรียกฟังก์ชันนี้ทำงาน
  server.on("/", HTTP_GET, handleRoot); // เข้าหน้าแรก -> ส่ง HTML
  server.on("/api/status", HTTP_GET, handleStatus); // ขอ /api/status -> ส่งข้อมูลเซนเซอร์ (JSON)
  server.on("/api/led", HTTP_POST, handleToggleLed); // ขอ /api/led -> สั่งเปิดปิดไฟ
  server.on("/api/logging", HTTP_POST, handleToggleLogging);
  server.on("/api/pwm", HTTP_POST, handleSavePwm);
  server.on("/api/delete-log", HTTP_POST, handleDeleteLog);
  server.on("/log.csv", HTTP_GET, handleGetLog);
  server.begin(); // สตาร์ท Web Server ให้พร้อมรับแขก
  Serial.println("HTTP server started");
}


// ================= 10. ฟังก์ชัน LOOP (ทำงานวนซ้ำอย่างรวดเร็วตลอดเวลา) =================
void loop() {
  int potValue = analogRead(POT_PIN);
  float currentVoltage = (potValue / 4095.0) * 3.3;

  // คำสั่งสำคัญสุดของ Web Server! คอยเช็คว่ามีเบราว์เซอร์ใครเรียกขอข้อมูลเข้ามาหรือไม่
  // ถ้ามี มันจะกระโดดไปเรียกฟังก์ชัน handle... ตาม Route ที่กำหนดไว้ในข้อ 9.6 โดยอัตโนมัติ
  server.handleClient();

  // 10.1 อ่านปุ่มกดบนบอร์ด (ทำงานเหมือน Lab ก่อนๆ)
  bool sw2 = digitalRead(SW2_PIN);
  bool sw3 = digitalRead(SW3_PIN);
  bool sw4 = digitalRead(SW4_PIN);

  if (millis() - lastDebounceTime > debounceDelay) {
    // ปุ่ม SW2: ปิด/เปิด ไฟ
    if (sw2 == LOW && lastSW2 == HIGH) {
      ledState = !ledState;
      preferences.putBool("ledState", ledState);
      if (ledState) ledcWrite(pwmChannel, 255 - pwmValue); 
      else ledcWrite(pwmChannel, 255); 
      appendLog(potValue, pwmValue, currentVoltage, ledState);
      lastDebounceTime = millis();
    }
    
    // ปุ่ม SW3: เซฟค่า PWM สดจากบอร์ด
    if (sw3 == LOW && lastSW3 == HIGH) {
      pwmValue = map(potValue, 0, 4095, 0, 255);
      preferences.putUChar("pwmValue", pwmValue);
      if (ledState) ledcWrite(pwmChannel, 255 - pwmValue);
      appendLog(potValue, pwmValue, currentVoltage, ledState);
      lastDebounceTime = millis();
    }
    
    // ปุ่ม SW4: ลบ Log (กดค้าง) / Toggle Log (กดสั้น)
    if (sw4 == LOW && lastSW4 == HIGH) {
      pressTimeSW4 = millis();
      isPressingSW4 = true;
    }
    
    if (isPressingSW4 && sw4 == LOW) {
      if (millis() - pressTimeSW4 >= 3000) {
        SPIFFS.remove("/log.csv");
        File file = SPIFFS.open("/log.csv", FILE_WRITE);
        if (file) {
          file.println("Time,ADC,PWM,Voltage,LED_State");
          file.close();
        }
        logCount = 0;
        isPressingSW4 = false;
      }
    }
    
    if (sw4 == HIGH && lastSW4 == LOW) {
      if (isPressingSW4) { 
        unsigned long pressDuration = millis() - pressTimeSW4;
        if (pressDuration > 50 && pressDuration < 3000) {
          loggingState = !loggingState;
        }
      }
      isPressingSW4 = false;
      lastDebounceTime = millis();
    }
  }
  
  lastSW2 = sw2;
  lastSW3 = sw3;
  lastSW4 = sw4;

  // 10.2 อัปเดตหน้าจอ OLED (ทุกๆ 100ms)
  static unsigned long lastDisplayTime = 0;
  if (millis() - lastDisplayTime > 100) {
    display.clearDisplay();
    display.setCursor(0, 0);
    
    int currentPwmNow = map(potValue, 0, 4095, 0, 255);
    float voltageNow = (currentPwmNow / 255.0) * 3.3;
    float voltageSaved = (pwmValue / 255.0) * 3.3;
    
    unsigned long t = millis() / 1000;
    display.printf("%02ld:%02ld    POT: %04d\n\n", (t / 60) % 100, t % 60, potValue);
    display.printf("NOW : %03d (%.2fV)\n", currentPwmNow, voltageNow);
    display.printf("SAVE: %03d (%.2fV)\n\n", pwmValue, voltageSaved);
    
    // โชว์ว่าไฟเปิดอยู่ไหม และแสดงข้อความ AP Mode แทน Wi-Fi
    display.printf("LED:%s | AP Mode\n", ledState ? "ON " : "OFF");
    display.printf("LOG:%s  Count: %04ld\n", loggingState ? "ON " : "OFF", logCount);
    
    display.display();
    lastDisplayTime = millis();
  }
}