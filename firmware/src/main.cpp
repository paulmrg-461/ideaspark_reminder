#include <Arduino.h>
#include <ESP8266WiFi.h>
#include <ESP8266HTTPClient.h>
#include <WiFiClientSecureBearSSL.h>
#include <ArduinoJson.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include "config.h"

Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, OLED_RESET);

struct AppState {
  int urgentCount = 0;
  int pendingCount = 0;
  String urgentName = "";
  String nextTask = "";
  String aiTip = "";
  bool isOnline = false;
};

AppState state;
unsigned long lastPoll = 0;

// ─── Display helpers ──────────────────────────────────────────────────────────

void displayClear() {
  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);
  display.setTextSize(1);
}

void displayFlush() {
  display.display();
}

void showBoot() {
  displayClear();
  display.setCursor(10, 10);
  display.setTextSize(2);
  display.println("IdeaSpark");
  display.setTextSize(1);
  display.setCursor(20, 35);
  display.println("Productivity Desk");
  display.setCursor(30, 50);
  display.println("Iniciando...");
  displayFlush();
}

void showConnecting() {
  displayClear();
  display.setCursor(0, 20);
  display.println("Conectando WiFi...");
  display.println(WIFI_SSID);
  displayFlush();
}

void showOffline() {
  displayClear();
  display.setTextSize(2);
  display.setCursor(10, 5);
  display.println("[OFFLINE]");
  display.setTextSize(1);
  display.setCursor(0, 30);
  display.println("WiFi desconectado.");
  display.println("Reintentando...");
  displayFlush();
}

void renderTasks() {
  displayClear();

  // Row 0-9: status bar
  if (state.urgentCount > 0) {
    display.fillRect(0, 0, SCREEN_WIDTH, 10, SSD1306_WHITE);
    display.setTextColor(SSD1306_BLACK);
    display.setCursor(2, 1);
    display.print("! ");
    display.print(state.urgentCount);
    display.print(" URGENTE: ");
    display.print(state.urgentName.substring(0, 10));
    display.setTextColor(SSD1306_WHITE);
  } else {
    display.setCursor(0, 1);
    display.print("Pendientes: ");
    display.print(state.pendingCount);
    if (state.pendingCount == 0) display.print("  Todo OK!");
  }

  // Divider
  display.drawLine(0, 11, SCREEN_WIDTH - 1, 11, SSD1306_WHITE);

  // Row 13-21: next task
  display.setCursor(0, 13);
  display.print("> ");
  String truncTask = state.nextTask.length() > 19
    ? state.nextTask.substring(0, 19)
    : state.nextTask;
  display.print(truncTask);

  // Divider
  display.drawLine(0, 23, SCREEN_WIDTH - 1, 23, SSD1306_WHITE);

  // Row 25-41: AI tip (2 lines of 21 chars each)
  display.setCursor(0, 25);
  display.print("AI: ");
  String tip = state.aiTip;
  if (tip.length() > 40) tip = tip.substring(0, 40);
  // Wrap at 21 chars
  if (tip.length() > 21) {
    display.println(tip.substring(0, 21));
    display.setCursor(0, 34);
    display.print(tip.substring(21));
  } else {
    display.print(tip);
  }

  // Row 55: footer
  display.drawLine(0, 53, SCREEN_WIDTH - 1, 53, SSD1306_WHITE);
  display.setCursor(0, 55);
  display.print("WiFi ");
  display.print(WiFi.RSSI());
  display.print("dBm");
  display.setCursor(75, 55);
  display.print("@30s poll");

  displayFlush();
}

// ─── Network ──────────────────────────────────────────────────────────────────

bool connectWiFi() {
  if (WiFi.status() == WL_CONNECTED) return true;
  showConnecting();
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  for (int i = 0; i < WIFI_RETRY_MAX; i++) {
    if (WiFi.status() == WL_CONNECTED) return true;
    delay(500);
  }
  return false;
}

bool fetchTasks() {
  BearSSL::WiFiClientSecure client;
  client.setInsecure();  // Use cert fingerprint in production

  HTTPClient http;
  String url = String(FUNCTION_URL) + "?uid=" + String(FIREBASE_UID);

  if (!http.begin(client, url)) return false;
  http.addHeader("X-ESP-Token", ESP_TOKEN);
  http.setTimeout(HTTP_TIMEOUT_MS);

  int code = http.GET();
  if (code != 200) {
    Serial.printf("HTTP error: %d\n", code);
    http.end();
    return false;
  }

  String payload = http.getString();
  http.end();

  JsonDocument doc;
  if (deserializeJson(doc, payload) != DeserializationError::Ok) return false;

  state.pendingCount = doc["pending_count"] | 0;
  state.nextTask     = doc["next_task"] | "";
  state.aiTip        = doc["ai_tip"] | "";

  JsonArray urgent = doc["urgent"].as<JsonArray>();
  state.urgentCount  = (int)urgent.size();
  state.urgentName   = state.urgentCount > 0
    ? urgent[0]["name"].as<String>()
    : "";

  return true;
}

// ─── Main ─────────────────────────────────────────────────────────────────────

void setup() {
  Serial.begin(115200);
  Wire.begin();

  if (!display.begin(SSD1306_SWITCHCAPVCC, OLED_I2C_ADDR)) {
    Serial.println(F("SSD1306 init failed"));
    while (true) delay(1000);
  }

  showBoot();
  delay(1500);

  state.isOnline = connectWiFi();

  if (state.isOnline) {
    fetchTasks();
    renderTasks();
  } else {
    showOffline();
  }

  lastPoll = millis();
}

void loop() {
  if (WiFi.status() != WL_CONNECTED) {
    state.isOnline = false;
    showOffline();
    state.isOnline = connectWiFi();
    if (!state.isOnline) return;
  }

  unsigned long now = millis();
  if (now - lastPoll >= POLL_INTERVAL_MS) {
    lastPoll = now;
    if (fetchTasks()) {
      renderTasks();
    }
  }

  delay(100);
}
