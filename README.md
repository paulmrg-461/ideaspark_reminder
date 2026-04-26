# IdeaSpark Reminder

ESP8266 IdeaSpark MOD productivity desk display. Polls Firebase for pending tasks from your Flutter TODO app and shows urgency + AI tips on the built-in OLED screen.

---

## How it works

```
Flutter TODO App
      │ create/update task
      ▼
  Firestore (users/{uid}/tasks)
      │ trigger
      ▼
Firebase Function /espTasks
  ├── query pending tasks
  ├── call Gemini API → tip
  └── return JSON
      │ HTTP GET every 30s
      ▼
ESP8266 IdeaSpark MOD
      │ parse JSON
      ▼
  OLED 128x64 display
```

---

## Display layout

```
┌────────────────────────┐
│ Pendientes: 3  OK      │  ← status bar (red bg if urgent)
│────────────────────────│
│ > Entregar reporte     │  ← next task by due date
│────────────────────────│
│ AI: Empieza lo difícil │  ← Gemini tip (≤55 chars)
│     primero hoy        │
│────────────────────────│
│ WiFi -65dBm  @30s poll │  ← signal + poll interval
└────────────────────────┘
```

Urgent mode (task due < 24h):
```
┌────────────────────────┐
│█ ! 1 URGENTE: Reporte █│  ← inverted white bar
...
```

---

## Stack

| Layer | Tech |
|---|---|
| Embedded | C++ / PlatformIO / Arduino framework |
| Display | SSD1306 OLED 128x64 (I2C 0x3C) |
| Connectivity | ESP8266 WiFi → HTTPS |
| Backend | Firebase Functions v2 (Node 20 / TypeScript) |
| Database | Cloud Firestore (`users/{uid}/tasks`) |
| AI | Gemini 1.5 Flash API |
| Mobile app | Flutter (separate repo: `devpaul_todo_app`) |

---

## Project structure

```
ideaspark_reminder/
├── firmware/
│   ├── platformio.ini      # board config + lib deps
│   └── src/
│       ├── config.h        # WiFi, token, UID — EDIT BEFORE FLASHING
│       └── main.cpp        # polling loop + OLED renderer
├── functions/
│   ├── package.json
│   ├── tsconfig.json
│   └── src/
│       └── index.ts        # espTasks HTTP endpoint
└── docs/
    └── flash-guide.md      # step-by-step deploy guide
```

---

## Quick start

### 1. Deploy Firebase Function

```bash
# In devpaul_todo_app/ directory
firebase functions:config:set \
  esp.token="your-secret-token" \
  gemini.key="your-gemini-api-key"

# Copy functions/src/index.ts to the Flutter project's functions/src/
firebase deploy --only functions
```

Create Firestore composite index: `status ASC + dueDate ASC` on collection `tasks`.

### 2. Configure firmware

Edit `firmware/src/config.h`:

```cpp
#define WIFI_SSID     "your_network"
#define WIFI_PASS     "your_password"
#define ESP_TOKEN     "your-secret-token"   // must match functions:config
#define FIREBASE_UID  "your-firebase-uid"   // Firebase Auth → Users
```

### 3. Flash

```bash
cd firmware
pio run --target upload --upload-port /dev/ttyUSB0
pio device monitor --baud 115200
```

Full guide: [`docs/flash-guide.md`](docs/flash-guide.md)

---

## API contract

`GET /espTasks?uid={uid}` — requires header `X-ESP-Token: <token>`

```json
{
  "urgent": [{ "name": "Reporte", "dueDate": "2026-04-27T10:00:00Z" }],
  "pending_count": 4,
  "next_task": "Entregar reporte",
  "ai_tip": "Empieza lo más difícil primero"
}
```

| Code | Meaning |
|---|---|
| 200 | OK |
| 400 | Missing `uid` param |
| 401 | Invalid or missing `X-ESP-Token` |

---

## Hardware

| Component | Detail |
|---|---|
| Board | IdeaSpark ESP8266 MOD |
| Display | OLED 0.96" SSD1306 128×64 (built-in) |
| I2C SDA | D2 / GPIO4 |
| I2C SCL | D1 / GPIO5 |
| USB-Serial | CH340G (driver required on Windows) |
| Power | 5V via USB |

> Network must be **2.4 GHz**. ESP8266 does not support 5 GHz.

---

## Troubleshooting

| Symptom | Fix |
|---|---|
| `SSD1306 init failed` | Change `OLED_I2C_ADDR` to `0x3D` in config.h |
| `HTTP error: 401` | Token mismatch — verify `ESP_TOKEN` == `functions:config esp.token` |
| `HTTP error: 400` | Wrong or empty `FIREBASE_UID` |
| No WiFi | Check credentials, confirm 2.4 GHz band |
| Empty display | Swap D1/D2 pins |

---

## Requirements

- VS Code + PlatformIO IDE extension
- Node.js 20+
- Firebase CLI 13+: `npm install -g firebase-tools`
- Gemini API key: https://aistudio.google.com/app/apikey
