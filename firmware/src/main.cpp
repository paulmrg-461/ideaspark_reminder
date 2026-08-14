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
  String description = "";
  String aiTip = "";
  bool isOnline = false;
};

AppState state;
unsigned long lastPoll = 0;

// Scrolling marquee state
int scrollX = 0;
unsigned long lastScroll = 0;
int titleScrollChar = 0;
unsigned long lastTitleScroll = 0;

// ─── Layout constants ─────────────────────────────────────────────────────────

const int TITLE_X    = 2;
const int TITLE_Y    = 4;     // título de tarea (franja amarilla, y 0-15)
const int TITLE_W    = 17;    // chars visibles del título (deja espacio para el WiFi)
const int DIV_BAND   = 16;    // divisor en el límite amarillo/azul
const int DESC_Y1    = 18;    // descripción línea 1 (scroll)
const int CHARS_PER_LINE = 22;  // caracteres por línea del marquee
const int MARQUEE_GAP    = 18;  // px de separación entre vueltas del scroll
const int TITLE_SCROLL_MS = 400; // ms por paso de scroll del título

// ─── Display helpers ──────────────────────────────────────────────────────────

void displayClear() {
  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);
  display.setTextSize(1);
}

void displayFlush() {
  display.display();
}

String clip(const String& s, int maxLen) {
  return (int)s.length() > maxLen ? s.substring(0, maxLen) : s;
}

void centerText(const String& s, int y, uint8_t size) {
  display.setTextSize(size);
  int16_t x1, y1;
  uint16_t w, h;
  display.getTextBounds(s, 0, 0, &x1, &y1, &w, &h);
  display.setCursor((SCREEN_WIDTH - w) / 2, y);
  display.print(s);
  display.setTextSize(1);
}

void drawDivider(int y) {
  display.drawLine(0, y, SCREEN_WIDTH - 1, y, SSD1306_WHITE);
}

void drawWifiBars(int x, int y, int rssi, uint16_t color) {
  int bars = (rssi > -55) ? 4 : (rssi > -67) ? 3 : (rssi > -78) ? 2 : (rssi > -88) ? 1 : 0;
  for (int i = 0; i < 4; i++) {
    int h = 2 + i * 2;               // heights: 2, 4, 6, 8
    int bx = x + i * 5;
    if (i < bars) {
      display.fillRect(bx, y + 8 - h, 3, h, color);
    } else {
      display.drawRect(bx, y + 8 - h, 3, h, color);
    }
  }
}

void drawDescriptionMarquee() {
  const String& text = state.description;
  int len = text.length();
  if (len == 0) return;

  int textW = len * 6;
  if (textW <= SCREEN_WIDTH) {
    display.setCursor(0, DESC_Y1);
    display.print(text);
    return;
  }

  int startChar = scrollX / 6;
  int x0 = -(scrollX % 6);   // -5..0 for smooth 1px scroll

  for (int line = 0; line < 3; line++) {
    display.setCursor(x0, DESC_Y1 + line * 9);
    for (int i = 0; i < CHARS_PER_LINE; i++) {
      int vchar = startChar + line * CHARS_PER_LINE + i;
      display.print((vchar < len) ? text.charAt(vchar) : ' ');
    }
  }
}

// Advance the scroll by one pixel; returns true if the screen needs a redraw.
bool animateDescription() {
  if (state.description.length() == 0) return false;
  int textW = state.description.length() * 6;
  if (textW <= SCREEN_WIDTH) return false;
  int total = textW + MARQUEE_GAP;
  scrollX = (scrollX + 1) % total;
  return true;
}

// ─── Screens ──────────────────────────────────────────────────────────────────

void showBoot() {
  displayClear();
  centerText("IdeaSpark", 12, 2);
  centerText("Productivity Desk", 32, 1);
  centerText("Iniciando...", 46, 1);
  displayFlush();
}

void showConnecting() {
  displayClear();
  centerText("Conectando WiFi...", 24, 1);
  centerText(clip(String(WIFI_SSID), 21), 36, 1);
  displayFlush();
}

void showOffline() {
  displayClear();
  centerText("[ OFFLINE ]", 12, 2);
  centerText("WiFi desconectado.", 36, 1);
  centerText("Reintentando...", 46, 1);
  displayFlush();
}

// Draw the task title in the yellow band, scrolling in char steps if too long.
void drawTitle() {
  String title = state.nextTask.length() > 0 ? state.nextTask : "Sin tareas";
  int len = title.length();

  display.setCursor(TITLE_X, TITLE_Y);
  if (len <= TITLE_W) {
    display.print(title);
    return;
  }

  for (int i = 0; i < TITLE_W; i++) {
    display.print(title.charAt((titleScrollChar + i) % len));
  }
}

void renderTasks() {
  displayClear();

  // ── Franja amarilla (arriba): título (izq) + señal WiFi (der) ──
  int rssi = (WiFi.status() == WL_CONNECTED) ? WiFi.RSSI() : -100;
  drawWifiBars(106, TITLE_Y, rssi, SSD1306_WHITE);
  drawTitle();
  drawDivider(DIV_BAND);

  // ── Descripción (3 líneas, scroll) ──
  drawDescriptionMarquee();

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
  state.description  = doc["description"] | "";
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
  delay(500);
  Wire.begin(OLED_SDA, OLED_SCL);

  if (!display.begin(SSD1306_SWITCHCAPVCC, OLED_I2C_ADDR, true, false)) {
    Serial.println(F("SSD1306 init failed"));
    while (true) delay(1000);
  }

  display.setRotation(0);  // 0 = normal (franja amarilla arriba)

  Serial.println(F("SSD1306 init OK"));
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
      scrollX = 0;
      titleScrollChar = 0;
      renderTasks();
    }
  }

  // Animate description marquee
  if (state.isOnline && now - lastScroll >= SCROLL_INTERVAL_MS) {
    lastScroll = now;
    if (animateDescription()) {
      renderTasks();
    }
  }

  // Animate title scroll
  if (state.isOnline && state.nextTask.length() > TITLE_W &&
      now - lastTitleScroll >= TITLE_SCROLL_MS) {
    lastTitleScroll = now;
    titleScrollChar = (titleScrollChar + 1) % state.nextTask.length();
    renderTasks();
  }

  delay(10);
}
