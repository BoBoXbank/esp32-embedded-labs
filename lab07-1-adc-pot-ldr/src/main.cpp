#include <Arduino.h>

const int potPin = 36; // กำหนดขา Potentiometer ตามวงจร
const int ldrPin = 35; // กำหนดขา LDR ตามวงจร

unsigned long previousMillis = 0; // ตัวแปรเก็บเวลาสำหรับเทียบ
const long interval = 10;         // กำหนด Sampling Time = 10 ms (100 Hz)

void setup() {
  Serial.begin(115200);
  delay(1000);
}

void loop() {
  unsigned long currentMillis = millis();
  
  // เช็คว่าเวลาผ่านไปครบ 10 ms หรือยัง
  if (currentMillis - previousMillis >= interval) {
    previousMillis = currentMillis; // อัปเดตเวลาล่าสุด
    
    // 1. อ่านค่า Analog จาก GPIO36 (POT) และ GPIO35 (LDR)
    int potValue = analogRead(potPin);
    int ldrValue = analogRead(ldrPin);
    
    // แปลงค่าจากดิจิทัล 0-4095 เป็นแรงดันไฟฟ้า 0-3.3V
    float potVolt = potValue * (3.3 / 4095.0);
    float ldrVolt = ldrValue * (3.3 / 4095.0);
    
    // ส่งข้อมูลออกทาง Serial ในรูปแบบที่นำไปใช้กับ Serial Plotter ได้
    Serial.printf(">Lower:0.00, Upper: 3.30, LDR:%.2f, POT:%.2f\n", ldrVolt, potVolt);
  }
}