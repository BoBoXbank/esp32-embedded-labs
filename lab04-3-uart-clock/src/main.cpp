#include <Arduino.h>

int num = 0;
uint8_t minute = 0;
uint8_t sec = 0;
hw_timer_t *timer0;

bool flagTimer = false;


void IRAM_ATTR isr_timer (void){
    flagTimer = true;
}
 
void setup() {
    //Config pin
    delay(100);  //100ms
    Serial.begin(115200);
    Serial2.begin(115200);
 
    //Init start value
    // Serial.println("#### Start Firmware#### ");
   
 
    //Config timer int
    timer0 = timerBegin(0, 80, true);
    timerAlarmWrite(timer0, 1000000, true);
    timerAttachInterrupt(timer0, &isr_timer, true);
    timerAlarmEnable(timer0);
}
 
// inf ครั้ง
void loop() {
    if(flagTimer== true){
      flagTimer = false;
      if(num==1){
        
        sec++;
        
        Serial.printf("%02d:%02d\r\n" ,minute , sec); // 0: 0
      }
      if(num==2){

      }

      if(num==3){
        sec = 0;
        minute = 0;
      }
      if(sec >= 60){
      minute++;
      sec = 0;
      }
    }
    if(Serial.available()>0){
      char ch = Serial.read();
      num = ch - '0';
    }
}