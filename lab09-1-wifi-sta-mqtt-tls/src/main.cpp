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
#include <ArduinoJson.h>

// ---------------- 1-3. Wi-Fi, HiveMQ Cloud and MQTT topic ----------------
// Credentials live in include/secrets.h (not committed).
// Copy include/secrets.example.h to include/secrets.h and fill in your own values.
#include "secrets.h"

const char* ssid = WIFI_SSID;
const char* password = WIFI_PASSWORD;

const char* mqtt_server = MQTT_HOST;
const int mqtt_port = 8883; // พอร์ต 8883 ใช้สำหรับการเชื่อมต่อแบบเข้ารหัสความปลอดภัย (TLS)
const char* mqtt_user = MQTT_USER;
const char* mqtt_password = MQTT_PASSWORD;

// Base Topic คือชื่อเส้นทางหลักที่บอร์ดและหน้าเว็บใช้สื่อสารกัน ต้องตรงกันทั้งสองฝั่ง
const char* base_topic = MQTT_BASE_TOPIC;

// สร้าง Topic ย่อยอัตโนมัติ 3 ช่องทางตามข้อกำหนดของการทดลอง
String topic_data = String(base_topic) + "/data";     // ช่องทางส่งข้อมูลจากบอร์ดไปแสดงบนหน้าเว็บ (ขาออก)
String topic_cmd = String(base_topic) + "/cmd";       // ช่องทางรับคำสั่งจากหน้าเว็บมาควบคุมบอร์ด (ขาเข้า)
String topic_status = String(base_topic) + "/status"; // ช่องทางส่งสถานะว่าบอร์ดออนไลน์หรือออฟไลน์

// ---------------- 4. ตัวแปรจัดการ Wi-Fi และ MQTT ----------------
WiFiClientSecure espClient; // ตัวจัดการการเชื่อมต่อ Wi-Fi แบบมีความปลอดภัย (TLS)
PubSubClient client(espClient); // ตัวจัดการโปรโตคอล MQTT ที่ทำงานครอบบน Wi-Fi อีกที
unsigned long lastMsgTime = 0; // ตัวแปรเก็บเวลาจำกัดรอบการส่งข้อมูลขึ้นเว็บ
unsigned long lastReconnectAttempt = 0; // ตัวแปรเก็บเวลาจำกัดรอบการพยายามต่อเน็ตใหม่

// ---------------- 5. กำหนดขาอุปกรณ์ (Hardware Pins) ----------------
#define POT_PIN 36 // ขาอ่านค่า Analog จากตัวต้านทานปรับค่าได้ (0-4095)
#define LED_PIN 5  // ขาควบคุมหลอดไฟ LED
#define SW2_PIN 32 // ขาปุ่มกด SW2
#define SW3_PIN 33 // ขาปุ่มกด SW3
#define SW4_PIN 34 // ขาปุ่มกด SW4

// ---------------- 6. กำหนดค่าจอ OLED ----------------
#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, -1); // สร้างออบเจ็กต์จอ OLED

// ---------------- 7. ตัวแปรระบบ และ Preferences ----------------
Preferences preferences; // ออบเจ็กต์สำหรับบันทึกข้อมูลขนาดเล็กลงใน Flash Memory (ปิดบอร์ดแล้วข้อมูลไม่หาย)
bool ledState = false; // ตัวแปรเก็บสถานะไฟ LED (เปิด/ปิด)
uint8_t pwmValue = 0;  // ตัวแปรเก็บค่าความสว่าง PWM (0-255)
bool loggingState = true; // ตัวแปรเก็บสถานะว่าให้บันทึก Log ลง SPIFFS หรือไม่
unsigned long logCount = 0; // ตัวแปรนับจำนวนบรรทัดของ Log ที่บันทึกไปแล้ว

// ตั้งค่าระบบ PWM สำหรับหลอดไฟ LED
const int pwmChannel = 0;
const int pwmFreq = 5000;
const int pwmResolution = 8; // ความละเอียด 8-bit (ค่าตั้งแต่ 0 ถึง 255)

// ---------------- 8. ตัวแปรสำหรับปุ่มกด (Debounce) ----------------
bool lastSW2 = HIGH, lastSW3 = HIGH, lastSW4 = HIGH; // เก็บสถานะปุ่มกดครั้งก่อนหน้าเพื่อเทียบการเปลี่ยนแปลง
unsigned long pressTimeSW4 = 0; // จับเวลาว่ากดปุ่ม SW4 ค้างไว้นานเท่าไหร่
bool isPressingSW4 = false;     // เช็คว่าตอนนี้กำลังกดปุ่ม SW4 แช่อยู่หรือไม่
unsigned long lastDebounceTime = 0; // จับเวลาป้องกันปุ่มเบิ้ล
const unsigned long debounceDelay = 50; // หน่วงเวลา 50 มิลลิวินาทีป้องกันสัญญาณรบกวนเวลาปุ่มเด้ง


// ================= ฟังก์ชันบันทึกข้อมูล (SPIFFS Logging) =================
// ฟังก์ชันนี้ถูกเรียกใช้เมื่อมีการกดปุ่ม SW2, SW3 หรือถูกสั่งการมาจากหน้าเว็บ
// หน้าที่: นำข้อมูลการทำงานมาต่อเป็นข้อความ 1 บรรทัด แล้วเขียนต่อท้ายไฟล์ในหน่วยความจำ
void appendLog(int adc, int pwm, float vol, bool state) {
  if (!loggingState) return; // ถ้าสถานะการบันทึกถูกปิดอยู่ (loggingState เป็น false) ให้ข้ามการทำงานนี้ไปเลย

  File file = SPIFFS.open("/log.csv", FILE_APPEND); // เปิดไฟล์ /log.csv ในโหมดเขียนต่อท้าย (Append)
  if (file) {
    // คำนวณเวลาที่บอร์ดทำงานมาแล้ว (Uptime) เป็นรูปแบบ นาที:วินาที
    unsigned long t = millis() / 1000;
    char timeStr[6];
    sprintf(timeStr, "%02ld:%02ld", (t / 60) % 100, t % 60);

    // สร้างข้อความ 1 บรรทัดคั่นด้วยลูกน้ำ (CSV Format)
    char logLine[64];
    sprintf(logLine, "%s,%d,%d,%.2f,%s", timeStr, adc, pwm, vol, state ? "ON" : "OFF");
    
    file.println(logLine); // เขียนลงไฟล์
    file.close(); // ปิดไฟล์เพื่อบันทึก
    logCount++; // เพิ่มตัวนับจำนวนบรรทัดขึ้นอีก 1
  }
}


// ================= ฟังก์ชันรับคำสั่งจาก Dashboard (MQTT Callback) =================
// ฟังก์ชันนี้จะทำงาน "อัตโนมัติ" ทันทีที่มีข้อความส่งมาจากหน้าเว็บผ่านช่องทาง topic_cmd
void mqttCallback(char* topic, byte* payload, unsigned int length) {
  // 1. แปลงข้อมูลที่รับมา (payload) ให้กลายเป็นตัวอักษรแบบ String
  String messageTemp;
  for (int i = 0; i < length; i++) {
    messageTemp += (char)payload[i];
  }
  
  // 2. ใช้ ArduinoJson ถอดรหัสข้อความรูปแบบ JSON (เช่น {"cmd":"led"})
  StaticJsonDocument<256> doc;
  if (deserializeJson(doc, messageTemp)) return; // ถ้าถอดรหัสไม่ได้ (ไม่ใช่ JSON) ให้หยุดการทำงาน

  String cmd = doc["cmd"].as<String>(); // ดึงคำสั่งออกมาจากคีย์ที่ชื่อว่า "cmd"
  
  // อ่านค่า POT ปัจจุบันเตรียมไว้ใช้สำหรับการบันทึก Log
  int potValue = analogRead(POT_PIN);
  float currentVoltage = (potValue / 4095.0) * 3.3;

  // 3. ตรวจสอบเงื่อนไขว่าหน้าเว็บสั่งอะไรมา
  if (cmd == "led") {
    // คำสั่งสลับสถานะไฟ LED
    ledState = !ledState;
    preferences.putBool("ledState", ledState); // เซฟสถานะล่าสุดลง Preferences
    // สั่งเปิดปิดหลอดไฟ (Active-Low: 255-ค่า = สว่าง, 255 = ดับ)
    if (ledState) ledcWrite(pwmChannel, 255 - pwmValue);
    else ledcWrite(pwmChannel, 255);
    appendLog(potValue, pwmValue, currentVoltage, ledState); // บันทึก Log
  } 
  else if (cmd == "logging") {
    // คำสั่งเปิด/ปิด การบันทึกข้อมูล
    loggingState = !loggingState;
  } 
  else if (cmd == "pwm") {
    // คำสั่งตั้งค่าความสว่างไฟ LED
    if (doc.containsKey("value")) {
      pwmValue = doc["value"].as<int>(); // ดึงตัวเลขจากคีย์ "value"
      preferences.putUChar("pwmValue", pwmValue); // เซฟค่าความสว่างลง Preferences
      if (ledState) ledcWrite(pwmChannel, 255 - pwmValue); // ปรับความสว่างทันทีถ้าไฟเปิดอยู่
      appendLog(potValue, pwmValue, currentVoltage, ledState);
    }
  } 
  else if (cmd == "deleteLog") {
    // คำสั่งลบประวัติ Log
    SPIFFS.remove("/log.csv"); // ลบไฟล์เดิมทิ้งทั้งหมด
    File file = SPIFFS.open("/log.csv", FILE_WRITE); // สร้างไฟล์ชื่อเดิมขึ้นมาใหม่
    if (file) {
      file.println("Time,ADC,PWM,Voltage,LED_State"); // เขียนหัวตารางรอไว้
      file.close();
    }
    logCount = 0; // รีเซ็ตตัวนับเป็น 0
  }
}


// ================= ฟังก์ชันเชื่อมต่อ MQTT แบบซ่อนรูป (Non-blocking) =================
// ฟังก์ชันนี้รับหน้าที่ไปเคาะประตูเชื่อมต่อกับเซิร์ฟเวอร์ HiveMQ
boolean mqttReconnect() {
  String clientId = "ESP32Client-" + String(random(0xffff), HEX); // สุ่มชื่ออุปกรณ์เพื่อไม่ให้ซ้ำกัน
  
  // พยายามเชื่อมต่อ พร้อมระบุ Last Will and Testament (LWT) 
  // หมายความว่า: "ถ้าเน็ตฉันหลุด ฝากเซิร์ฟเวอร์บอกในห้อง topic_status ด้วยนะว่าฉัน offline"
  if (client.connect(clientId.c_str(), mqtt_user, mqtt_password, topic_status.c_str(), 0, true, "offline")) {
    client.publish(topic_status.c_str(), "online", true); // ถ้าต่อสำเร็จ ให้ประกาศว่าฉัน "online"
    client.subscribe(topic_cmd.c_str()); // กดติดตาม (Subscribe) ช่องคำสั่ง เพื่อรอรับคำสั่งจากหน้าเว็บ
    return true; // เชื่อมต่อสำเร็จ
  }
  return false; // เชื่อมต่อล้มเหลว
}

// ฟังก์ชันนี้ถูกเรียกใน loop() ตลอดเวลา เพื่อรักษาการเชื่อมต่อ
void handleMQTT() {
  if (WiFi.status() != WL_CONNECTED) return; // ถ้า Wi-Fi ยังไม่มา ไม่ต้องพยายามต่อ MQTT

  if (!client.connected()) {
    unsigned long now = millis();
    // ถ้า MQTT หลุด จะพยายามต่อใหม่ทุกๆ 5 วินาที (5000 ms) โดยไม่ใช้คำสั่ง delay() เพื่อไม่ให้บอร์ดค้าง
    if (now - lastReconnectAttempt > 5000) { 
      lastReconnectAttempt = now;
      if (mqttReconnect()) {
        lastReconnectAttempt = 0; // ถ้าต่อติดแล้ว รีเซ็ตเวลา
      }
    }
  } else {
    client.loop(); // คำสั่งสำคัญ! คอยรับส่งและเคลียร์คิวข้อมูลของ MQTT ทิ้งไว้ไม่ได้
  }
}


// ================= ฟังก์ชันส่งข้อมูล JSON ไปที่ Dashboard =================
// ฟังก์ชันนี้ถูกเรียกใน loop() ตลอดเวลา เพื่อส่งข้อมูลสถานะต่างๆ ไปยังหน้าเว็บ
void publishData() {
  if (!client.connected()) return; // ถ้า MQTT ไม่เชื่อมต่อ ให้ข้ามการส่งไปเลย

  unsigned long now = millis();
  // กำหนดให้ส่งข้อมูลทุกๆ 1 วินาที (1000 ms) แบบไม่ใช้ delay()
  if (now - lastMsgTime > 1000) { 
    lastMsgTime = now;

    int potValue = analogRead(POT_PIN);
    float potVoltage = (potValue / 4095.0) * 3.3;
    
    // สร้างโครงสร้างข้อมูล JSON เพื่อแพ็กรวมข้อมูลก่อนส่งออก
    StaticJsonDocument<512> doc;
    doc["adc"] = potValue;
    doc["voltage"] = potVoltage;
    doc["pwm"] = pwmValue;
    doc["led"] = ledState; 
    doc["logging"] = loggingState;
    doc["logCount"] = logCount;
    
    unsigned long t = millis() / 1000;
    char timeStr[6];
    sprintf(timeStr, "%02ld:%02ld", (t / 60) % 100, t % 60);
    doc["uptime"] = timeStr;
    
    doc["staConnected"] = true;
    doc["staIP"] = WiFi.localIP().toString(); // หมายเลข IP ของบอร์ดที่เกาะ Wi-Fi ได้
    doc["rssi"] = WiFi.RSSI();                // ความแรงของสัญญาณ Wi-Fi
    doc["mqtt"] = true;

    // แปลงโครงสร้าง JSON ให้อยู่ในรูปตัวอักษรเรียงยาว (Serialization)
    char jsonBuffer[512];
    serializeJson(doc, jsonBuffer);
    
    // ส่งข้อความออกไปยังช่องทาง topic_data เพื่อให้หน้าเว็บนำไปแสดงผล
    client.publish(topic_data.c_str(), jsonBuffer);
  }
}


// ================= ฟังก์ชัน SETUP (ทำงาน 1 ครั้งตอนเปิดบอร์ด) =================
void setup() {
  Serial.begin(115200);

  // 1. ตั้งค่าการทำงานของขาต่างๆ บนบอร์ด
  pinMode(SW2_PIN, INPUT);
  pinMode(SW3_PIN, INPUT);
  pinMode(SW4_PIN, INPUT);
  pinMode(LED_PIN, OUTPUT);

  // 2. ตั้งค่าระบบ PWM แล้วผูกเข้ากับขาไฟ LED
  ledcSetup(pwmChannel, pwmFreq, pwmResolution);
  ledcAttachPin(LED_PIN, pwmChannel);

  // 3. เริ่มต้นเปิดการทำงานของจอแสดงผล OLED
  if (!display.begin(SSD1306_SWITCHCAPVCC, 0x3C)) {
    Serial.println(F("OLED SSD1306 allocation failed"));
  }
  display.clearDisplay();
  display.setTextColor(WHITE);

  // 4. เริ่มต้น Preferences เพื่อดึงค่าที่เคยเซฟไว้ก่อนปิดบอร์ดออกมาใช้งาน
  preferences.begin("ledPref", false); 
  ledState = preferences.getBool("ledState", false); // ดึงสถานะไฟเดิม (ถ้าไม่มีให้คืนค่าเป็นปิด)
  pwmValue = preferences.getUChar("pwmValue", 0);    // ดึงค่าสว่างไฟเดิม (ถ้าไม่มีให้คืนค่าเป็น 0)

  // อัปเดตสถานะหลอดไฟทันทีตามที่ดึงค่ามาได้
  if (ledState) ledcWrite(pwmChannel, 255 - pwmValue);
  else ledcWrite(pwmChannel, 255);

  // 5. เริ่มต้นระบบจัดการไฟล์ (SPIFFS) 
  if (!SPIFFS.begin(true)) {
    Serial.println("SPIFFS Mount Failed");
  } else {
    // ตรวจสอบว่ามีไฟล์บันทึกข้อมูลชื่อ log.csv อยู่ในเครื่องหรือไม่
    if (!SPIFFS.exists("/log.csv")) {
      // ถ้าไม่มี ให้สร้างไฟล์ใหม่ แล้วเขียนหัวตารางลงไป 1 บรรทัด
      File file = SPIFFS.open("/log.csv", FILE_WRITE);
      file.println("Time,ADC,PWM,Voltage,LED_State");
      file.close();
    } else {
      // ถ้ามีไฟล์อยู่แล้ว ให้นับว่ามีข้อมูลอยู่ข้างในกี่บรรทัด เพื่อเอาไปโชว์ที่จอ OLED
      File file = SPIFFS.open("/log.csv", FILE_READ);
      if (file) {
        file.readStringUntil('\n'); // อ่านข้ามบรรทัดแรก (เพราะเป็นหัวตาราง)
        while (file.available()) {
          String line = file.readStringUntil('\n');
          line.trim();
          if (line.length() > 0) logCount++; // เจอบรรทัดที่มีข้อความ ให้นับเพิ่ม 1
        }
        file.close();
      }
    }
  }

  // 6. สั่งเริ่มเชื่อมต่อ Wi-Fi และกำหนดค่าเซิร์ฟเวอร์ MQTT
  WiFi.begin(ssid, password);
  espClient.setInsecure(); // ละเว้นการตรวจสอบใบรับรองดิจิทัล (SSL Certificate) เพื่อให้ต่อพอร์ต 8883 ของ HiveMQ ได้
  client.setServer(mqtt_server, mqtt_port);
  client.setCallback(mqttCallback); // ผูกฟังก์ชัน mqttCallback เพื่อใช้รับคำสั่งจากเว็บ
}


// ================= ฟังก์ชัน LOOP (ทำงานวนซ้ำอย่างรวดเร็วตลอดเวลา) =================
void loop() {
  // อ่านค่าจากเซนเซอร์ตัวต้านทานปรับค่าได้ (POT) เป็นจุดเริ่มต้น
  int potValue = analogRead(POT_PIN);
  float currentVoltage = (potValue / 4095.0) * 3.3;

  // เรียกใช้ 2 ฟังก์ชันหลักของเน็ตเวิร์ก (รักษาการเชื่อมต่อ และส่งข้อมูลออก)
  handleMQTT();
  publishData();

  // ---------------- ดักจับคำสั่งจาก Serial Monitor ----------------
  // หากพิมพ์ตัว 'R' เข้ามาทางสาย USB จะทำการเปิดไฟล์ในบอร์ดแล้วปรินต์ออกมาให้ดู
  if (Serial.available()) {
    char c = Serial.read();
    if (c == 'R' || c == 'r') {
      File file = SPIFFS.open("/log.csv", FILE_READ);
      if (file) {
        Serial.println("===== log.csv =====");
        while (file.available()) {
          Serial.write(file.read()); // ปรินต์ข้อมูลทีละตัวอักษร
        }
        Serial.print("Total Records : ");
        Serial.println(logCount);
        Serial.println("===================");
        file.close();
      }
    }
  }

  // ---------------- อ่านและดักจับสัญญาณปุ่มกด (Debounce Logic) ----------------
  bool sw2 = digitalRead(SW2_PIN);
  bool sw3 = digitalRead(SW3_PIN);
  bool sw4 = digitalRead(SW4_PIN);

  // เงื่อนไข: จะรับคำสั่งปุ่มก็ต่อเมื่อเวลาผ่านไป 50ms แล้ว (กันปุ่มลั่น)
  if (millis() - lastDebounceTime > debounceDelay) {
    
    // --- ปุ่ม SW2: ทำหน้าที่ ปิด/เปิด ไฟ LED ---
    if (sw2 == LOW && lastSW2 == HIGH) {
      ledState = !ledState;
      preferences.putBool("ledState", ledState); // เซฟค่า
      if (ledState) ledcWrite(pwmChannel, 255 - pwmValue); 
      else ledcWrite(pwmChannel, 255); 
      appendLog(potValue, pwmValue, currentVoltage, ledState); // เขียน Log
      lastDebounceTime = millis();
    }
    
    // --- ปุ่ม SW3: ทำหน้าที่ บันทึกค่าความสว่าง PWM ปัจจุบัน ---
    if (sw3 == LOW && lastSW3 == HIGH) {
      pwmValue = map(potValue, 0, 4095, 0, 255); // แปลงสเกลตัวเลขจาก 0-4095 ให้เหลือ 0-255
      preferences.putUChar("pwmValue", pwmValue); // เซฟค่า
      if (ledState) ledcWrite(pwmChannel, 255 - pwmValue);
      appendLog(potValue, pwmValue, currentVoltage, ledState); // เขียน Log
      lastDebounceTime = millis();
    }
    
    // --- ปุ่ม SW4: ทำหน้าที่ 2 อย่าง (กดสั้น = เปิด/ปิดอัด Log, กดค้าง = ลบไฟล์ Log ทิ้ง) ---
    // จังหวะเริ่มกดปุ่ม (จดเวลาไว้)
    if (sw4 == LOW && lastSW4 == HIGH) {
      pressTimeSW4 = millis();
      isPressingSW4 = true;
    }
    
    // จังหวะกำลังกดปุ่มแช่ไว้ (ถ้าแช่เกิน 3000 ms หรือ 3 วินาที จะสั่งลบไฟล์)
    if (isPressingSW4 && sw4 == LOW) {
      if (millis() - pressTimeSW4 >= 3000) {
        SPIFFS.remove("/log.csv"); // ลบไฟล์เดิมทิ้ง
        File file = SPIFFS.open("/log.csv", FILE_WRITE); // สร้างใหม่
        if (file) {
          file.println("Time,ADC,PWM,Voltage,LED_State");
          file.close();
        }
        logCount = 0; // รีเซ็ตตัวนับเป็น 0
        isPressingSW4 = false; // ปลดล็อกป้องกันการลบซ้ำ
      }
    }
    
    // จังหวะปล่อยปุ่ม (ถ้าปล่อยก่อน 3 วินาที ถือว่าเป็นการกดสั้น)
    if (sw4 == HIGH && lastSW4 == LOW) {
      if (isPressingSW4) { 
        unsigned long pressDuration = millis() - pressTimeSW4;
        if (pressDuration > 50 && pressDuration < 3000) {
          loggingState = !loggingState; // สลับสถานะเปิด/ปิดระบบ Logging
        }
      }
      isPressingSW4 = false;
      lastDebounceTime = millis();
    }
  }
  
  // จำสถานะปุ่มปัจจุบันไว้เทียบในรอบถัดไป
  lastSW2 = sw2;
  lastSW3 = sw3;
  lastSW4 = sw4;

  // ---------------- อัปเดตข้อมูลบนหน้าจอ OLED ----------------
  static unsigned long lastDisplayTime = 0;
  // จำกัดการวาดหน้าจอใหม่แค่ทุกๆ 100 ms (0.1 วินาที) เพื่อไม่ให้บอร์ดทำงานหนักและจอกะพริบ
  if (millis() - lastDisplayTime > 100) {
    display.clearDisplay(); // ล้างหน้าจอเก่าทิ้ง
    display.setCursor(0, 0); // ตั้งเคอร์เซอร์เริ่มพิมพ์ที่มุมซ้ายบน
    
    // 1. คำนวณค่า PWM ปัจจุบัน (ดึงจาก POT สดๆ แบบยังไม่ได้กดเซฟ) และแปลงเป็นโวลต์
    int currentPwmNow = map(potValue, 0, 4095, 0, 255);
    float voltageNow = (currentPwmNow / 255.0) * 3.3;
    
    // 2. คำนวณโวลต์ของ PWM ตัวที่ถูกเซฟไว้แล้ว (pwmValue)
    float voltageSaved = (pwmValue / 255.0) * 3.3;
    
    // บรรทัดที่ 1: แสดง Uptime (เวลาที่บอร์ดทำงาน) และ ค่าเซนเซอร์ POT
    unsigned long t = millis() / 1000;
    display.printf("%02ld:%02ld    POT: %04d\n\n", (t / 60) % 100, t % 60, potValue);
    
    // บรรทัดที่ 2: แสดง PWM สดๆ (NOW) พร้อมแรงดัน
    display.printf("NOW : %03d (%.2fV)\n", currentPwmNow, voltageNow);
    
    // บรรทัดที่ 3: แสดง PWM ที่เซฟไว้ (SAVE) พร้อมแรงดัน
    display.printf("SAVE: %03d (%.2fV)\n\n", pwmValue, voltageSaved);
    
    // บรรทัดที่ 4: แสดงสถานะไฟ LED และ เช็คสถานะ Wi-Fi
    if (WiFi.status() == WL_CONNECTED) {
       display.printf("LED:%s | Wi-Fi:OK\n", ledState ? "ON " : "OFF");
    } else {
       display.printf("LED:%s | Wi-Fi:--\n", ledState ? "ON " : "OFF");
    }
    
    // บรรทัดที่ 5: แสดงสถานะเปิด/ปิด Log และ โชว์ตัวเลข logCount นับจำนวนบรรทัด
    display.printf("LOG:%s  Count: %04ld\n", loggingState ? "ON " : "OFF", logCount);
    
    // ส่งข้อมูลที่เตรียมไว้ทั้งหมดไปแสดงผลบนจอจริงๆ
    display.display();
    lastDisplayTime = millis();
  }
}