#include <Arduino.h>
#include <esp_task_wdt.h>

#define PIN_LED 5
#define PIN_SW_MODE 16      // Switch (Auto/Manual)
#define PIN_SW_MANUAL 17    // Switch (ON/OFF Manual Mode)
#define PIN_PIR 33         
#define POT 27
unsigned long lastMotionTime = 0; 
const unsigned long DELAY_TIME = 10000;
const int potPin = 27;  

unsigned long lastBlinkTime = 0;
const unsigned long BLINK_INTERVAL = 500;
bool blinkState = LOW;

struct Btn {
  uint8_t pin;
  bool stable;
  bool last;
  unsigned long t;
};

const unsigned long DEBOUNCE_MS = 30;


bool pressed(Btn &b) {
  bool r = digitalRead(b.pin);
  if (r != b.last) {
    b.last = r;
    b.t = millis();
  }
  if (millis() - b.t > DEBOUNCE_MS && r != b.stable) {
    b.stable = r;
    return (r == LOW);
  }
  return false;
}

Btn swMode = {PIN_SW_MODE, HIGH, HIGH, 0};
Btn swManual = {PIN_SW_MANUAL, HIGH, HIGH, 0};

bool isAutoMode = true;
bool manualLedState = false;
bool lastPirState = LOW;

void setup() {
  Serial.begin(115200);
  Serial.printf("=== BOOT ===\r\n");
  
  pinMode(PIN_LED, OUTPUT);
  pinMode(PIN_SW_MODE, INPUT_PULLUP);
  pinMode(PIN_SW_MANUAL, INPUT_PULLUP);
  pinMode(PIN_PIR, INPUT_PULLDOWN);
  
  digitalWrite(PIN_LED, LOW);
}

void loop() {
    int potValue = analogRead(potPin);         
  int brightness = map(potValue, 0, 1023, 0, 255); 
  unsigned long now = millis();
  
 
 

  if (pressed(swMode)) {
    isAutoMode = !isAutoMode;
    if (isAutoMode) {
      Serial.printf("MODE CHANGED -> AUTO\r\n");
     
      blinkState = LOW;
      digitalWrite(PIN_LED, LOW);
    } else {
      Serial.printf("MODE CHANGED -> MANUAL\r\n");
      digitalWrite(PIN_LED, manualLedState);
    }
  }

 potValue = analogRead(potPin);       
      brightness = map(potValue, 0, 1023, 0, 255);
  if (isAutoMode) {
     potValue = analogRead(potPin);       
      brightness = map(potValue, 0, 1023, 0, 255);
    int currentPir = digitalRead(PIN_PIR);
 potValue = analogRead(potPin);       
      brightness = map(potValue, 0, 1023, 0, 255);
    if (currentPir == HIGH) {
     potValue = analogRead(potPin);       
      brightness = map(potValue, 0, 1023, 0, 255);
      lastMotionTime = now;
      
    
      if (lastPirState == LOW) {
        digitalWrite(PIN_LED, brightness); 
        Serial.println("PIR -> MOTION DETECTED! LED ON.");
        lastPirState = HIGH;
      }
    } else {
      lastPirState = LOW;

       // แปลงสเกลเป็น 0 - 255
      if (now - lastMotionTime >= DELAY_TIME) {
     potValue = analogRead(potPin);       
      brightness = map(potValue, 0, 1023, 0, 255);
        if (now - lastBlinkTime >= BLINK_INTERVAL) {
            potValue = analogRead(potPin);       
      brightness = map(potValue, 0, 1023, 0, 255);
          lastBlinkTime = now;
          blinkState = !blinkState;
          digitalWrite(PIN_LED, blinkState);
          
        
          static bool printOnce = true;
          if (printOnce) {
            Serial.println("No motion for 10 seconds. LED BLINKING...");
            printOnce = false;
          }
        }
      } else {
       
        digitalWrite(PIN_LED, brightness);
      }
    }
  } else {
   
    if (pressed(swManual)) {
      manualLedState = !manualLedState;
      digitalWrite(PIN_LED, manualLedState);
      Serial.printf("MANUAL SW -> LED %s\r\n", manualLedState ? "ON" : "OFF");
    }
  }
}


