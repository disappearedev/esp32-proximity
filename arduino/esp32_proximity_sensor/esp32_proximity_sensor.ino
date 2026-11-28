// arduino/esp32_proximity_sensor/esp32_proximity_sensor.ino
// C++ / Arduino / ESP32 Core v2.x-v3.x / ESP32-S / NodeMCU-32S / HC-SR04

#include <WiFi.h>
#include <WebServer.h>

// --- PINOUT HARDWARE ---
// ESP32-S <---> HC-SR04
// 5V (VIN)     -> VCC (HC-SR04 requiere 5V estables)
// GND          -> GND
// GPIO 5       -> TRIG (Salida digital ESP32 -> Trig HC-SR04)
// GPIO 18      -> ECHO (Entrada digital ESP32 <- divisor resistivo <- Echo HC-SR04)
//
// NOTA IMPORTANTE DEL ECHO (5V -> 3.3V):
// El pin ECHO del HC-SR04 entrega 5V. Para proteger el ESP32 (3.3V max tolerado):
// ECHO HC-SR04 ----[ 1k ohm ]----+----> GPIO 18 ESP32
//                                |
//                             [ 2k ohm ]
//                                |
//                               GND
#define PIN_TRIG 5
#define PIN_ECHO 18

// --- CONFIGURACIÓN WI-FI ---
// Modo Punto de Acceso (AP): El ESP32 crea su propia red Wi-Fi para que el celular se conecte directo.
const char* AP_SSID = "ESP32-Proximidad";
const char* AP_PASS = "12345678"; // Minimo 8 caracteres para WPA2

// Modo Estacion (Opcional): Si deseas conectarlo al Wi-Fi de tu casa, coloca aqui tus datos.
// Si los dejas vacios, arrancara solo como Punto de Acceso.
const char* STA_SSID = "";
const char* STA_PASS = "";

// Servidor Web HTTP en puerto 80
WebServer server(80);

// Variables de medición
volatile float g_lastDistanceCm = -1.0f;
unsigned long g_lastMeasureTime = 0;
const unsigned long MEASURE_INTERVAL_MS = 60; // Frecuencia de muestreo ~16Hz

// Filtro de mediana / descarte de espurias (5 muestras)
#define FILTER_SAMPLES 5
float sampleBuffer[FILTER_SAMPLES] = {0};
uint8_t sampleIdx = 0;

// Lectura cruda del sensor con timeout
float readRawDistanceCm() {
  // Asegurar pulso limpio en bajo
  digitalWrite(PIN_TRIG, LOW);
  delayMicroseconds(4);

  // Pulso de disparo de 10 microsegundos
  digitalWrite(PIN_TRIG, HIGH);
  delayMicroseconds(10);
  digitalWrite(PIN_TRIG, LOW);

  // Leer duracion del pulso en ECHO (timeout de 30000 microsegundos = aprox 5 metros maximo)
  unsigned long duration = pulseIn(PIN_ECHO, HIGH, 30000);

  if (duration == 0) {
    // Timeout o fuera de rango
    return -1.0f;
  }

  // Velocidad del sonido a 20°C: ~343 m/s = 0.0343 cm/us
  // Distancia = (tiempo * velocidad) / 2 (ida y vuelta)
  float distance = (duration * 0.0343f) / 2.0f;

  // Rango util del HC-SR04: 2 cm a 400 cm
  if (distance < 2.0f || distance > 400.0f) {
    return -1.0f;
  }

  return distance;
}

// Mediana de 5 muestras para filtrar ruidos acústicos
float getFilteredDistance() {
  float current = readRawDistanceCm();
  if (current < 0) {
    return -1.0f;
  }

  sampleBuffer[sampleIdx] = current;
  sampleIdx = (sampleIdx + 1) % FILTER_SAMPLES;

  // Copia temporal para ordenar
  float sorted[FILTER_SAMPLES];
  memcpy(sorted, sampleBuffer, sizeof(sorted));

  for (int i = 0; i < FILTER_SAMPLES - 1; i++) {
    for (int j = i + 1; j < FILTER_SAMPLES; j++) {
      if (sorted[i] > sorted[j]) {
        float tmp = sorted[i];
        sorted[i] = sorted[j];
        sorted[j] = tmp;
      }
    }
  }

  return sorted[FILTER_SAMPLES / 2];
}

// Interfaz web integrada (HTML5 + CSS + JavaScript)
// Permite ver la distancia en vivo desde cualquier navegador si no tienes la app instalada
const char PAGE_INDEX[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html lang="es">
<head>
  <meta charset="UTF-8">
  <meta name="viewport" content="width=device-width, initial-scale=1.0">
  <title>Sensor Ultrasonico ESP32</title>
  <style>
    :root {
      --bg: #0d1117;
      --card: #161b22;
      --accent: #58a6ff;
      --green: #2ea043;
      --yellow: #d29922;
      --red: #f85149;
      --text: #f0f6fc;
      --dim: #8b949e;
    }
    * { box-sizing: border-box; margin: 0; padding: 0; }
    body {
      font-family: -apple-system, BlinkMacSystemFont, "Segoe UI", Roboto, Helvetica, Arial, sans-serif;
      background: var(--bg);
      color: var(--text);
      display: flex;
      flex-direction: column;
      align-items: center;
      min-height: 100vh;
      padding: 1.5rem;
    }
    .container {
      width: 100%;
      max-width: 420px;
      display: flex;
      flex-direction: column;
      gap: 1.25rem;
    }
    header { text-align: center; }
    h1 { font-size: 1.4rem; font-weight: 600; }
    p.sub { font-size: 0.85rem; color: var(--dim); margin-top: 0.25rem; }
    .card {
      background: var(--card);
      border: 1px solid #30363d;
      border-radius: 14px;
      padding: 1.5rem;
      text-align: center;
      box-shadow: 0 8px 24px rgba(0,0,0,0.4);
    }
    .value-display {
      font-size: 3.5rem;
      font-weight: 800;
      letter-spacing: -1px;
      margin: 0.5rem 0;
      font-variant-numeric: tabular-nums;
      transition: color 0.2s ease;
    }
    .unit { font-size: 1.2rem; color: var(--dim); font-weight: 400; }
    .status-badge {
      display: inline-block;
      padding: 0.35rem 0.9rem;
      border-radius: 20px;
      font-size: 0.85rem;
      font-weight: 600;
      text-transform: uppercase;
      letter-spacing: 0.5px;
    }
    .bar-container {
      width: 100%;
      height: 14px;
      background: #21262d;
      border-radius: 7px;
      overflow: hidden;
      margin-top: 1rem;
    }
    .bar-fill {
      height: 100%;
      width: 0%;
      background: var(--accent);
      transition: width 0.15s ease, background 0.2s ease;
    }
    .info-grid {
      display: grid;
      grid-template-columns: 1fr 1fr;
      gap: 0.75rem;
    }
    .info-box {
      background: #0d1117;
      border: 1px solid #21262d;
      border-radius: 8px;
      padding: 0.75rem;
      font-size: 0.8rem;
    }
    .info-box span { display: block; color: var(--dim); margin-bottom: 0.2rem; }
    .info-box b { font-size: 1rem; }
  </style>
</head>
<body>
  <div class="container">
    <header>
      <h1>ESP32 Proximity</h1>
      <p class="sub">Sensor HC-SR04 &bull; Monitoreo en Vivo</p>
    </header>

    <div class="card">
      <div id="badge" class="status-badge" style="background:#21262d; color:#8b949e;">Conectando...</div>
      <div class="value-display" id="dist">--.-</div>
      <span class="unit" id="unit-label">centímetros</span>

      <div class="bar-container">
        <div class="bar-fill" id="bar"></div>
      </div>
    </div>

    <div class="info-grid">
      <div class="info-box">
        <span>Pulgadas</span>
        <b id="dist-in">--.- in</b>
      </div>
      <div class="info-box">
        <span>Tasa de Muestreo</span>
        <b id="rate">~16 Hz</b>
      </div>
    </div>
  </div>

  <script>
    const distEl = document.getElementById('dist');
    const distInEl = document.getElementById('dist-in');
    const badgeEl = document.getElementById('badge');
    const barEl = document.getElementById('bar');

    async function poll() {
      try {
        const res = await fetch('/distance');
        if (!res.ok) throw new Error('HTTP ' + res.status);
        const data = await res.json();

        if (data.valid && data.distance >= 0) {
          const cm = data.distance;
          const inch = (cm / 2.54).toFixed(1);
          distEl.textContent = cm.toFixed(1);
          distInEl.textContent = inch + ' in';

          // Porcentaje inverso de cercania (0 a 100cm mapeado a 100% a 0%)
          let pct = Math.max(0, Math.min(100, (1 - (cm / 100)) * 100));
          barEl.style.width = pct + '%';

          if (cm < 10) {
            badgeEl.textContent = 'PELIGRO (MUY CERCA)';
            badgeEl.style.background = '#f85149';
            badgeEl.style.color = '#ffffff';
            barEl.style.background = '#f85149';
            distEl.style.color = '#f85149';
          } else if (cm < 25) {
            badgeEl.textContent = 'PRECAUCION';
            badgeEl.style.background = '#d29922';
            badgeEl.style.color = '#ffffff';
            barEl.style.background = '#d29922';
            distEl.style.color = '#d29922';
          } else {
            badgeEl.textContent = 'SEGURO';
            badgeEl.style.background = '#2ea043';
            badgeEl.style.color = '#ffffff';
            barEl.style.background = '#2ea043';
            distEl.style.color = '#2ea043';
          }
        } else {
          distEl.textContent = '---';
          distInEl.textContent = '--- in';
          badgeEl.textContent = 'FUERA DE RANGO';
          badgeEl.style.background = '#30363d';
          badgeEl.style.color = '#8b949e';
          barEl.style.width = '0%';
          distEl.style.color = '#8b949e';
        }
      } catch (err) {
        badgeEl.textContent = 'DESCONECTADO';
        badgeEl.style.background = '#30363d';
        badgeEl.style.color = '#f85149';
      }
      setTimeout(poll, 120);
    }
    poll();
  </script>
</body>
</html>
)rawliteral";

// Manejador HTTP: Página principal
void handleRoot() {
  server.send(200, "text/html", PAGE_INDEX);
}

// Manejador HTTP: Endpoint JSON para la App Móvil Flutter y API REST
void handleDistanceJson() {
  float d = g_lastDistanceCm;
  char buf[96];
  if (d >= 0.0f) {
    snprintf(buf, sizeof(buf), "{\"distance\":%.2f,\"unit\":\"cm\",\"valid\":true}", d);
  } else {
    snprintf(buf, sizeof(buf), "{\"distance\":-1.0,\"unit\":\"cm\",\"valid\":false}");
  }

  // Permitir CORS para cualquier cliente móvil o web
  server.sendHeader("Access-Control-Allow-Origin", "*");
  server.sendHeader("Access-Control-Allow-Methods", "GET, OPTIONS");
  server.sendHeader("Access-Control-Allow-Headers", "Content-Type");
  server.send(200, "application/json", buf);
}

// Manejador HTTP: Opciones CORS pre-flight
void handleOptions() {
  server.sendHeader("Access-Control-Allow-Origin", "*");
  server.sendHeader("Access-Control-Allow-Methods", "GET, OPTIONS");
  server.sendHeader("Access-Control-Allow-Headers", "Content-Type");
  server.send(204);
}

// Manejador HTTP: Información del sistema
void handleStatus() {
  char buf[160];
  snprintf(buf, sizeof(buf),
    "{\"uptime\":%lu,\"heap\":%u,\"ap_ip\":\"%s\",\"sta_ip\":\"%s\"}",
    millis() / 1000,
    ESP.getFreeHeap(),
    WiFi.softAPIP().toString().c_str(),
    WiFi.localIP().toString().c_str()
  );
  server.sendHeader("Access-Control-Allow-Origin", "*");
  server.send(200, "application/json", buf);
}

void setup() {
  Serial.begin(115200);
  delay(500);
  Serial.println("\n[INIT] ESP32-S Sensor Proximidad HC-SR04");

  // Configuración de pines de entrada/salida
  pinMode(PIN_TRIG, OUTPUT);
  pinMode(PIN_ECHO, INPUT);
  digitalWrite(PIN_TRIG, LOW);

  // Inicializar buffer de filtro
  for (int i = 0; i < FILTER_SAMPLES; i++) {
    sampleBuffer[i] = 100.0f;
  }

  // Configuración Wi-Fi
  WiFi.mode(WIFI_AP_STA);

  // 1. Iniciar Punto de Acceso (AP)
  bool apOk = WiFi.softAP(AP_SSID, AP_PASS);
  if (apOk) {
    Serial.printf("[WIFI AP] Red creada: %s | Pass: %s\n", AP_SSID, AP_PASS);
    Serial.printf("[WIFI AP] IP Gateway: %s\n", WiFi.softAPIP().toString().c_str());
  } else {
    Serial.println("[WIFI AP] Error al iniciar Punto de Acceso");
  }

  // 2. Conectar a red Wi-Fi existente si se configuró
  if (strlen(STA_SSID) > 0) {
    Serial.printf("[WIFI STA] Conectando a red: %s ...\n", STA_SSID);
    WiFi.begin(STA_SSID, STA_PASS);
    unsigned long startAttempt = millis();
    while (WiFi.status() != WL_CONNECTED && millis() - startAttempt < 8000) {
      delay(250);
      Serial.print(".");
    }
    if (WiFi.status() == WL_CONNECTED) {
      Serial.printf("\n[WIFI STA] Conectado! IP asignada: %s\n", WiFi.localIP().toString().c_str());
    } else {
      Serial.println("\n[WIFI STA] Tiempo de espera agotado. Se mantendrá el modo AP.");
    }
  }

  // Rutas del Servidor HTTP
  server.on("/", HTTP_GET, handleRoot);
  server.on("/distance", HTTP_GET, handleDistanceJson);
  server.on("/distance", HTTP_OPTIONS, handleOptions);
  server.on("/status", HTTP_GET, handleStatus);

  server.begin();
  Serial.println("[HTTP] Servidor listo en puerto 80");
}

void loop() {
  server.handleClient();

  unsigned long now = millis();
  if (now - g_lastMeasureTime >= MEASURE_INTERVAL_MS) {
    g_lastMeasureTime = now;
    g_lastDistanceCm = getFilteredDistance();

    // Telemetría periódica en Serial cada ~500ms
    static unsigned long lastSerialPrint = 0;
    if (now - lastSerialPrint >= 500) {
      lastSerialPrint = now;
      if (g_lastDistanceCm >= 0) {
        Serial.printf("[SENSOR] Distancia: %.1f cm (%.1f in)\n",
          g_lastDistanceCm, g_lastDistanceCm / 2.54f);
      } else {
        Serial.println("[SENSOR] Fuera de rango o sin eco");
      }
    }
  }
}
