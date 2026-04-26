#pragma once

// WiFi
#define WIFI_SSID     "TU_WIFI_SSID"
#define WIFI_PASS     "TU_WIFI_PASSWORD"

// Firebase Function
#define FUNCTION_URL  "https://us-central1-devpaultodo.cloudfunctions.net/espTasks"
#define ESP_TOKEN     "TU_TOKEN_SECRETO"
#define FIREBASE_UID  "TU_FIREBASE_UID"

// Display (SSD1306 OLED 128x64 — ideaspark MOD)
#define SCREEN_WIDTH    128
#define SCREEN_HEIGHT   64
#define OLED_RESET      -1
#define OLED_I2C_ADDR   0x3C

// Timing
#define POLL_INTERVAL_MS   30000   // 30s entre polls
#define WIFI_RETRY_MAX     20      // intentos antes de mostrar offline
#define HTTP_TIMEOUT_MS    10000
