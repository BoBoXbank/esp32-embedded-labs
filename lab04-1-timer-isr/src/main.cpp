#include <Arduino.h>
#define LED1 5
#define LED2 26
#define LED3 27


hw_timer_t *timer0;
 
void IRAM_ATTR isr_timer (void){
  digitalWrite(LED1, !digitalRead(LED1)); // Toggle LED1
  digitalWrite(LED2, !digitalRead(LED2)); // Toggle LED1
  digitalWrite(LED3, !digitalRead(LED3)); // Toggle LED1
  Serial.println("LED Toggle");
}
 
void setup() {
    
    //Config pin
    delay(100);  //100ms
    Serial.begin(115200);
    pinMode(LED1, OUTPUT);
    pinMode(LED2, OUTPUT);
    pinMode(LED3, OUTPUT);
 
    //Init start value
    Serial.println("#### Start Firmware#### ");
    digitalWrite(LED1, HIGH); //off led
    digitalWrite(LED2, HIGH); //off led
    digitalWrite(LED3, HIGH); //off led
 
    //Config timer int
    timer0 = timerBegin(0, 80, true);
    timerAlarmWrite(timer0, 1000000, true);
    timerAttachInterrupt(timer0, &isr_timer, true);
    timerAlarmEnable(timer0);
}
 
// inf ครั้ง
void loop() {
 
}