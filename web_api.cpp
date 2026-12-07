/**
 * @file web_api.cpp
 * @brief Implements the HTTP endpoints for motor commands and gas readings.
 *
 * GET /cmd controls the motors; GET /gas returns the most recently saved
 * sensor measurement.
 */

#include "web_api.h"
#include "config.h"
#include "esp_http_server.h"
#include "motor_control.h"
#include <math.h>

static httpd_handle_t apiHttpd = NULL;
static GasReading latestReading = {0, 0.0f, 0.0f, false};
static portMUX_TYPE dataMux = portMUX_INITIALIZER_UNLOCKED;

void updateLatestGasData(const GasReading &reading)
{
  portENTER_CRITICAL(&dataMux);
  latestReading = reading;
  portEXIT_CRITICAL(&dataMux);
}

static void setCommonHeaders(httpd_req_t *req)
{
  httpd_resp_set_type(req, "application/json");
  httpd_resp_set_hdr(req, "Access-Control-Allow-Origin", "*");
  httpd_resp_set_hdr(req, "Cache-Control",
    "no-store, no-cache, must-revalidate"
  );
  // Close each REST socket cleanly so Retrofit 
  // never exhausts ESP32's socket pool
  httpd_resp_set_hdr(req, "Connection", "close");
}

static esp_err_t cmdHandler(httpd_req_t *req)
{
  char query[64] = {0};
  char dirParam[8] = "S";
  char speedParam[8];
  snprintf(speedParam, sizeof(speedParam), "%d", DEFAULT_SPEED);

  if (httpd_req_get_url_query_str(req, query, sizeof(query)) == ESP_OK)
  {
    httpd_query_key_value(query, "dir", dirParam, sizeof(dirParam));
    if (httpd_query_key_value(query, "speed", speedParam, sizeof(speedParam)) !=
        ESP_OK)
    {
      snprintf(speedParam, sizeof(speedParam), "%d", DEFAULT_SPEED);
    }
  }

  uint8_t speed = (uint8_t)constrain(atoi(speedParam), 0, 255);
  char cmd = dirParam[0];

  switch (cmd)
  {
  case 'F':
    moveForward(speed);
    break;
  case 'B':
    moveBackward(speed);
    break;
  case 'L':
    turnLeft(speed);
    break;
  case 'R':
    turnRight(speed);
    break;
  default:
    cmd = 'S';
    stopMotors();
    break;
  }

  setCommonHeaders(req);
  char resp[80];
  snprintf(resp, sizeof(resp),
           "{\"status\":\"ok\",\"dir\":\"%c\",\"speed\":%u}", cmd,
           static_cast<unsigned>(speed));
  return httpd_resp_send(req, resp, strlen(resp));
}

static esp_err_t gasHandler(httpd_req_t *req)
{
  GasReading snapshot;
  portENTER_CRITICAL(&dataMux);
  snapshot = latestReading;
  portEXIT_CRITICAL(&dataMux);

  // Guard against NaN/Inf so Retrofit Gson/Moshi never throws
  // MalformedJsonException
  float pinV =
      isfinite(snapshot.dividedVoltage) ? snapshot.dividedVoltage : 0.0f;
  float sensorV = isfinite(snapshot.estimatedSensorVoltage)
                      ? snapshot.estimatedSensorVoltage
                      : 0.0f;
  int raw = constrain(snapshot.rawAdc, 0, 4095);

  setCommonHeaders(req);
  char json[160];
  snprintf(json, sizeof(json),
           "{\"raw\":%d,\"pin_v\":%.2f,\"sensor_v\":%.2f,\"alert\":%s}", raw,
           pinV, sensorV, snapshot.alert ? "true" : "false");

  return httpd_resp_send(req, json, strlen(json));
}

void startWebApiServer()
{
  httpd_config_t apiConfig = HTTPD_DEFAULT_CONFIG();
  apiConfig.server_port = 80;
  apiConfig.ctrl_port = 32768;
  apiConfig.core_id = 0; // Run on Core 0 alongside Wi-Fi
  apiConfig.task_priority =
      6; // High priority so motor stop commands execute immediately
  apiConfig.max_open_sockets = 5;
  apiConfig.lru_purge_enable = true;

  if (httpd_start(&apiHttpd, &apiConfig) == ESP_OK)
  {
    httpd_uri_t cmdUri = {};
    cmdUri.uri = "/cmd";
    cmdUri.method = HTTP_GET;
    cmdUri.handler = cmdHandler;
    cmdUri.user_ctx = NULL;

    httpd_uri_t gasUri = {};
    gasUri.uri = "/gas";
    gasUri.method = HTTP_GET;
    gasUri.handler = gasHandler;
    gasUri.user_ctx = NULL;
    httpd_register_uri_handler(apiHttpd, &cmdUri);
    httpd_register_uri_handler(apiHttpd, &gasUri);
  }
}