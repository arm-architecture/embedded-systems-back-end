/**
 * @file TrackedRobot.ino
 * @brief Firmware entry point; initializes the robot and starts its services.
 */

#include "camera_server.h"
#include "config.h"
#include "fan_control.h"
#include "gas_sensor.h"
#include "motor_control.h"
#include "web_api.h"
#include <WiFi.h>
#include <string.h>

static bool cameraReady = false;
static bool wifiWasConnected = false;

static void printNetworkEndpoints()
{
  IPAddress ip = WiFi.localIP();
  Serial.printf("\nConnected! Robot IP: %u.%u.%u.%u\n", ip[0], ip[1], ip[2],
                ip[3]);
  if (cameraReady)
  {
    Serial.printf("Video Stream URL: http://%u.%u.%u.%u:81/stream\n", ip[0],
                  ip[1], ip[2], ip[3]);
  }
  Serial.printf("API Base URL:     http://%u.%u.%u.%u/\n", ip[0], ip[1],
                ip[2], ip[3]);
}

static bool hasValidWifiConfig()
{
  return WIFI_SSID[0] != '\0' && strcmp(WIFI_SSID, "YOUR_WIFI_SSID") != 0;
}

/**
 * @brief Checks the gas-report timer
   and publishes new measurements.
 *
 * Runs on Core 0 so sensor work does
   not block the camera stream on Core 1.
 */
void gasTelemetryTask(void *pvParameters)
{
  for (;;)
  {
    if (isGasReportDue())
    {
      clearGasReportFlag();
      GasReading current = readGasSensor();
      updateLatestGasData(current);

      Serial.printf(
          "[10s Telemetry] ADC: %d | Pin: %.2fV | MQ-2: %.2fV | Alert: %s\n",
          current.rawAdc, current.dividedVoltage,
          current.estimatedSensorVoltage, current.alert ? "YES" : "NO");
    }
    vTaskDelay(pdMS_TO_TICKS(50));
  }
}

/**
 * @brief Initializes hardware, connects
   Wi-Fi, and starts robot services.
 */
void setup()
{
  Serial.begin(115200);
  delay(1000);

  // Configure camera XCLK before attaching the separate motor and fan PWM channels.
  cameraReady = initCamera();
  if (!cameraReady)
  {
    Serial.println(
        "ERROR: Camera initialization failed; video streaming is unavailable.");
  }

  if (!initMotors())
  {
    Serial.println("ERROR: Motor PWM initialization failed.");
  }
  if (!initFanControl())
  {
    Serial.println("ERROR: Fan PWM initialization failed.");
  }

  // Disable Wi-Fi power-saving sleep so video
  // frames and motor commands have minimal latency
  WiFi.mode(WIFI_STA);
  WiFi.setSleep(false);
  WiFi.setAutoReconnect(true);

  if (!hasValidWifiConfig())
  {
    Serial.println("ERROR: Set WIFI_SSID and WIFI_PASS in config.h before connecting.");
  }
  else
  {
    WiFi.begin(WIFI_SSID, WIFI_PASS);

    Serial.print("Connecting to Wi-Fi");
    uint32_t wifiStart = millis();
    while (WiFi.status() != WL_CONNECTED && millis() - wifiStart < 30000)
    {
      delay(300);
      Serial.print(".");
    }

    if (WiFi.status() == WL_CONNECTED)
    {
      wifiWasConnected = true;
      printNetworkEndpoints();
    }
    else
    {
      Serial.println("\nWi-Fi connection timed out; will retry in the loop.");
    }
  }

  initGasSensor();
  updateLatestGasData(readGasSensor());

  xTaskCreatePinnedToCore(gasTelemetryTask, "GasTelemetryTask", 4096, NULL, 2,
                          NULL, 0);

  if (cameraReady)
  {
    startCameraStreamServer(); // Port 81 (Core 1)
  }
  startWebApiServer(); // Port 80 (Core 0)
}

/**
 * @brief Keeps the Arduino loop idle
   while monitoring Wi-Fi connectivity.
 */
void loop()
{
  static uint32_t lastReconnectAttempt = 0;

  if (hasValidWifiConfig())
  {
    const wl_status_t status = WiFi.status();
    if (status == WL_CONNECTED)
    {
      if (!wifiWasConnected)
      {
        wifiWasConnected = true;
        printNetworkEndpoints();
      }
    }
    else
    {
      if (wifiWasConnected)
      {
        wifiWasConnected = false;
        // Safety failsafe: stop tracks immediately when Wi-Fi link drops
        stopMotors();
        Serial.println("Wi-Fi disconnected; motors stopped.");
      }

      if (millis() - lastReconnectAttempt >= 15000)
      {
        lastReconnectAttempt = millis();
        Serial.println("Attempting Wi-Fi reconnect...");
        WiFi.reconnect();
      }
    }
  }

  vTaskDelay(pdMS_TO_TICKS(1000));
}
