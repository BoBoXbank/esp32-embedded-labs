#include <Arduino.h>
#include <SPI.h>

#define PIN_SCLK 18
#define PIN_MISO 19
#define PIN_MOSI 23
#define PIN_CS   14

const float ADS1118_FSR = 4.096;
SPISettings spiSettings(1000000, MSBFIRST, SPI_MODE1);

const uint16_t configs[4] = {0xC38B, 0xD38B, 0xE38B, 0xF38B};
float voltages[4] = {0.0, 0.0, 0.0, 0.0};

int currentMode = -1; // -1: เริ่มต้น, 0: M0, 1: M1, 9: M9
unsigned long previousMillis = 0;
unsigned long conversionStartTime = 0;
bool isConverting = false;
int currentChannel = 0;
int maxChannels = 1;

void sendConfig(uint16_t config) {
    SPI.beginTransaction(spiSettings);
    digitalWrite(PIN_CS, LOW);
    SPI.transfer(config >> 8);
    SPI.transfer(config & 0xFF);
    digitalWrite(PIN_CS, HIGH);
    SPI.endTransaction();
}

float readData() {
    SPI.beginTransaction(spiSettings);
    digitalWrite(PIN_CS, LOW);
    uint8_t dataMSB = SPI.transfer(0x00);
    uint8_t dataLSB = SPI.transfer(0x00);
    digitalWrite(PIN_CS, HIGH);
    SPI.endTransaction();
    int16_t adcValue = (dataMSB << 8) | dataLSB;
    return adcValue * ADS1118_FSR / 32768.0;
}

void setup() {
    Serial.begin(115200);
    pinMode(PIN_CS, OUTPUT);
    digitalWrite(PIN_CS, HIGH);
    SPI.begin(PIN_SCLK, PIN_MISO, PIN_MOSI, PIN_CS);
    Serial.println("System Ready.");
}

void loop() {
    // --- ส่วนที่ 1: รับคำสั่ง UART ---
    if (Serial.available() > 0) {
        String cmd = Serial.readStringUntil('\n');
        cmd.trim();
        if (cmd == "M0") {
            currentMode = 0; maxChannels = 1; isConverting = false;
        } else if (cmd == "M1") {
            currentMode = 1; maxChannels = 4; isConverting = false;
        } else if (cmd == "M9") {
            currentMode = 9; Serial.println("ADS1118 reading stopped.");
        } else if (cmd.length() > 0) {
            Serial.println("Invalid command. Use M0, M1 or M9.");
        }
    }

    // --- ส่วนที่ 2: State Machine จัดการ SPI ตามเวลา ---
    if (currentMode == 0 || currentMode == 1) {
        unsigned long currentMillis = millis();

        if (!isConverting) {
            // รอให้ครบ 100 ms แล้วเริ่มรอบใหม่
            if (currentMillis - previousMillis >= 100) {
                previousMillis = currentMillis;
                currentChannel = 0;
                sendConfig(configs[currentChannel]); 
                conversionStartTime = millis();
                isConverting = true;
            }
        } else {
            // รอเวลาแปลงสัญญาณประมาณ 8 ms (128 SPS)
            if (currentMillis - conversionStartTime >= 8) {
                voltages[currentChannel] = readData(); 

                if (currentChannel < maxChannels - 1) {
                    // ไปช่องถัดไป (สำหรับโหมด M1)
                    currentChannel++;
                    sendConfig(configs[currentChannel]);
                    conversionStartTime = millis();
                } else {
                    // อ่านครบแล้ว พิมพ์ออกหน้าจอ
                    isConverting = false;
                    if (currentMode == 0) {
                        Serial.print("AIN0="); Serial.print(voltages[0], 4); Serial.println(" V");
                    } else if (currentMode == 1) {
                        Serial.print("AIN0="); Serial.print(voltages[0], 4);
                        Serial.print(" V, AIN1="); Serial.print(voltages[1], 4);
                        Serial.print(" V, AIN2="); Serial.print(voltages[2], 4);
                        Serial.print(" V, AIN3="); Serial.print(voltages[3], 4);
                        Serial.println(" V");
                    }
                }
            }
        }
    }
}