// secrets.example.h -- copy to secrets.h (same folder) and fill in your own values.
// secrets.h is listed in .gitignore and must never be committed.
#pragma once

// Wi-Fi network the board joins (station mode)
#define WIFI_SSID       "your-wifi-ssid"
#define WIFI_PASSWORD   "your-wifi-password"

// Access point the board creates (lab 9.2 / 9.3); password needs at least 8 characters
#define AP_SSID         "ESP32-LAB09"
#define AP_PASSWORD     "change-me-123"

// MQTT broker (HiveMQ Cloud, TLS on port 8883)
#define MQTT_HOST       "your-cluster-id.s1.eu.hivemq.cloud"
#define MQTT_USER       "your-mqtt-username"
#define MQTT_PASSWORD   "your-mqtt-password"
#define MQTT_BASE_TOPIC "embsys/lab09/your-team-id"