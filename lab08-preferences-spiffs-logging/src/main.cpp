#include <Arduino.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <Preferences.h>
#include <SPIFFS.h>
#include <FS.h>

// ---------------- กำหนดขาอุปกรณ์ (Pin Definitions) ----------------
#define POT_PIN 36
#define LED_PIN 5
#define SW2_PIN 32
#define SW3_PIN 33
#define SW4_PIN 34

// ---------------- กำหนดค่าจอ OLED ----------------
#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, -1);

// ---------------- ตัวแปรระบบ และ Preferences ----------------
Preferences preferences;
bool ledState = false;
uint8_t pwmValue = 0;
bool loggingState = true; // สถานะการบันทึก Log (เริ่มมาเป็น ON)
unsigned long logCount = 0;

// ---------------- ตั้งค่า PWM ----------------
const int pwmChannel = 0;
const int pwmFreq = 5000;
const int pwmResolution = 8; // 8-bit (0-255)

// ---------------- ตัวแปรสำหรับปุ่มกด (Button Debounce) ----------------
bool lastSW2 = HIGH, lastSW3 = HIGH, lastSW4 = HIGH;
unsigned long pressTimeSW4 = 0;
bool isPressingSW4 = false;
unsigned long lastDebounceTime = 0;
const unsigned long debounceDelay = 50;

// ---------------- ฟังก์ชันสำหรับบันทึก Log (SPIFFS) ----------------
void appendLog(int adc, int pwm, float vol, bool state) {
  if (!loggingState) return; // ถ้า Logging = OFF จะไม่บันทึก

  File file = SPIFFS.open("/log.csv", FILE_APPEND);
  if (file) {
    // คำนวณเวลาทำงาน นาที:วินาที
    unsigned long t = millis() / 1000;
    char timeStr[6];
    sprintf(timeStr, "%02ld:%02ld", (t / 60) % 100, t % 60);

    // สร้างข้อความสำหรับบันทึก
    char logLine[64];
    sprintf(logLine, "%s,%d,%d,%.2f,%s", timeStr, adc, pwm, vol, state ? "ON" : "OFF");
    file.println(logLine);
    file.close();
    
    logCount++; // เพิ่มจำนวน count ขึ้น 1
  }
}

void setup() {
  Serial.begin(115200);

  // 1. ตั้งค่า I/O
  pinMode(SW2_PIN, INPUT); // บอร์ด IOXESP32+ มี Pull-up ภายนอกอยู่แล้ว
  pinMode(SW3_PIN, INPUT);
  pinMode(SW4_PIN, INPUT);
  pinMode(LED_PIN, OUTPUT);

  // 2. ตั้งค่า PWM ควบคุม LED
  ledcSetup(pwmChannel, pwmFreq, pwmResolution);
  ledcAttachPin(LED_PIN, pwmChannel);

  // 3. เริ่มต้นการทำงานจอ OLED
  if (!display.begin(SSD1306_SWITCHCAPVCC, 0x3C)) {
    Serial.println(F("OLED SSD1306 allocation failed"));
  }
  display.clearDisplay();
  display.setTextColor(WHITE);

  // 4. เริ่มต้นการทำงาน Preferences และดึงค่าล่าสุด
  preferences.begin("ledPref", false); // เปิดแบบ อ่าน/เขียน
  ledState = preferences.getBool("ledState", false); // ถ้าไม่มีให้เป็น 0 (false)
  pwmValue = preferences.getUChar("pwmValue", 0);    // ถ้าไม่มีให้เป็น 0

  // ส่งค่าไปควบคุม LED ทันทีเมื่อเปิดบอร์ด (อิงตามวงจร Active-Low)
  if (ledState) ledcWrite(pwmChannel, 255 - pwmValue); // สว่างตามค่า PWM ที่จำไว้
  else ledcWrite(pwmChannel, 255); // ส่ง 255 = ไฟดับ

  // 5. เริ่มต้นการทำงาน SPIFFS & นับข้อมูล Log
  if (!SPIFFS.begin(true)) {
    Serial.println("SPIFFS Mount Failed");
  } else {
    // ถ้าไม่มีไฟล์ log.csv ให้สร้างใหม่และใส่ Header
    if (!SPIFFS.exists("/log.csv")) {
      File file = SPIFFS.open("/log.csv", FILE_WRITE);
      file.println("Time,ADC,PWM,Voltage,LED_State");
      file.close();
    } else {
      // ถ้ามีไฟล์แล้ว ให้นับจำนวน Records เดิม (ข้าม Header)
      File file = SPIFFS.open("/log.csv", FILE_READ);
      if (file) {
        file.readStringUntil('\n'); // อ่านข้ามบรรทัดแรก
        while (file.available()) {
          String line = file.readStringUntil('\n');
          line.trim();
          if (line.length() > 0) logCount++; // เจอ 1 บรรทัด นับ 1
        }
        file.close();
      }
    }
  }
}

void loop() {
  // อ่านค่า POT ปัจจุบัน (0-4095)
  int potValue = analogRead(POT_PIN);
  float currentVoltage = (potValue / 4095.0) * 3.3;

  // ---------------- จัดการ Serial Monitor Command (กด R เพื่ออ่าน Log) ----------------
  if (Serial.available()) {
    char c = Serial.read();
    if (c == 'R' || c == 'r') {
      File file = SPIFFS.open("/log.csv", FILE_READ);
      if (file) {
        Serial.println("===== log.csv =====");
        while (file.available()) {
          Serial.write(file.read());
        }
        Serial.print("Total Records : ");
        Serial.println(logCount);
        Serial.println("===================");
        file.close();
      }
    }
  }

  // ---------------- จัดการปุ่มกด (Buttons Logic) ----------------
  bool sw2 = digitalRead(SW2_PIN);
  bool sw3 = digitalRead(SW3_PIN);
  bool sw4 = digitalRead(SW4_PIN);

  if (millis() - lastDebounceTime > debounceDelay) {
    
    // --- SW2: เปิด/ปิด LED ---
    if (sw2 == LOW && lastSW2 == HIGH) {
      ledState = !ledState;
      preferences.putBool("ledState", ledState); // บันทึกลง Preferences
      
      // ควบคุม LED แบบ Active-Low
      if (ledState) ledcWrite(pwmChannel, 255 - pwmValue); 
      else ledcWrite(pwmChannel, 255); 
      
      appendLog(potValue, pwmValue, currentVoltage, ledState); // บันทึกลง SPIFFS
      lastDebounceTime = millis();
    }
    
    // --- SW3: บันทึกความสว่าง (Save Brightness) ---
    if (sw3 == LOW && lastSW3 == HIGH) {
      pwmValue = map(potValue, 0, 4095, 0, 255); // แปลง 12-bit เป็น 8-bit
      preferences.putUChar("pwmValue", pwmValue); // บันทึกลง Preferences
      
      if (ledState) {
        ledcWrite(pwmChannel, 255 - pwmValue); // ปรับความสว่างทันทีถ้าไฟเปิดอยู่ (Active-Low)
      }
      appendLog(potValue, pwmValue, currentVoltage, ledState); // บันทึกลง SPIFFS
      lastDebounceTime = millis();
    }
    
    // --- SW4: Toggle Logging (กดสั้น) / ลบ Log (กดค้าง 3 วิ) ---
    if (sw4 == LOW && lastSW4 == HIGH) {
      pressTimeSW4 = millis();
      isPressingSW4 = true;
    }
    
    // เงื่อนไข: ถ้ากดค้างถึง 3 วินาที ให้ลบ Log
    if (isPressingSW4 && sw4 == LOW) {
      if (millis() - pressTimeSW4 >= 3000) {
        SPIFFS.remove("/log.csv"); // ลบไฟล์เดิมทิ้ง
        File file = SPIFFS.open("/log.csv", FILE_WRITE); // สร้างใหม่
        if (file) {
          file.println("Time,ADC,PWM,Voltage,LED_State"); // ใส่ Header
          file.close();
        }
        logCount = 0; // รีเซ็ต RAM count เป็น 0
        Serial.println("Log Deleted!");
        isPressingSW4 = false; // ล็อกไว้ไม่ให้ลบซ้ำจนกว่าจะปล่อยปุ่ม
      }
    }
    
    // เงื่อนไข: ถ้าปล่อยปุ่มก่อน 3 วินาที ถือเป็นการกดสั้น
    if (sw4 == HIGH && lastSW4 == LOW) {
      if (isPressingSW4) { 
        unsigned long pressDuration = millis() - pressTimeSW4;
        if (pressDuration > 50 && pressDuration < 3000) {
          loggingState = !loggingState; // เปิด/ปิด การบันทึก
        }
      }
      isPressingSW4 = false;
      lastDebounceTime = millis();
    }
  }
  
  lastSW2 = sw2;
  lastSW3 = sw3;
  lastSW4 = sw4;

  // ---------------- อัปเดตหน้าจอ OLED (ทุกๆ 100ms เพื่อไม่ให้จอกระพริบ) ----------------
  static unsigned long lastDisplayTime = 0;
  if (millis() - lastDisplayTime > 100) {
    display.clearDisplay();
    display.setCursor(0, 0);
    
    // บรรทัดที่ 1: เวลาทำงาน และ ค่า POT (แสดงผลแบบ 4 หลักเสมอ)
    unsigned long t = millis() / 1000;
    display.printf("%02ld:%02ld       POT: %04d\n\n", (t / 60) % 100, t % 60, potValue);
    
    // บรรทัดที่ 2: ค่า PWM ที่บันทึกไว้ (แสดงผลแบบ 3 หลักเสมอ) และแรงดัน
    float savedVoltage = (pwmValue / 255.0) * 3.3; 
    display.printf("PWM SAVE: %03d(%.2f V)\n\n", pwmValue, savedVoltage);
    
    // บรรทัดที่ 3: สถานะ LED
    display.printf("LED Status: %s\n\n", ledState ? "ON" : "OFF");
    
    // บรรทัดที่ 4: สถานะ SPIFFS Logging และจำนวนนับ (แสดงผลแบบ 4 หลักเสมอ)
    display.printf("LOG:%s  count: %04ld\n", loggingState ? "ON" : "OFF", logCount);
    
    display.display();
    lastDisplayTime = millis();
  }
}