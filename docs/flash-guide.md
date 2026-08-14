# Guía: Despliegue ESP8266 IdeaSpark Reminder

## Requisitos

| Herramienta | Versión mínima | Instalación |
|---|---|---|
| VS Code | cualquiera | https://code.visualstudio.com |
| PlatformIO IDE (extensión) | latest | VS Code Extensions: `PlatformIO IDE` |
| Node.js | 20.x | https://nodejs.org |
| Firebase CLI | 13.x | `npm install -g firebase-tools` |
| Driver CH340/CP2102 | según placa | Ver paso 1 |

---

## Paso 1 — Driver USB-Serial

La placa IdeaSpark ESP8266 MOD usa chip **CH340G**.

### Linux
```bash
# Verificar si ya está cargado
lsmod | grep ch341
# Agregar usuario al grupo dialout
sudo usermod -a -G dialout $USER
# Reiniciar sesión o ejecutar:
newgrp dialout
```

### Windows
Descargar e instalar: https://www.wch-ic.com/downloads/CH341SER_EXE.html

### Verificar puerto detectado
```bash
# Linux/Mac
ls /dev/ttyUSB*    # → /dev/ttyUSB0

# Windows → Administrador de Dispositivos → Puertos COM
```

---

## Paso 2 — Desplegar Firebase Function

### 2.1 Inicializar Functions en el proyecto Flutter

```bash
cd /home/devpaul/Documents/dev_projects/DevPaul/devpaul_todo_app
firebase login
firebase init functions
# Seleccionar: proyecto existente → devpaultodo
# Lenguaje: TypeScript
# NO sobreescribir archivos existentes
```

### 2.2 Copiar el código de la función

Copiar el contenido de `functions/src/index.ts` de este repositorio al directorio `functions/src/index.ts` del proyecto Flutter.

### 2.3 Configurar secrets

```bash
# Token secreto para el ESP (inventar string aleatorio, ej: openssl rand -hex 16)
firebase functions:config:set esp.token="TU_TOKEN_SECRETO_AQUI"

# API Key de Gemini (obtener en https://aistudio.google.com/app/apikey)
firebase functions:config:set gemini.key="TU_GEMINI_API_KEY"
```

### 2.4 Crear índice en Firestore

En la consola de Firebase → Firestore → Índices → Crear índice:

| Campo | Tipo |
|---|---|
| `status` | Ascending |
| `dueDate` | Ascending |

Colección: `tasks` (subcollección de `users/{uid}/tasks`)

O ejecutar directamente con la CLI:
```bash
# Agregar en firestore.indexes.json del proyecto Flutter:
{
  "indexes": [
    {
      "collectionGroup": "tasks",
      "queryScope": "COLLECTION",
      "fields": [
        { "fieldPath": "status", "order": "ASCENDING" },
        { "fieldPath": "dueDate", "order": "ASCENDING" }
      ]
    }
  ]
}
```

### 2.5 Desplegar

```bash
cd functions
npm install
npm run build
cd ..
firebase deploy --only functions
```

**Resultado esperado:**
```
✔ functions[espTasks(us-central1)]: Successful create operation.
Function URL: https://us-central1-devpaultodo.cloudfunctions.net/espTasks
```

### 2.6 Probar el endpoint

```bash
curl -H "X-ESP-Token: TU_TOKEN_SECRETO_AQUI" \
  "https://us-central1-devpaultodo.cloudfunctions.net/espTasks?uid=TU_UID"
```

Respuesta esperada:
```json
{
  "urgent": [],
  "pending_count": 3,
  "next_task": "Entregar reporte",
  "ai_tip": "Empieza con la tarea más difícil"
}
```

---

## Paso 3 — Configurar firmware

Editar `firmware/src/config.h`:

```cpp
#define WIFI_SSID     "NombreDetuRed"
#define WIFI_PASS     "PasswordWiFi"
#define ESP_TOKEN     "TU_TOKEN_SECRETO_AQUI"   // mismo que functions:config
#define FIREBASE_UID  "abc123xyz..."             // tu UID de Firebase Auth
```

### Obtener tu Firebase UID

Opción A — Firebase Console:
`Authentication → Users → copiar UID de tu cuenta`

Opción B — Desde Flutter (ejecutar en debug):
```dart
print(FirebaseAuth.instance.currentUser?.uid);
```

---

## Paso 4 — Cargar firmware con PlatformIO

### 4.1 Abrir proyecto

```
VS Code → File → Open Folder → seleccionar:
/home/devpaul/Documents/dev_projects/DevPaul/esp32/ideaspark_reminder/firmware
```

### 4.2 Conectar placa

1. Conectar cable USB (datos, no solo carga) a la placa IdeaSpark
2. Verificar que el puerto aparece: `ls /dev/ttyUSB*`

### 4.3 Build & Upload

En VS Code con PlatformIO:

```
PlatformIO sidebar → esp8266mod → Upload
```

O con CLI:
```bash
cd firmware
pio run --target upload --upload-port /dev/ttyUSB0
```

### 4.4 Monitorear Serial

```bash
pio device monitor --port /dev/ttyUSB0 --baud 115200
```

Salida esperada al arrancar:
```
Conectando WiFi...
...WiFi conectado
Fetching tasks...
HTTP 200 OK
Pending: 3 | Urgent: 0
Display updated.
```

---

## Paso 5 — Verificar display

La pantalla OLED debe mostrar:

```
┌────────────────────────┐
│ Pendientes: 3  OK      │
│────────────────────────│
│ > Entregar reporte     │
│────────────────────────│
│ AI: Empieza lo dificil │
│     primero hoy        │
│────────────────────────│
│ WiFi -65dBm  @30s poll │
└────────────────────────┘
```

Si hay urgentes (< 24h):
```
┌────────────────────────┐
│█! 1 URGENTE: Reporte  █│  ← fondo blanco
│────────────────────────│
...
```

---

## Solución de problemas

| Síntoma | Causa | Fix |
|---|---|---|
| `SSD1306 init failed` | I2C address incorrecto | Cambiar `OLED_I2C_ADDR` a `0x3D` en config.h |
| `HTTP error: 401` | Token no coincide | Verificar `ESP_TOKEN` == `functions:config esp.token` |
| `HTTP error: 400` | UID vacío o incorrecto | Verificar `FIREBASE_UID` en config.h |
| No conecta WiFi | SSID/pass incorrecto | Verificar credenciales, red 2.4GHz (no 5GHz) |
| Display vacío | Cable SDA/SCL invertido | Verificar pines D1/D2 |
| `deserializeJson` falla | Buffer insuficiente | Aumentar `JsonDocument doc(2048)` en main.cpp |

---

## Pinout IdeaSpark ESP8266 MOD

| Función | Pin placa | GPIO |
|---|---|---|
| SDA (OLED) | D6 | GPIO12 |
| SCL (OLED) | D5 | GPIO14 |
| USB-Serial | — | CH340G integrado |

> La pantalla OLED viene **soldada** en la placa IdeaSpark. No requiere cableado adicional. El display es un **SSD1306 bicolor** (franja superior amarilla + resto azul), con la franja amarilla en los primeros ~16px de la parte superior del cristal.
