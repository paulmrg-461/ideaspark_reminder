#pragma once

// ─── Configuración local (NO commitear) ───────────────────────────────────────
// Crea firmware/src/config.local.h con tus valores reales de WiFi/token/UID.
// Ese archivo está en .gitignore y no se sube al repositorio.
#if __has_include("config.local.h")
#include "config.local.h"
#endif

// ─── WiFi ─────────────────────────────────────────────────────────────────────
#ifndef WIFI_SSID
#define WIFI_SSID     "TU_WIFI_SSID"
#endif
#ifndef WIFI_PASS
#define WIFI_PASS     "TU_WIFI_PASSWORD"
#endif

// ─── Firebase Function ────────────────────────────────────────────────────────
#define FUNCTION_URL  "https://us-central1-devpaultodo.cloudfunctions.net/espTasks"
#ifndef ESP_TOKEN
#define ESP_TOKEN     "TU_TOKEN_SECRETO"
#endif
#ifndef FIREBASE_UID
#define FIREBASE_UID  "TU_FIREBASE_UID"
#endif

// ─── Display (SSD1306 OLED 128x64 — ideaspark MOD) ────────────────────────────
// OLED wired to D6 (GPIO12 = SDA) and D5 (GPIO14 = SCL) on this board
#define SCREEN_WIDTH    128
#define SCREEN_HEIGHT   64
#define OLED_RESET      -1
#define OLED_I2C_ADDR   0x3C
#define OLED_SDA        12   // D6
#define OLED_SCL        14   // D5

// ─── Timing ───────────────────────────────────────────────────────────────────
#define POLL_INTERVAL_MS   30000   // 30s entre polls
#define WIFI_RETRY_MAX     20      // intentos antes de mostrar offline
#define HTTP_TIMEOUT_MS    10000
#define SCROLL_INTERVAL_MS 60      // ms por pixel del scroll de la descripcion
