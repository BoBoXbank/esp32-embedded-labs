#include <Arduino.h>

// ---------- Task Watchdog (ใช้ได้ทั้ง core 2.x และ 3.x) ----------
#include <esp_task_wdt.h>
void wdtStart(int timeoutSec) {
#if ESP_ARDUINO_VERSION_MAJOR >= 3
  esp_task_wdt_config_t cfg = { .timeout_ms = (uint32_t)timeoutSec * 1000, .idle_core_mask = 0, .trigger_panic = true };
  esp_task_wdt_deinit();
  esp_task_wdt_init(&cfg);
#else
  esp_task_wdt_init(timeoutSec, true);      // true = ครบเวลาแล้วรีบูต
#endif
  esp_task_wdt_add(NULL);                   // เฝ้า loop()
}

#define LED 2
#define SW_HANG 25
#define SW_RESTART 26
unsigned long tBlink = 0;

void setup() {
  Serial.begin(115200);
  pinMode(LED, OUTPUT); pinMode(SW_HANG, INPUT_PULLUP); pinMode(SW_RESTART, INPUT_PULLUP);
  Serial.println("=== BOOT ===");
  wdtStart(10);
}

void loop() {
  esp_task_wdt_reset();
  if (millis() - tBlink >= 1000) { tBlink = millis(); digitalWrite(LED, !digitalRead(LED)); }
  if (digitalRead(SW_HANG) == LOW) {  while (true) { } }
  if (digitalRead(SW_RESTART) == LOW) { Serial.println("ESP.restart()"); delay(100); ESP.restart(); }
}