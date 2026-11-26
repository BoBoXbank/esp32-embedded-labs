#include <Arduino.h>

// 1 ครั้ง
void setup() {
  //config pin
  delay(100); //100ms
  Serial.begin(115200);
  pinMode(5, OUTPUT);
  pinMode(16, OUTPUT);
  pinMode(25, INPUT_PULLUP);
  pinMode(26, INPUT_PULLUP);
  //init start value
  Serial.println("####Start Firmware#### ");
  digitalWrite(5, HIGH); //OFF LED
  digitalWrite(16, HIGH);

}

// inf ครั้ง
void loop() {
    if(digitalRead(25) == LOW){
        digitalWrite(5, LOW);
    }else{
        digitalWrite(5, HIGH);
    }
     if(digitalRead(26) == HIGH){
        digitalWrite(16, LOW);
    }else{
        digitalWrite(16, HIGH);
    }
}

