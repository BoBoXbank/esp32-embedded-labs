#include <Arduino.h>

#define LED1 2
#define LED2 16
#define LED3 17
#define SW1 25

hw_timer_t *timer0;
bool flag_isr = false;
uint8_t count_led2 = 0;
uint64_t press_time = 0;
bool laststage = false;

void IRAM_ATTR isr_timer(void){
    flag_isr = true;
}


void setup() {

  Serial.begin(115200);

  pinMode(LED1, OUTPUT);
  pinMode(LED2, OUTPUT);
  pinMode(LED3, OUTPUT);
  pinMode(SW1, INPUT_PULLUP);

  digitalWrite(LED1, LOW);
  digitalWrite(LED2, LOW);
  digitalWrite(LED3, LOW);

  timer0 = timerBegin(0, 80, true);
  timerAttachInterrupt(timer0, &isr_timer, true);
  timerAlarmWrite(timer0, 500000, true);         
  timerAlarmEnable(timer0);
}

void loop() {
    
    if(flag_isr==true){
        flag_isr = false;
        digitalWrite(LED1, !digitalRead(LED1));
        Serial.println("LED Toggle");

        count_led2++;
        if(count_led2<=10){
            digitalWrite(LED2, !digitalRead(LED2));
        }else{
            if(count_led2 == 16)
                count_led2 = 0;
        }
    }

    bool status_sw1 = digitalRead(SW1);
    /*if(status_sw1==LOW){
        //delay(200);
        status_sw1 = digitalRead(SW1);
        if(status_sw1==LOW){
            digitalWrite(LED3, !digitalRead(LED3));
        }
    }*/

    if(laststage==true){
    if(status_sw1==LOW){
        press_time = millis();
        laststage = false;
    }
}
    if(millis()-press_time>=200){
        if(status_sw1==LOW){
        digitalWrite(LED3, !digitalRead(LED3));
        laststage = true;
    }
}
}

