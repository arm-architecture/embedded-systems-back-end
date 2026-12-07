/**
 * @file TrackedRobot.ino
 * @brief Firmware entry point; initializes the robot and starts its services.
 */

#include "camera_server.h"
#include "config.h"
#include "gas_sensor.h"
#include "motor_control.h"
#include "web_api.h"
#include <WiFi.h>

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

  initMotors();

  if (!initCamera())
  {
    Serial.println("ERROR: Camera init failed! Check Tools > PSRAM: Enabled.");
  }

  // Disable Wi-Fi power-saving sleep so video
  // frames and motor commands have minimal latency
  WiFi.mode(WIFI_STA);
  WiFi.setSleep(false);
  WiFi.begin(WIFI_SSID, WIFI_PASS);

  Serial.print("Connecting to Wi-Fi");
  while (WiFi.status() != WL_CONNECTED)
  {
    delay(300);
    Serial.print(".");
  }
  Serial.printf("\nConnected! Robot IP: %s\n",
                WiFi.localIP().toString().c_str());
  Serial.printf("Video Stream URL: http://%s:81/stream\n",
                WiFi.localIP().toString().c_str());
  Serial.printf("API Base URL:     http://%s/\n",
                WiFi.localIP().toString().c_str());

  initGasSensor();
  updateLatestGasData(readGasSensor());

  xTaskCreatePinnedToCore(gasTelemetryTask, "GasTelemetryTask", 4096, NULL, 2,
                          NULL, 0);

  startCameraStreamServer(); // Port 81 (Core 1)
  startWebApiServer();       // Port 80 (Core 0)
}

/**
 * @brief Keeps the Arduino loop idle
   while background services run.
 */
void loop()
{
  // Keep loop idle so Core 1 stays
  // dedicated to the MJPEG stream server
  vTaskDelay(pdMS_TO_TICKS(1000));
}