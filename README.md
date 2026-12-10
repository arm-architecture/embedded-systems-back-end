# Firmware del robot con orugas (`TrackedRobot`)

Firmware para una placa **Freenove ESP32-WROVER-CAM (FNK0060)**. Controla dos motores de oruga mediante un puente H **L298N**, ajusta un ventilador PWM de **5 V**, transmite video **MJPEG** desde la cámara **OV2640** y publica lecturas del sensor de gas **MQ-2** a través de una API HTTP diseñada para interactuar con la aplicación móvil Android **`master-esp32-app`**.

![Diagrama de arquitectura del firmware](architecture.svg)

---

## Archivos del proyecto (Backend ESP32)

| Archivo               | Responsabilidad                                                                                                        |
| --------------------- | ---------------------------------------------------------------------------------------------------------------------- |
| `.gitignore`        | Excluye la configuración local de VS Code (`.vscode/`).                                                             |
| `README.md`         | Documenta la arquitectura del firmware, hardware, API HTTP e integración con el frontend Android.                     |
| `architecture.svg`  | Diagrama de módulos, tareas FreeRTOS, hardware y flujos HTTP/PWM.                                                     |
| `TrackedRobot.ino`  | Punto de entrada: inicializa periféricos, conecta Wi-Fi y arranca tareas y servidores.                                |
| `config.h`          | Fuente central de credenciales Wi-Fi, GPIO, umbrales y ajustes PWM/cámara.                                            |
| `camera_server.h`   | Declara la inicialización de la cámara y el servidor de video.                                                       |
| `camera_server.cpp` | Inicializa la cámara, usa JPEG nativo o conversión JPEG por software (`RGB565`) y sirve MJPEG en el puerto `81`. |
| `fan_control.h`     | Declara la inicialización y el control PWM del ventilador.                                                            |
| `fan_control.cpp`   | Configura el PWM de `25 kHz` y aplica el ciclo activo solicitado (`0–255`).                                       |
| `gas_sensor.h`      | Define `GasReading` y la interfaz de lectura del MQ-2.                                                               |
| `gas_sensor.cpp`    | Lee el ADC de 12 bits, promedia 4 muestras y programa reportes periódicos cada 10 s.                                  |
| `motor_control.h`   | Declara las funciones de movimiento y parada de las orugas.                                                            |
| `motor_control.cpp` | Controla dirección y velocidad compartida del L298N.                                                                  |
| `web_api.h`         | Declara el servidor HTTP y la publicación de la lectura de gas.                                                       |
| `web_api.cpp`       | Implementa los endpoints HTTP `/`, `/status`, `/cmd`, `/fan` y `/gas` (además de preflight `OPTIONS`).    |

No se incluyen archivos de configuración de compilación de Arduino CLI o PlatformIO. La carpeta `.vscode/` es local y está excluida del repositorio.

---

## Configuración de hardware

`config.h` es la fuente central de configuración. `TrackedRobot.ino` usa `WIFI_SSID` y `WIFI_PASS` definidos allí. Mantén esos valores privados y no publiques credenciales reales.

| Periférico            | GPIO                                                                                                | Configuración                                                                                                                                      |
| ---------------------- | --------------------------------------------------------------------------------------------------- | --------------------------------------------------------------------------------------------------------------------------------------------------- |
| Cámara OV2640         | `XCLK 21`; `SCCB 26/27`; datos `4, 5, 18, 19, 34, 35, 36, 39`; sincronización `22, 23, 25` | Pines reservados para la cámara; no reutilizarlos.                                                                                                 |
| Motores, dirección A  | `IN1 14`, `IN2 13`                                                                              | L298N, movimiento bidireccional.                                                                                                                    |
| Motores, dirección B  | `IN3 12`, `IN4 15`                                                                              | L298N, movimiento bidireccional.                                                                                                                    |
| Motores, velocidad     | `ENA` y `ENB` comparten `GPIO 33`                                                             | PWM común a `1 kHz`; retira los jumpers `ENA`/`ENB` y conecta ambas entradas a `GPIO 33` para regular velocidad (`DEFAULT_SPEED = 200`). |
| Ventilador Foxconn 5 V | PWM `GPIO 2`                                                                                      | PWM no invertido, `25 kHz`, resolución de 8 bits (`FAN_DEFAULT_DUTY = 255`).                                                                   |
| Sensor MQ-2            | `GPIO 32` (`ADC1`)                                                                              | Salida analógica con divisor externo `10 kΩ / 10 kΩ`; umbral de alerta `GAS_ALERT_THRESHOLD_V = 1.25f`.                                      |

Alimenta el ventilador desde el convertidor externo de 5 V y comparte tierra con el ESP32. No alimentes el ventilador desde un GPIO. El cable de tacómetro no se usa: el firmware no calcula ni publica RPM.

### Pines de arranque y recursos reservados

- `GPIO 12` es `MTDI`: asegúrate de que permanezca bajo durante el reset mediante un pull-down externo. El firmware también lo configura en `LOW` al inicializar los motores, pero el código no puede establecer el nivel antes del arranque del ESP32.
- `GPIO 2` y `GPIO 15` también son pines de configuración de arranque. Verifica que el ventilador y el puente H no fuercen niveles incompatibles durante el reset.
- `GPIO 4, 5, 18, 19, 21–27` y `34–39` pertenecen a la cámara; `GPIO 6–11` a la flash y `GPIO 16–17` a la PSRAM. `GPIO 0, 1` y `3` se reservan para arranque y puerto serial.

### PWM LEDC

La cámara usa `LEDC Timer 0 / Channel 0` para generar `XCLK` a `10 MHz`. El motor usa el canal `2` a `1 kHz` (`Timer 1` en Arduino-ESP32 Core 3.x), y el ventilador usa el canal `4` a `25 kHz` (`Timer 2`). Así, cada frecuencia utiliza un timer independiente. Los PWM del motor y el ventilador tienen resolución de 8 bits y se configuran después de inicializar la cámara.

---

## API HTTP

El servidor de control escucha en el puerto `80` y el servidor de video en el puerto `81`. Usa la dirección IP que imprime el monitor serial al conectarse a Wi-Fi.

Los endpoints REST permiten solicitudes CORS desde cualquier origen, atienden preflight `OPTIONS` para solicitudes `GET` con encabezados `Accept` o `Content-Type` y cierran cada conexión limpiamente (`Connection: close`) para evitar el agotamiento de sockets LwIP. El servidor usa HTTP sin cifrar; una página web servida por HTTPS puede bloquear estas solicitudes como contenido mixto, mientras que la app Android habilita `usesCleartextTraffic="true"` para la red local.

El firmware asume que el canal A controla la oruga izquierda y el canal B la derecha. Invierte por defecto la polaridad eléctrica del canal B (`MOTOR_B_REVERSED = true`) para compensar el montaje enfrentado y hacer que `F` impulse ambas orugas hacia delante; `B` las impulsa hacia atrás. `L` mueve la oruga izquierda hacia atrás y la derecha hacia delante; `R` hace lo contrario. Si el canal A es el que está invertido en tu montaje, cambia `MOTOR_A_REVERSED` a `true` y `MOTOR_B_REVERSED` a `false` en `config.h`.

| Solicitud                                     | Respuesta / Contenido                                                                                                                                  | Propósito                                                    |
| --------------------------------------------- | ------------------------------------------------------------------------------------------------------------------------------------------------------ | ------------------------------------------------------------- |
| `GET http://<robot-ip>/cmd?dir=F&speed=200` | `{"status":"ok","dir":"F","speed":200}`                                                                                                              | Avanzar.                                                      |
| `GET http://<robot-ip>/cmd?dir=B&speed=200` | `{"status":"ok","dir":"B","speed":200}`                                                                                                              | Retroceder.                                                   |
| `GET http://<robot-ip>/cmd?dir=L&speed=200` | `{"status":"ok","dir":"L","speed":200}`                                                                                                              | Girar a la izquierda.                                         |
| `GET http://<robot-ip>/cmd?dir=R&speed=200` | `{"status":"ok","dir":"R","speed":200}`                                                                                                              | Girar a la derecha.                                           |
| `GET http://<robot-ip>/cmd?dir=S`           | `{"status":"ok","dir":"S","speed":200}`                                                                                                              | Detener ambos motores.                                        |
| `GET http://<robot-ip>/fan?speed=128`       | `{"status":"ok","requested_duty":128,"applied_duty":128}`                                                                                            | Aplicar ciclo PWM `128/255` al ventilador.                  |
| `GET http://<robot-ip>/fan`                 | `{"status":"ok","requested_duty":255,"applied_duty":255}`                                                                                            | Aplicar el ciclo predeterminado del ventilador (máximo).     |
| `GET http://<robot-ip>/fan?speed=0`         | `{"status":"ok","requested_duty":0,"applied_duty":0}`                                                                                                | Apagar el ventilador.                                         |
| `GET http://<robot-ip>/gas`                 | `{"raw":480,"pin_v":0.39,"sensor_v":0.78,"alert":false}`                                                                                             | Obtener la lectura más reciente del MQ-2 en JSON.            |
| `GET http://<robot-ip>/status`              | `{"status":"ok","wifi":"connected","ip":"192.168.1.100","api_url":"http://192.168.1.100/","stream_url":"http://192.168.1.100:81/stream","rssi":-55}` | Consultar el estado de red y obtener las URL del API y video. |
| `GET http://<robot-ip>:81/stream`           | Flujo JPEG `multipart/x-mixed-replace`                                                                                                               | Recibir video MJPEG de la cámara.                            |

### Reglas de los endpoints

- **`/cmd`**: Acepta `dir` con los códigos `F`, `B`, `L`, `R`, `S` o los nombres completos `forward`, `backward`, `left`, `right`, `stop` (insensible a mayúsculas/minúsculas). Acepta `speed` de `0` a `255` (si se omite `speed`, aplica `DEFAULT_SPEED = 200`). Si falta `dir`, detiene los motores (`S`); si `dir` no es válido o `speed` no es un entero dentro del rango, detiene los motores y devuelve `400 Bad Request`. Si el PWM de motor no está listo devuelve `503 Service Unavailable`.
- **`/fan`**: Acepta `speed` de `0` a `255` y aplica el valor solicitado sin cambios; `0` apaga el ventilador. Si la solicitud no tiene query string, aplica `255` (`FAN_DEFAULT_DUTY`); si hay query string, debe incluir un `speed` válido. Un valor inválido devuelve `400 Bad Request`; si el PWM no está listo devuelve `503 Service Unavailable`. No existe telemetría de RPM.
- **`/status`**: Devuelve el estado de Wi-Fi, la IP, `api_url` (base HTTP del robot), `stream_url` (MJPEG en el puerto `81`) y RSSI.
- **`/gas`**: Incluye `raw` (`0–4095`), `pin_v` (voltaje medido tras el divisor), `sensor_v` (estimación antes del divisor) y `alert` (`true` cuando `pin_v >= 1.25 V`). El firmware protege contra valores `NaN`/`Inf` para no romper el parser JSON del cliente.
- **`:81/stream`**: Transmite partes JPEG con CORS habilitado y `lru_purge_enable = true` (si la app Android se reconecta, descarta el socket anterior). No es una respuesta JSON ni implementa preflight `OPTIONS`.

---

## Integración con el Frontend Android (`master-esp32-app`)

La aplicación móvil Kotlin (`master-esp32-app`) interactúa directamente con este firmware mediante Retrofit/OkHttp/Gson y `WebView`:

| Acción en la app (`Esp32CameraControlActivity`)           | Capa / Componente Android                                                                      | Petición hacia el ESP32                                    | Procesamiento en el firmware                                                   |
| ------------------------------------------------------------ | ---------------------------------------------------------------------------------------------- | ----------------------------------------------------------- | ------------------------------------------------------------------------------ |
| Presionar flechas del D-Pad (`ACTION_DOWN`)                | `Esp32CameraViewModel.sendMotorCommand` → `Esp32CameraRepository.sendMotorCommand`        | `GET http://<ip>/cmd?dir=<F\|B\|L\|R>&speed=<0..255>`        | `cmdHandler()` en `web_api.cpp` → `motor_control.cpp`                   |
| Soltar flechas del D-Pad (`ACTION_UP` / `ACTION_CANCEL`) | `Esp32CameraControlActivity` → `sendMotorCommand("S")`                                    | `GET http://<ip>/cmd?dir=S`                               | `cmdHandler()` → `stopMotors()`                                           |
| Ajustar `SeekBar` o botón ON/OFF del ventilador           | `Esp32CameraViewModel.setFanDuty` / `toggleFan` → `Esp32CameraRepository.setFanSpeed`   | `GET http://<ip>/fan?speed=<0..255>`                      | `fanHandler()` en `web_api.cpp` → `setFanDuty()` en `fan_control.cpp` |
| Sondeo periódico cada 10 s o botón *Actualizar*          | `Esp32CameraViewModel.startGasSensorPolling` → `Esp32CameraRepository.fetchGasSensorData` | `GET http://<ip>/gas`                                     | `gasHandler()` devuelve la última lectura de `gasTelemetryTask`           |
| Botón *Iniciar video* / *Detener video*                 | `WebView` (`LOAD_NO_CACHE`) con `<img src="...">`                                        | `GET http://<ip>:<puerto>/stream` (predeterminado `81`) | `streamHandler()` en `camera_server.cpp` (Core 1)                          |

### Gestión de sockets entre Android y ESP32

- En Android, `Esp32NetworkClient` limita `OkHttp` a `maxRequests = 2` y `maxRequestsPerHost = 2`, desactiva el pool de conexiones persistentes en puerto `80` (`ConnectionPool(0, 1, ms)`) y envía `Connection: close`.
- En el ESP32, `web_api.cpp` responde también con `Connection: close` y limita `max_open_sockets = 5` con `lru_purge_enable = true`, evitando bloqueos entre comandos de motor/ventilador, el sondeo de gas y el stream MJPEG simultáneo del puerto `81`.
- Para cálculos de porcentaje en `GasSensorResponse.calculatePercentage()`, el frontend utiliza exclusivamente la escala de 12 bits del ADC del ESP32 (`raw / 4095.0 * 100`) y activa la alerta visual cuando `alert == true`.

---

## Inicio y tareas (FreeRTOS)

1. `setup()` configura primero la cámara y su `XCLK`; después inicializa motores y ventilador en sus timers independientes.
2. Se conecta a Wi-Fi usando los valores centralizados en `config.h` (`WiFi.setSleep(false)` para mínima latencia).
3. Inicializa el MQ-2 y publica una lectura inicial en `/gas`.
4. `gasTelemetryTask` corre en **Core 0** (prioridad `2`), revisa cada `50 ms` la bandera del temporizador por hardware y toma una lectura cada `10` segundos. La interrupción (`onGasTimerISR`) únicamente activa la bandera.
5. El servidor de video corre en **Core 1** (puerto `81`, prioridad `5`). La API HTTP corre en **Core 0** (puerto `80`, prioridad `6`). `loop()` espera inactivo con `vTaskDelay()`.

Si se pierde la conexión Wi-Fi después de haber estado conectado, `loop()` detiene inmediatamente los motores y intenta reconectarse cada `15` segundos. Una vez restablecida la red, vuelve a imprimir en el monitor serial la IP y las URL del API y del flujo de video.

---

## Compilación

Usa una placa `ESP32 Wrover Module` compatible y habilita PSRAM en `Tools > PSRAM > Enabled` en Arduino IDE. En proyectos PlatformIO, configura PSRAM para la placa y añade `-DBOARD_HAS_PSRAM` si el entorno lo requiere. La cámara usa resolución `QVGA` y un solo framebuffer, ubicado en PSRAM si está disponible o en DRAM en caso contrario, con `XCLK` a `10 MHz`.

La inicialización intenta primero el formato JPEG nativo. Si el controlador indica que el sensor no admite ese formato (`ESP_ERR_NOT_SUPPORTED`), reintenta en `RGB565`; durante la transmisión, cada frame se convierte a JPEG por software con calidad `80`. Si la cámara no se inicializa correctamente, el firmware informa el error y continúa sin iniciar el servidor de video; la API de control en el puerto `80` puede seguir funcionando.

El PWM de motores y ventilador usa `ledcAttachChannel` de **ESP32 Arduino Core 3.x**, que asigna los canales `2` y `4` a los timers `1` y `2`, respectivamente. La cámara usa los campos `pin_sccb_sda` y `pin_sccb_scl` disponibles en Core 3.x (en Core 2.x se llamaban `pin_sscb_sda` y `pin_sscb_scl`).
