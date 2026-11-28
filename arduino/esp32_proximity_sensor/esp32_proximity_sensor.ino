// arduino/esp32_proximity_sensor/esp32_proximity_sensor.ino
// C++ / Arduino / ESP32 Core / Target: ESP32-S / NodeMCU-32S / HC-SR04 Serial Monitor

#define PIN_TRIG 5
#define PIN_ECHO 18

// Rango válido del HC-SR04 en centímetros
const float MIN_DISTANCE_CM = 2.0f;
const float MAX_DISTANCE_CM = 400.0f;

// Frecuencia de muestreo en ms (~10 lecturas por segundo)
const unsigned long SAMPLE_INTERVAL_MS = 100;

// Filtro de mediana de 5 muestras para eliminar falsos ecos y ruido
#define FILTER_SIZE 5
float g_samples[FILTER_SIZE] = {0};
uint8_t g_sampleIndex = 0;

// Lectura de pulso ultrasónico con timeout de 30 ms (~5 m máx)
float readRawDistanceCm() {
  digitalWrite(PIN_TRIG, LOW);
  delayMicroseconds(4);

  // Pulso de disparo de 10 us
  digitalWrite(PIN_TRIG, HIGH);
  delayMicroseconds(10);
  digitalWrite(PIN_TRIG, LOW);

  unsigned long duration = pulseIn(PIN_ECHO, HIGH, 30000);

  if (duration == 0) {
    return -1.0f; // Timeout / sin eco
  }

  // Distancia = tiempo * 0.0343 / 2
  float distance = (duration * 0.0343f) / 2.0f;

  if (distance < MIN_DISTANCE_CM || distance > MAX_DISTANCE_CM) {
    return -1.0f;
  }

  return distance;
}

// Mediana móvil para estabilidad visual
float getFilteredDistance() {
  float current = readRawDistanceCm();
  if (current < 0) {
    return -1.0f;
  }

  g_samples[g_sampleIndex] = current;
  g_sampleIndex = (g_sampleIndex + 1) % FILTER_SIZE;

  float sorted[FILTER_SIZE];
  memcpy(sorted, g_samples, sizeof(sorted));

  for (int i = 0; i < FILTER_SIZE - 1; i++) {
    for (int j = i + 1; j < FILTER_SIZE; j++) {
      if (sorted[i] > sorted[j]) {
        float tmp = sorted[i];
        sorted[i] = sorted[j];
        sorted[j] = tmp;
      }
    }
  }

  return sorted[FILTER_SIZE / 2];
}

// Genera una barra visual ASCII según la cercanía (0 a 100 cm)
void printProximityBar(float cm) {
  const int maxBars = 20;
  if (cm < 0 || cm > 100.0f) {
    Serial.print("[                    ] ");
    return;
  }

  // Más barras cuanto más cerca esté el objeto
  int filled = (int)((1.0f - (cm / 100.0f)) * maxBars);
  if (filled < 1) filled = 1;
  if (filled > maxBars) filled = maxBars;

  Serial.print("[");
  for (int i = 0; i < maxBars; i++) {
    if (i < filled) {
      Serial.print("#");
    } else {
      Serial.print(" ");
    }
  }
  Serial.print("] ");
}

void setup() {
  // Inicialización serial a 115200 baudios
  Serial.begin(115200);
  delay(1000);

  pinMode(PIN_TRIG, OUTPUT);
  pinMode(PIN_ECHO, INPUT);
  digitalWrite(PIN_TRIG, LOW);

  for (int i = 0; i < FILTER_SIZE; i++) {
    g_samples[i] = 100.0f;
  }

  Serial.println("\n==========================================");
  Serial.println("  ESP32-S + HC-SR04 SENSOR DE PROXIMIDAD  ");
  Serial.println("==========================================");
  Serial.println("Conexiones:");
  Serial.println("  TRIG -> GPIO 5");
  Serial.println("  ECHO -> GPIO 18 (con divisor 5V -> 3.3V)");
  Serial.println("  VCC  -> VIN (5V)");
  Serial.println("  GND  -> GND");
  Serial.println("------------------------------------------");
  Serial.println("Iniciando lecturas en tiempo real...\n");
  delay(500);
}

void loop() {
  static unsigned long lastTick = 0;
  unsigned long now = millis();

  if (now - lastTick >= SAMPLE_INTERVAL_MS) {
    lastTick = now;

    float distanceCm = getFilteredDistance();

    if (distanceCm >= 0) {
      float distanceInches = distanceCm / 2.54f;

      // Imprime barra de proximidad
      printProximityBar(distanceCm);

      // Valores numéricos formateados
      char buf[64];
      snprintf(buf, sizeof(buf), "%5.1f cm  |  %4.1f in  |  ", distanceCm, distanceInches);
      Serial.print(buf);

      // Alertas de zona
      if (distanceCm < 10.0f) {
        Serial.println(">>> PELIGRO (MUY CERCA) <<<");
      } else if (distanceCm < 25.0f) {
        Serial.println(">>  PRECAUCION  <<");
      } else {
        Serial.println("OK  (SEGURO)");
      }
    } else {
      Serial.print("[                    ] ");
      Serial.println(" ---.- cm  |  --.- in  |  FUERA DE RANGO / SIN ECO");
    }
  }
}
