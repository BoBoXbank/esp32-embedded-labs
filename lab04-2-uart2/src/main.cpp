#include <Arduino.h>

void setup() {
    
  delay(100);
  Serial.begin(115200);
  Serial2.begin(115200);

  Serial.println("Start Firmware...");
  Serial2.println("Start Firmware...");
}

// inf ครั้ง
void loop() {
  Serial.println("B");
  Serial2.println("B");
  delay(1000);
 
}