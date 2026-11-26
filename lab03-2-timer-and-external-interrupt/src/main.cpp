#include <Arduino.h>

#define LED1 2
#define LED2 16
#define LED3 17
#define SW1 25

hw_timer_t *timer0 = NULL;
volatile bool flag_isr = false;
volatile bool flag_exti = false;
uint8_t count_led2 = 0;
uint64_t press_time = 0;
bool laststage = false;

void IRAM_ATTR isr_timer(void){
    flag_isr = true;
}

void IRAM_ATTR isr_externalint(void){
    flag_exti = true; 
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

    attachInterrupt(digitalPinToInterrupt(SW1), &isr_externalint, CHANGE);
}

void loop() {
    if(flag_isr == true){
        flag_isr = false;
        
        digitalWrite(LED1, !digitalRead(LED1)); 

        count_led2++;
        if(count_led2 <= 10){ 
            digitalWrite(LED2, !digitalRead(LED2));
        } else {
            if(count_led2 >= 16){ 
                count_led2 = 0;
            }
        }
    }

    if(flag_exti == true){
        flag_exti = false;
        press_time = millis();
        laststage = true;
    }

    if(laststage == true){
        if(millis() - press_time >= 20){
            if(digitalRead(SW1) == LOW){
                digitalWrite(LED3, !digitalRead(LED3));
            }
            laststage = false;
        }
    }
}