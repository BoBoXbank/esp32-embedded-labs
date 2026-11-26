# ESP32 Embedded Systems Labs

Firmware for the 10 lab sessions and the lab final exam of *03603324 Embedded Systems Laboratory* (Computer Engineering and Informatics, Kasetsart University Sriracha Campus). Each folder is a standalone PlatformIO project for an ESP32 DevKit (Arduino framework), most with a Wokwi `diagram.json` so they can also run in the simulator.

The labs build up from GPIO to a networked device: interrupts and timers → UART → SPI and I²C peripherals → ADC/DAC/PWM → non-volatile storage and file logging → Wi-Fi, an on-board web server, MQTT over TLS to a cloud broker → Bluetooth and a watchdog.

Pair work with [Baconkinh](https://github.com/Baconkinh) (work shared evenly). Her repository [embedded-system](https://github.com/Baconkinh/embedded-system) holds the earlier labs; this repository collects the full set, including labs 7.2–7.4, 10.1, 10.2 and the final exam.

---

## Problem & Objective

Learn embedded firmware the way it is used on real equipment: read inputs without missing events, talk to external chips over standard buses, keep settings across power loss, log data, and move sensor data off the board to a dashboard — with credentials kept out of the source code.

## System Architecture

The end point of the course (lab 9.1 / 9.3): the board reads a potentiometer and three buttons, drives a PWM LED and an OLED, logs to flash, and publishes to a cloud MQTT broker that a web dashboard subscribes to.

```mermaid
flowchart LR
    subgraph BOARD[ESP32 DevKit]
        POT[Potentiometer<br/>ADC GPIO36] --> FW[Firmware loop<br/>non-blocking, millis]
        SW[SW2 / SW3 / SW4<br/>debounced] --> FW
        FW --> LED[LED<br/>PWM 5 kHz]
        FW --> OLED[SSD1306 OLED<br/>I2C]
        FW <--> NVS[(Preferences<br/>LED state, brightness)]
        FW --> FS[(SPIFFS<br/>/log.csv)]
        FW <--> WIFI[Wi-Fi STA<br/>+ AP web server in 9.3]
    end
    WIFI -- MQTT over TLS :8883<br/>data / status (LWT) --> BROKER[HiveMQ Cloud<br/>broker]
    BROKER -- cmd --> WIFI
    BROKER <-- MQTT over WebSocket --> WEB[Web dashboard<br/>browser]
```

MQTT topics: `<base>/data` (board → dashboard, JSON), `<base>/cmd` (dashboard → board), `<base>/status` (retained `online` / `offline` last-will message).

### Labs

| Folder | Topic | What it does |
|---|---|---|
| `lab02-1-gpio-input-output` | GPIO | Button on GPIO25 (pull-up) drives an LED |
| `lab02-2-gpio-two-channels` | GPIO | Two buttons, two LEDs, active-low and active-high logic |
| `lab03-1-timer-interrupt` | Interrupts | 500 ms hardware timer interrupt sets a flag; the main loop toggles the LEDs |
| `lab03-2-timer-and-external-interrupt` | Interrupts | 500 ms timer ISR blink pattern + button external interrupt with 20 ms software debounce; ISRs only set flags, work runs in `loop()` |
| `lab04-1-timer-isr` | Timer | 1 s timer interrupt toggles three LEDs |
| `lab04-2-uart2` | UART | Prints on UART0 and UART2 at the same time |
| `lab04-3-uart-clock` | UART + timer | mm:ss stopwatch driven by a 1 s timer interrupt; start / pause / reset by serial command |
| `lab05-spi-ads1118-adc` | SPI | Reads an ADS1118 16-bit ADC over SPI with a timed state machine (conversion wait ≈ 8 ms at 128 SPS, 100 ms cycle), commands over UART |
| `lab06-1-i2c-mcp23017` | I²C | Writes MCP23017 I/O-expander registers (address 0x27): port A as output, alternating `0xAA` / `0x55` patterns |
| `lab06-2-i2c-oled-mcp23017` | I²C | MCP23017 LEDs controlled from serial commands, status on an SSD1306 OLED |
| `lab07-1-adc-pot-ldr` | ADC | Samples a potentiometer and an LDR every 10 ms, converts to volts, streams to Serial Plotter |
| `lab07-2-pwm-analog-write` | PWM | `analogWrite` LED brightness |
| `lab07-3-dac-waveform-generator` | DAC + PWM | SW4 switches the output between PWM and the 8-bit DAC; in DAC mode it plays sine / triangle / sawtooth / square lookup tables; OLED shows mode, waveform, value and voltage |
| `lab08-preferences-spiffs-logging` | Memory | LED state and brightness saved in NVS (`Preferences`); CSV log in SPIFFS; short press toggles logging, 3 s hold clears the log; `R` prints the log |
| `lab09-1-wifi-sta-mqtt-tls` | Wi-Fi + MQTT | Joins Wi-Fi, connects to HiveMQ Cloud over TLS, publishes JSON telemetry, receives commands, last-will status |
| `lab09-2-wifi-softap-webserver` | Wi-Fi AP + HTTP | Board runs its own access point and web server: HTML dashboard, `/api/status` (JSON), `/api/led`, `/api/logging` |
| `lab09-3-wifi-ap-sta-mqtt` | AP + STA + MQTT | 9.1 and 9.2 together: local web server and cloud MQTT at the same time |
| `lab10-1-bluetooth-serial-control` | Bluetooth | Bluetooth Classic serial (SPP) control of LED / PWM / logging with JSON status, settings in NVS, log in SPIFFS |
| `lab10-2-task-watchdog` | Reliability | Task watchdog (10 s): a button simulates a hang and the WDT resets the board; another button calls `ESP.restart()` |
| `final-exam-pir-light-controller` | Final exam | PIR motion light with auto / manual modes, debounced buttons, potentiometer brightness, blink after 10 s without motion (written under exam time limits) |

## Engineering Decisions

| Decision | Reason |
|---|---|
| **ISRs only set a flag; the work runs in `loop()`** (labs 3–4) | Keeps interrupt handlers short and safe; `Serial` and long work do not run in interrupt context. |
| **Non-blocking timing with `millis()` instead of `delay()`** | Buttons, display, network and logging all keep running in one loop without blocking each other. |
| **Software debounce (20–30 ms) and long-press detection** | Mechanical buttons bounce; one press must count once, and a 3 s hold can mean a different action. |
| **State machine for the SPI ADC** (lab 5) | The ADS1118 needs time to convert; a timed state machine waits without blocking the rest of the program. |
| **Settings in NVS, data in SPIFFS** (lab 8+) | Small values (LED state, brightness) survive power loss in key-value storage; the growing CSV log goes to a file system. |
| **MQTT over TLS with a last-will message** (lab 9) | Port 8883 encrypts traffic to the cloud broker; the retained LWT on `<base>/status` lets the dashboard show `offline` when the board drops out. |
| **Credentials in `include/secrets.h`, not in the code** | Wi-Fi and broker credentials stay on the developer's machine (`.gitignore`); the repository ships `secrets.example.h` with placeholders. |
| **Task watchdog** (lab 10.2, exam) | A stuck loop resets the board instead of leaving it frozen in the field. |

### Build check

All 20 projects were rebuilt with PlatformIO (`espressif32`, `esp32dev`, Arduino) for this repository, labs 9.x with the placeholder `secrets.example.h`: **20 / 20 build**. Resource use of the larger ones:

| Project | RAM | Flash |
|---|---|---|
| lab08 Preferences + SPIFFS | 22,360 B (6.8 %) | 359,713 B (27.4 %) |
| lab09-1 Wi-Fi + MQTT/TLS | 46,912 B (14.3 %) | 982,061 B (74.9 %) |
| lab09-2 SoftAP + web server | 45,992 B (14.0 %) | 876,221 B (66.9 %) |
| lab09-3 AP + STA + MQTT | 47,344 B (14.4 %) | 1,023,797 B (78.1 %) |
| lab10-1 Bluetooth serial | 40,724 B (12.4 %) | 1,189,077 B (90.7 %) |

The Wi-Fi/TLS and Bluetooth stacks dominate flash use; lab 10.1 is close to the 1.25 MB default app partition, so adding features there would need a larger partition table.

**Known limit:** lab 9 uses `WiFiClientSecure::setInsecure()`, so the TLS connection is encrypted but the broker certificate is not verified. Production firmware should pin the broker's CA certificate with `setCACert()`.

## Quick Start

Requirements: [PlatformIO](https://platformio.org/) (VS Code extension or CLI), an ESP32 DevKit (`esp32dev`), or the Wokwi VS Code extension for simulation.

```bash
cd lab09-1-wifi-sta-mqtt-tls
cp include/secrets.example.h include/secrets.h     # then edit: Wi-Fi, HiveMQ host/user/password, topic
pio run                     # build
pio run -t upload           # flash the board
pio device monitor          # serial monitor, 115200 baud
```

Labs 9.1–9.3 need `include/secrets.h`; the other labs build as they are. For Wokwi, build first, then open `diagram.json` with the Wokwi extension (`wokwi.toml` points to the built firmware).

## Repository layout

```
<lab-folder>/
├── platformio.ini        board esp32dev, Arduino framework, library dependencies
├── src/main.cpp          lab firmware
├── include/              secrets.example.h (labs 9.x only)
├── diagram.json          Wokwi circuit
└── wokwi.toml            Wokwi firmware path
```
