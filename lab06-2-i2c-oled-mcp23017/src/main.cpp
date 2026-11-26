#include <Arduino.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

#define MCP23017 0x27
#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64  // ใช้ 32 ตามสเปคจอ 0.91 นิ้วในใบงาน

Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire);

bool stateISR = true;
bool isToggling = false; // ตัวแปรเช็คว่ากำลังกระพริบอยู่หรือไม่ (เริ่มมาให้หยุดกระพริบก่อน)
unsigned long period = 1000;
unsigned long last_time = 0;

// ฟังก์ชันสำหรับอัปเดตหน้าจอ OLED ให้เขียนสั้นๆ จะได้เรียกใช้ง่าย
void updateOLED(String status_text, String led_text) {
  display.clearDisplay();
  display.setTextSize(1);
  display.setTextColor(WHITE);
  
  display.setCursor(0, 0);
  display.println(F("ESP32 I2C MCP23017")); // ข้อความบรรทัดแรกติดค้างไว้เสมอ
  
  display.setCursor(0, 12);
  display.println(status_text);            // แสดงสถานะ M0/M1
  
  display.setCursor(0, 24);
  display.println(led_text);               // แสดงสถานะ LED1, LED2
  display.display();
}

void setup() {
  Serial.begin(115200);
  Wire.begin();

  // ตั้งค่าเริ่มต้นจอ OLED
  if (!display.begin(SSD1306_SWITCHCAPVCC, 0x3C)) {
    Serial.println(F("SSD1306 allocation failed"));
  }
  
  // ตั้งค่า IODIRA 0x00 (ให้ Port A เป็น Output ทั้งหมด)
  Wire.beginTransmission(MCP23017);
  Wire.write(0x00);
  Wire.write(0x00);
  Wire.endTransmission();
  delay(100);

  // เริ่มต้นให้ไฟดับหมดก่อน และอัปเดตหน้าจอรอคำสั่ง
  Wire.beginTransmission(MCP23017);
  Wire.write(0x12);
  Wire.write(0x00); // 0x00 คือดับทั้งหมด
  Wire.endTransmission();

  updateOLED("Waiting for Command", "A0: OFF, A1: OFF");
  Serial.println("System Ready. Please send M0 or M1");
}

void loop() {
  // 1. ส่วนรับคำสั่งจาก Serial Monitor (UART RX)
  if (Serial.available() > 0) {
    String cmd = Serial.readStringUntil('\n'); // อ่านข้อความจนกว่าจะกด Enter
    cmd.trim(); // ตัดช่องว่างหรือตัวขึ้นบรรทัดใหม่ที่เกินมาทิ้ง

    if (cmd == "M0") {
      isToggling = false; // หยุดการ Toggle
      Serial.println(">> Stop Toggle");
      
      // สั่ง A0: ON, A1: OFF (Bit 0=1, Bit 1=0 -> ค่าคือ 0x01)
      Wire.beginTransmission(MCP23017);
      Wire.write(0x12);
      Wire.write(0x01); 
      Wire.endTransmission();
      
      updateOLED("Status: M0 Stop", "A0: ON,  A1: OFF");
      
    } 
    else if (cmd == "M1") {
      isToggling = true; // เริ่มการ Toggle
      Serial.println(">> Start Toggle");
      last_time = millis(); // รีเซ็ตเวลาเริ่มต้นใหม่
      stateISR = true;
    } 
    else if (cmd.length() > 0) {
      // ถ้าพิมพ์คำสั่งอื่นที่ไม่ใช่ M0, M1 ให้แจ้งเตือน
      Serial.println(">> Invalid command. Use M0 Stop or M1 Start Toggle.");
    }
  }

  // 2. ส่วนกระพริบไฟด้วย millis() (ทำงานเฉพาะตอน isToggling == true)
  if (isToggling == true) {
    if (millis() - last_time > period) {
      last_time = millis();
      
      if (stateISR == true) {
        // LED1 ติด, LED2 ดับ (A0=1, A1=0 -> ค่า 0x01)
        Wire.beginTransmission(MCP23017);
        Wire.write(0x12);
        Wire.write(0x01);
        Wire.endTransmission();
        
        updateOLED("Status: M1 Toggling", "A0: ON,  A1: OFF");
      } 
      else {
        // LED1 ดับ, LED2 ติด (A0=0, A1=1 -> ค่า 0x02)
        Wire.beginTransmission(MCP23017);
        Wire.write(0x12);
        Wire.write(0x02);
        Wire.endTransmission();
        
        updateOLED("Status: M1 Toggling", "A0: OFF, A1: ON");
      }
      stateISR = !stateISR; // สลับสถานะรอบถัดไป
    }
  }
}