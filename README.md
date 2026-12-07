# Firmware del robot con orugas

Este proyecto controla un robot con orugas basado en una placa
ESP32-WROVER-CAM. El firmware maneja dos motores, transmite imágenes de la
cámara y reporta lecturas de un sensor de gas MQ-2. Una pequeña API HTTP permite
enviar comandos a los motores y consultar la lectura más reciente del sensor.

![Diagrama de arquitectura del firmware](architecture.svg)

## Orden recomendado para conocer el proyecto

Lee los archivos en este orden para comprender el diseño, desde los ajustes
compartidos hasta el firmware en ejecución:

1. **`config.h` — ajustes compartidos**
   Contiene la configuración de Wi-Fi, los pines del sensor y los motores, los
   ajustes de PWM, el umbral de alerta de gas y la asignación de pines de la
   cámara. Configura los valores de Wi-Fi para tu red y mantén privadas las
   credenciales locales.
2. **Módulo del sensor**
   - `gas_sensor.h` define `GasReading` y las funciones del sensor que usan los
     demás módulos.
   - `gas_sensor.cpp` configura el ADC y el temporizador, toma muestras del
     MQ-2 y calcula el voltaje y el estado de alerta.
3. **Módulo de motores**
   - `motor_control.h` enumera las funciones de control de los motores.
   - `motor_control.cpp` configura los pines de dirección del L298N y los ciclos
     de trabajo PWM.
4. **Módulo de cámara**
   - `camera_server.h` declara las funciones de inicialización de la cámara y
     de inicio de la transmisión.
   - `camera_server.cpp` inicializa la OV2640 y transmite video MJPEG.
5. **Módulo de la API web**
   - `web_api.h` declara las funciones para iniciar la API y actualizar los
     datos del sensor.
   - `web_api.cpp` procesa los comandos HTTP para los motores y las consultas
     de lecturas de gas.
6. **`TrackedRobot.ino` — punto de entrada del firmware**
   Conecta los módulos durante el inicio, crea la tarea de telemetría en
   segundo plano y mantiene inactivo el bucle principal del firmware.
7. **`.vscode/c_cpp_properties.json` — autocompletado de código**
   Configura la ruta de inclusión de C/C++ IntelliSense y los detalles del
   compilador.
8. **`.vscode/settings.json` — preferencias de C/C++ Runner**
   Configura el compilador, las advertencias y el comportamiento de búsqueda
   de Runner.
9. **`.vscode/launch.json` — perfil de depuración**
   Describe una sesión local de depuración con GDB. La ruta del programa
   configurada corresponde a un ejecutable de escritorio generado; no compila
   ni carga el firmware en el ESP32.

Los archivos de `.vscode` sirven como apoyo para el editor; no constituyen el
sistema de compilación del firmware Arduino.

## Inicio y flujo de datos

1. `setup()` inicia la salida serial, inicializa los motores y configura la
   cámara.
2. El ESP32 se conecta a la red Wi-Fi configurada en `config.h`.
3. Se inician el ADC del sensor de gas y el temporizador periódico. Se guarda
   una lectura inicial para que la API tenga datos desde el arranque.
4. Una tarea de FreeRTOS en el Core 0 revisa la bandera del temporizador, lee el
   sensor y actualiza la lectura más reciente de la API. La interrupción del
   temporizador solo activa una bandera; no realiza tareas del sensor ni de la
   red.
5. El servidor de transmisión de la cámara se inicia en el puerto 81 y la API
   web en el puerto 80. Después, `loop()` espera mientras esos servicios
   funcionan.

La lectura de gas promedia cuatro muestras del ADC. `dividedVoltage` es el
voltaje en el pin del ESP32 después del divisor de 10 kOhm / 10 kOhm.
`estimatedSensorVoltage` aproxima la salida del sensor antes del divisor.
`alert` se activa cuando se alcanza el umbral configurado para el voltaje
dividido.

## Endpoints HTTP

Usa la dirección IP del robot que aparece en el monitor serial.

| Solicitud                                 | Propósito                                       |
| ----------------------------------------- | ------------------------------------------------ |
| `http://<robot-ip>:81/stream`           | Transmisión de cámara MJPEG                    |
| `http://<robot-ip>/cmd?dir=F&speed=200` | Avanzar                                          |
| `http://<robot-ip>/cmd?dir=B&speed=200` | Retroceder                                       |
| `http://<robot-ip>/cmd?dir=L&speed=200` | Girar a la izquierda                             |
| `http://<robot-ip>/cmd?dir=R&speed=200` | Girar a la derecha                               |
| `http://<robot-ip>/cmd?dir=S`           | Detenerse                                        |
| `http://<robot-ip>/gas`                 | Leer la última medición de gas en formato JSON |

Los valores de dirección del motor son `F`, `B`, `L`, `R` y `S`. La velocidad
es un ciclo de trabajo PWM de 0 a 255. Si la dirección falta o no es válida, los
motores se detienen. La respuesta de gas incluye `raw`, `pin_v`, `sensor_v` y
`alert`.

## Placa y compilación

- Selecciona una placa compatible con ESP32-WROVER-CAM y habilita PSRAM en el IDE de Arduino.
- La asignación de pines de la cámara corresponde a la Freenove
  ESP32-WROVER-CAM con una cámara OV2640.
- El PWM de los motores utiliza la API LEDC de ESP32 Arduino Core 3.x.
- El repositorio no incluye una configuración de compilación para Arduino CLI,
  PlatformIO u otra herramienta de firmware. La configuración de `.vscode` por
  sí sola no compila ni carga el sketch.

## FreeRTOS: conceptos principales y uso en este proyecto

FreeRTOS es un sistema operativo en tiempo real que permite ejecutar varias
tareas de forma concurrente en el microcontrolador. Sus conceptos principales
son:

- **Tareas:** cada tarea ejecuta una parte del programa y tiene su propia pila.
- **Planificación y prioridades:** el planificador asigna tiempo de CPU a las
  tareas; las de mayor prioridad pueden atender antes el trabajo listo para
  ejecutarse.
- **Núcleos:** en el ESP32 de doble núcleo, una tarea puede asignarse a un núcleo
  específico para separar cargas de trabajo.
- **Esperas que ceden la CPU:** funciones como `vTaskDelay()` suspenden una
  tarea temporalmente y permiten que otras tareas se ejecuten.
- **Sincronización:** secciones críticas protegen datos compartidos cuando
  varias tareas podrían leerlos o modificarlos.
- **Interrupciones:** una rutina de interrupción debe ser breve; el trabajo más
  largo se deja para una tarea normal.

En este firmware, estos mecanismos se aplican así:

- `setup()` crea `gasTelemetryTask` con `xTaskCreatePinnedToCore()`: usa una
  pila de 4096 bytes, prioridad 2 y queda fijada al Core 0.
- La tarea de telemetría revisa cada 50 ms si el temporizador del sensor marcó
  que hay una lectura pendiente. Cuando corresponde, toma la lectura y la
  publica para la API.
- El temporizador de hardware genera una interrupción cada 10 segundos. Su
  rutina solo activa `gasFlag`; la lectura del ADC y el procesamiento se
  realizan después desde `gasTelemetryTask`, no dentro de la interrupción.
- El servidor de video configura su tarea en el Core 1 con prioridad 5. El
  servidor de la API configura la suya en el Core 0 con prioridad 6. Así, la
  transmisión de video y las solicitudes HTTP pueden progresar mientras la
  telemetría se procesa.
- La API protege `latestReading` con una sección crítica (`portENTER_CRITICAL`
  y `portEXIT_CRITICAL`) al guardar o copiar una lectura compartida.
- `loop()` y `gasTelemetryTask` usan `vTaskDelay()` para ceder tiempo de CPU en
  vez de permanecer ocupando el procesador mientras esperan.
