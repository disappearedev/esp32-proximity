# Sistema de Proximidad ESP32-S + Sensor HC-SR04 + App Móvil Android

Sistema completo de telemetría de proximidad en tiempo real. Incluye firmware para **ESP32-S**, código fuente de la **App en Flutter**, pipeline de **GitHub Actions** para compilar el archivo `.apk` automáticamente en la nube, y panel web de respaldo.

---

## 1. Conexión de Hardware (Pinout)

> **Cuidado de Voltaje (3.3V vs 5V):**  
> El sensor HC-SR04 requiere **5V** en VCC para funcionar con precisión.  
> Sin embargo, su pin **ECHO** devuelve pulsos a **5V**, mientras que el ESP32 solo soporta **3.3V** en sus GPIOs. Se debe colocar un divisor resistivo simple (1kΩ y 2kΩ) entre ECHO y el pin del ESP32 para proteger el microcontrolador.

```
       ESP32-S                         HC-SR04
+---------------------+          +-----------------+
| VIN (o 5V)          | -------- | VCC             |
| GND                 | -------- | GND             |
| GPIO 5              | -------- | TRIG            |
|                     |          |                 |
| GPIO 18 <-----------+--[ 1k ]--| ECHO            |
|                     |   resistor
| GND <-------[ 2k ]--+
+---------------------+
```

### Tabla de Conexiones
| Pin ESP32-S | Pin HC-SR04 | Detalle |
|---|---|---|
| **VIN (5V)** | VCC | Alimentación 5V del bus USB |
| **GND** | GND | Tierra común |
| **GPIO 5** | TRIG | Disparo ultrasónico (Salida 3.3V -> Entrada HC-SR04) |
| **GPIO 18** | ECHO | Recepción de eco a través de divisor (5V -> 3.3V) |

---

## 2. Cargar el Código en el ESP32-S

1. Abre el archivo [`arduino/esp32_proximity_sensor/esp32_proximity_sensor.ino`](file:///d:/arduino/arduino/esp32_proximity_sensor/esp32_proximity_sensor.ino) en **Arduino IDE**.
2. Ve a **Herramientas > Placa > ESP32 Arduino** y selecciona tu modelo (ej. *ESP32 Dev Module* o *NodeMCU-32S*).
3. Selecciona el **Puerto COM** correspondiente.
4. Presiona **Subir** (Upload).
5. Abre el **Monitor Serie** a `115200 baudios`. Verás el arranque del sensor y la creación de la red Wi-Fi:
   - **SSID:** `ESP32-Proximidad`
   - **Contraseña:** `12345678`
   - **IP:** `192.168.4.1`

*(Opcional: Si quieres probarlo antes de instalar la app, conecta tu PC o celular al Wi-Fi `ESP32-Proximidad` y entra con Chrome a `http://192.168.4.1`. Verás un radar en vivo).*

---

## 3. Subir a GitHub y Generar el APK Automáticamente

No necesitas tener Android Studio ni Flutter instalados en tu computadora. GitHub Actions compila el instalador `.apk` en sus servidores en ~2 minutos.

### Pasos en la terminal:

1. Crea un nuevo repositorio en tu cuenta de [GitHub](https://github.com/new) (por ejemplo llamado `esp32-proximity`).
2. Abre la terminal (PowerShell o Git Bash) en esta carpeta (`d:\arduino`) y ejecuta:

```bash
# 1. Iniciar git y preparar los archivos
git init
git add .
git commit -m "ESP32 Proximity: Firmware y App Flutter con CI/CD"

# 2. Configurar la rama principal
git branch -M main

# 3. Vincular con tu repositorio de GitHub (reemplaza TU_USUARIO y TU_REPO)
git remote add origin https://github.com/disappearedev/esp32-proximity.git

# 4. Subir los archivos
git push -u origin main
```

---

## 4. Cómo Descargar el APK a tu Celular

1. Una vez hecho el `git push`, ve a tu repositorio en GitHub desde tu computadora o directamente desde el navegador de tu celular.
2. Haz clic en la pestaña **"Actions"** (arriba del repositorio).
3. Verás un flujo ejecutándose con el nombre **"Compilar APK Android"**.
4. Espera a que termine (icono verde ✔, tarda unos 2 minutos).
5. Haz clic sobre esa ejecución y baja hasta la sección **Artifacts** (Artefactos).
6. Descarga el archivo **`Sensor-Proximidad-ESP32-APK`**.
7. Descomprímelo en tu celular, toca el archivo `app-release.apk` e instálalo (si Android te lo pide, autoriza la instalación de aplicaciones de origen desconocido).

---

## 5. Uso de la Aplicación en el Celular

1. Enciende tu ESP32 con el sensor conectado.
2. En tu celular, entra a Ajustes Wi-Fi y conéctate a la red:
   - **Red:** `ESP32-Proximidad`
   - **Clave:** `12345678`
   *(Si Android muestra el aviso "Esta red no tiene acceso a internet, ¿mantener conexión?", selecciona **Sí**).*
3. Abre la app **ESP32 Proximity**.
4. La app detectará automáticamente el sensor en `192.168.4.1`:
   - Muestra la distancia en tiempo real en centímetros o pulgadas.
   - Radar y barra dinámica por colores: **Verde** (> 28 cm), **Amarillo** (12 a 28 cm), **Rojo** (< 12 cm).
   - Historial de muestras con gráfica de onda continua.
   - Alarma con vibración háptica ajustable con el deslizador inferior.
