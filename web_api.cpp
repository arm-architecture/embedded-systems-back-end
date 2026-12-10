/**
 * @file web_api.cpp
 * @brief Implements HTTP endpoints for motor commands, fan speed, and gas readings.
 *
 * GET /cmd controls the motors, GET /fan sets fan PWM duty, and GET /gas
 * returns the most recently saved sensor measurement.
 */

#include "web_api.h"
#include "config.h"
#include "esp_http_server.h"
#include "fan_control.h"
#include "motor_control.h"
#include <WiFi.h>
#include <ctype.h>
#include <errno.h>
#include <math.h>
#include <string.h>
#include <stdlib.h>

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
  httpd_resp_set_hdr(req, "Access-Control-Allow-Methods", "GET, OPTIONS");
  httpd_resp_set_hdr(req, "Access-Control-Allow-Headers",
                     "Accept, Content-Type");
  httpd_resp_set_hdr(req, "Cache-Control",
    "no-store, no-cache, must-revalidate"
  );
  // Close each REST socket cleanly so Retrofit 
  // never exhausts ESP32's socket pool
  httpd_resp_set_hdr(req, "Connection", "close");
}

static esp_err_t optionsHandler(httpd_req_t *req)
{
  setCommonHeaders(req);
  httpd_resp_set_status(req, "204 No Content");
  return httpd_resp_send(req, NULL, 0);
}

static esp_err_t sendApiError(httpd_req_t *req, const char *status,
                              const char *message)
{
  setCommonHeaders(req);
  httpd_resp_set_status(req, status);
  return httpd_resp_send(req, message, strlen(message));
}

static bool parseDuty(const char *value, long &duty)
{
  if (value[0] == '\0')
  {
    return false;
  }
  for (const char *digit = value; *digit != '\0'; ++digit)
  {
    if (*digit < '0' || *digit > '9')
    {
      return false;
    }
  }

  char *end = NULL;
  errno = 0;
  duty = strtol(value, &end, 10);
  return errno != ERANGE && end != value && *end == '\0' &&
         duty >= 0 && duty <= 255;
}

static esp_err_t cmdHandler(httpd_req_t *req)
{
  if (!motorsReady())
  {
    stopMotors();
    return sendApiError(req, "503 Service Unavailable",
                        "{\"status\":\"error\",\"message\":\"El PWM de los motores no está disponible\"}");
  }

  char query[128] = {0};
  char dirParam[16] = "S";
  char speedParam[8] = {0};
  snprintf(speedParam, sizeof(speedParam), "%d", DEFAULT_SPEED);

  esp_err_t queryResult =
      httpd_req_get_url_query_str(req, query, sizeof(query));
  if (queryResult == ESP_OK)
  {
    esp_err_t dirResult =
        httpd_query_key_value(query, "dir", dirParam, sizeof(dirParam));
    if (dirResult != ESP_OK && dirResult != ESP_ERR_NOT_FOUND)
    {
      stopMotors();
      return sendApiError(req, "400 Bad Request",
                          "{\"status\":\"error\",\"message\":\"El parámetro dir es demasiado largo\"}");
    }

    esp_err_t speedResult =
        httpd_query_key_value(query, "speed", speedParam, sizeof(speedParam));
    if (speedResult != ESP_OK && speedResult != ESP_ERR_NOT_FOUND)
    {
      stopMotors();
      return sendApiError(req, "400 Bad Request",
                          "{\"status\":\"error\",\"message\":\"El parámetro speed es demasiado largo\"}");
    }
    if (speedResult == ESP_ERR_NOT_FOUND)
    {
      snprintf(speedParam, sizeof(speedParam), "%d", DEFAULT_SPEED);
    }
  }
  else if (queryResult != ESP_ERR_NOT_FOUND)
  {
    stopMotors();
    return sendApiError(req, "400 Bad Request",
                        "{\"status\":\"error\",\"message\":\"Consulta inválida\"}");
  }

  long parsedSpeed = 0;
  if (!parseDuty(speedParam, parsedSpeed))
  {
    stopMotors();
    return sendApiError(
        req, "400 Bad Request",
        "{\"status\":\"error\",\"message\":\"speed debe ser un entero entre 0 y 255\"}");
  }
  uint8_t speed = static_cast<uint8_t>(parsedSpeed);

  size_t dirLength = strnlen(dirParam, sizeof(dirParam));
  for (size_t i = 0; i < dirLength; ++i)
  {
    dirParam[i] =
        static_cast<char>(toupper(static_cast<unsigned char>(dirParam[i])));
  }
  dirParam[dirLength] = '\0';

  char cmd = 'S';
  if (strcmp(dirParam, "F") == 0 || strcmp(dirParam, "FORWARD") == 0)
  {
    cmd = 'F';
  }
  else if (strcmp(dirParam, "B") == 0 || strcmp(dirParam, "BACKWARD") == 0)
  {
    cmd = 'B';
  }
  else if (strcmp(dirParam, "L") == 0 || strcmp(dirParam, "LEFT") == 0)
  {
    cmd = 'L';
  }
  else if (strcmp(dirParam, "R") == 0 || strcmp(dirParam, "RIGHT") == 0)
  {
    cmd = 'R';
  }
  else if (strcmp(dirParam, "S") == 0 || strcmp(dirParam, "STOP") == 0)
  {
    cmd = 'S';
  }
  else
  {
    stopMotors();
    return sendApiError(
        req, "400 Bad Request",
        "{\"status\":\"error\",\"message\":\"dir debe ser F, B, L, R, S o el nombre completo de dirección\"}");
  }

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

static esp_err_t statusHandler(httpd_req_t *req)
{
  setCommonHeaders(req);
  const bool connected = WiFi.status() == WL_CONNECTED;
  char ip[16] = "0.0.0.0";
  if (connected)
  {
    IPAddress ipAddr = WiFi.localIP();
    snprintf(ip, sizeof(ip), "%u.%u.%u.%u", ipAddr[0], ipAddr[1], ipAddr[2],
             ipAddr[3]);
  }

  char json[256];
  snprintf(json, sizeof(json),
           "{\"status\":\"ok\",\"wifi\":\"%s\",\"ip\":\"%s\","
           "\"api_url\":\"http://%s/\","
           "\"stream_url\":\"http://%s:81/stream\",\"rssi\":%ld}",
           connected ? "connected" : "disconnected", ip, ip, ip,
           connected ? static_cast<long>(WiFi.RSSI()) : 0L);
  return httpd_resp_send(req, json, strlen(json));
}

static esp_err_t fanHandler(httpd_req_t *req)
{
  char query[128] = {0};
  char speedParam[12] = {0};
  long requestedDuty = FAN_DEFAULT_DUTY;
  esp_err_t queryResult =
      httpd_req_get_url_query_str(req, query, sizeof(query));

  if (queryResult == ESP_OK)
  {
    esp_err_t speedResult =
        httpd_query_key_value(query, "speed", speedParam, sizeof(speedParam));
    if (speedResult == ESP_ERR_NOT_FOUND)
    {
      return sendApiError(
          req, "400 Bad Request",
          "{\"status\":\"error\",\"message\":\"speed es obligatorio cuando se envían parámetros\"}");
    }
    if (speedResult != ESP_OK)
    {
      return sendApiError(req, "400 Bad Request",
                          "{\"status\":\"error\",\"message\":\"El parámetro speed es demasiado largo\"}");
    }
    if (!parseDuty(speedParam, requestedDuty))
    {
      return sendApiError(
          req, "400 Bad Request",
          "{\"status\":\"error\",\"message\":\"speed debe ser un entero entre 0 y 255\"}");
    }
  }
  else if (queryResult != ESP_ERR_NOT_FOUND)
  {
    return sendApiError(req, "400 Bad Request",
                        "{\"status\":\"error\",\"message\":\"Consulta inválida\"}");
  }

  uint8_t appliedDuty = 0;
  if (!setFanDuty(static_cast<uint8_t>(requestedDuty), appliedDuty))
  {
    return sendApiError(
        req, "503 Service Unavailable",
        "{\"status\":\"error\",\"message\":\"El PWM del ventilador no está disponible\"}");
  }

  setCommonHeaders(req);
  char json[96];
  snprintf(json, sizeof(json),
           "{\"status\":\"ok\",\"requested_duty\":%ld,\"applied_duty\":%u}",
           requestedDuty, static_cast<unsigned>(appliedDuty));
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
  apiConfig.stack_size = 6144;
  // Keep total sockets across Port 80 (3+2) and Port 81 (2+2) within LwIP's 10-socket pool
  apiConfig.max_open_sockets = 3;
  apiConfig.max_uri_handlers = 12;
  apiConfig.recv_wait_timeout = 3;
  apiConfig.send_wait_timeout = 3;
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

    httpd_uri_t fanUri = {};
    fanUri.uri = "/fan";
    fanUri.method = HTTP_GET;
    fanUri.handler = fanHandler;
    fanUri.user_ctx = NULL;

    httpd_uri_t statusUri = {};
    statusUri.uri = "/status";
    statusUri.method = HTTP_GET;
    statusUri.handler = statusHandler;
    statusUri.user_ctx = NULL;

    httpd_uri_t rootUri = {};
    rootUri.uri = "/";
    rootUri.method = HTTP_GET;
    rootUri.handler = statusHandler;
    rootUri.user_ctx = NULL;

    if (httpd_register_uri_handler(apiHttpd, &cmdUri) != ESP_OK)
    {
      Serial.println("ERROR: Failed to register /cmd endpoint.");
    }
    if (httpd_register_uri_handler(apiHttpd, &gasUri) != ESP_OK)
    {
      Serial.println("ERROR: Failed to register /gas endpoint.");
    }
    if (httpd_register_uri_handler(apiHttpd, &fanUri) != ESP_OK)
    {
      Serial.println("ERROR: Failed to register /fan endpoint.");
    }
    if (httpd_register_uri_handler(apiHttpd, &statusUri) != ESP_OK)
    {
      Serial.println("ERROR: Failed to register /status endpoint.");
    }
    if (httpd_register_uri_handler(apiHttpd, &rootUri) != ESP_OK)
    {
      Serial.println("ERROR: Failed to register / endpoint.");
    }

    httpd_uri_t optionsUri = {};
    optionsUri.method = HTTP_OPTIONS;
    optionsUri.handler = optionsHandler;
    optionsUri.user_ctx = NULL;

    optionsUri.uri = "/cmd";
    if (httpd_register_uri_handler(apiHttpd, &optionsUri) != ESP_OK)
    {
      Serial.println("ERROR: Failed to register /cmd OPTIONS handler.");
    }
    optionsUri.uri = "/gas";
    if (httpd_register_uri_handler(apiHttpd, &optionsUri) != ESP_OK)
    {
      Serial.println("ERROR: Failed to register /gas OPTIONS handler.");
    }
    optionsUri.uri = "/fan";
    if (httpd_register_uri_handler(apiHttpd, &optionsUri) != ESP_OK)
    {
      Serial.println("ERROR: Failed to register /fan OPTIONS handler.");
    }
    optionsUri.uri = "/status";
    if (httpd_register_uri_handler(apiHttpd, &optionsUri) != ESP_OK)
    {
      Serial.println("ERROR: Failed to register /status OPTIONS handler.");
    }
    optionsUri.uri = "/";
    if (httpd_register_uri_handler(apiHttpd, &optionsUri) != ESP_OK)
    {
      Serial.println("ERROR: Failed to register / OPTIONS handler.");
    }
  }
  else
  {
    Serial.println("ERROR: Failed to start the HTTP API server.");
  }
}