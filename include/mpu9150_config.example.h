#pragma once

// Copy this file to mpu9150_config.h and enter your 2.4 GHz Wi-Fi details.
// If connection fails, the ESP32 starts its own access point instead.
#define WIFI_SSID "YOUR_WIFI_NAME"
#define WIFI_PASSWORD "YOUR_WIFI_PASSWORD"

// Access-point fallback credentials.
#define AP_SSID "MPU9150-Dashboard"
#define AP_PASSWORD "mpu9150esp32"  // At least 8 characters

