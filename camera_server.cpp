/**
 * @file camera_server.cpp
 * @brief Initializes the camera (with RGB565 fallback + software JPEG encoding)
 *        and serves MJPEG frames over HTTP on port 81.
 */

#include "camera_server.h"
#include "config.h"
#include "esp_camera.h"
#include "esp_http_server.h"
#include "img_converters.h"

static httpd_handle_t streamHttpd = NULL;

static esp_err_t streamHandler(httpd_req_t *req)
{
  camera_fb_t *fb = NULL;
  esp_err_t res = ESP_OK;
  char partBuf[96];

  res = httpd_resp_set_type(req, "multipart/x-mixed-replace;boundary=frame");
  if (res != ESP_OK)
    return res;

  httpd_resp_set_hdr(req, "Access-Control-Allow-Origin", "*");
  httpd_resp_set_hdr(req, "Access-Control-Allow-Methods", "GET");
  httpd_resp_set_hdr(req, "Cache-Control",
                     "no-store, no-cache, must-revalidate");

  int missedFrames = 0;
  while (true)
  {
    fb = esp_camera_fb_get();
    if (!fb)
    {
      missedFrames++;
      if (missedFrames >= 5)
      {
        res = ESP_FAIL;
      }
      else
      {
        vTaskDelay(pdMS_TO_TICKS(20));
        continue;
      }
    }
    else
    {
      missedFrames = 0;
      uint8_t *jpgBuf = NULL;
      size_t jpgLen = 0;
      bool converted = false;

      if (fb->format == PIXFORMAT_JPEG)
      {
        jpgBuf = fb->buf;
        jpgLen = fb->len;
      }
      else
      {
        // Convert RGB565/YUV frame to JPEG in software when sensor lacks native JPEG
        converted = frame2jpg(fb, 80, &jpgBuf, &jpgLen);
        if (!converted)
        {
          esp_camera_fb_return(fb);
          fb = NULL;
          res = ESP_FAIL;
          break;
        }
      }

      int hlen = snprintf(
          partBuf, sizeof(partBuf),
          "--frame\r\nContent-Type: image/jpeg\r\nContent-Length: %u\r\n\r\n",
          static_cast<unsigned>(jpgLen));
      if (hlen <= 0 || static_cast<size_t>(hlen) >= sizeof(partBuf))
      {
        res = ESP_FAIL;
      }
      else
      {
        res = httpd_resp_send_chunk(req, partBuf, static_cast<size_t>(hlen));
      }
      if (res == ESP_OK)
      {
        res = httpd_resp_send_chunk(req, (const char *)jpgBuf, jpgLen);
      }
      if (res == ESP_OK)
      {
        res = httpd_resp_send_chunk(req, "\r\n", 2);
      }

      if (converted && jpgBuf != NULL)
      {
        free(jpgBuf);
      }
      esp_camera_fb_return(fb);
      fb = NULL;
    }

    if (res != ESP_OK)
      break;
    vTaskDelay(pdMS_TO_TICKS(10));
  }
  return res;
}

bool initCamera()
{
  camera_config_t config = {};
  config.ledc_channel = CAMERA_LEDC_CHANNEL;
  config.ledc_timer = CAMERA_LEDC_TIMER;
  config.pin_d0 = Y2_GPIO_NUM;
  config.pin_d1 = Y3_GPIO_NUM;
  config.pin_d2 = Y4_GPIO_NUM;
  config.pin_d3 = Y5_GPIO_NUM;
  config.pin_d4 = Y6_GPIO_NUM;
  config.pin_d5 = Y7_GPIO_NUM;
  config.pin_d6 = Y8_GPIO_NUM;
  config.pin_d7 = Y9_GPIO_NUM;
  config.pin_xclk = XCLK_GPIO_NUM;
  config.pin_pclk = PCLK_GPIO_NUM;
  config.pin_vsync = VSYNC_GPIO_NUM;
  config.pin_href = HREF_GPIO_NUM;
  config.pin_sccb_sda = SIOD_GPIO_NUM;
  config.pin_sccb_scl = SIOC_GPIO_NUM;
  config.pin_pwdn = PWDN_GPIO_NUM;
  config.pin_reset = RESET_GPIO_NUM;
  config.xclk_freq_hz = 10000000;
  config.frame_size = FRAMESIZE_QVGA;
  config.pixel_format = PIXFORMAT_JPEG;
  config.grab_mode = CAMERA_GRAB_WHEN_EMPTY;
  config.fb_location = psramFound() ? CAMERA_FB_IN_PSRAM : CAMERA_FB_IN_DRAM;
  config.jpeg_quality = 10;
  config.fb_count = 1;

  esp_err_t err = esp_camera_init(&config);
  if (err != ESP_OK)
  {
    if (err == ESP_ERR_NOT_SUPPORTED)
    {
      Serial.println("JPEG mode not supported by sensor; retrying with PIXFORMAT_RGB565...");
      config.pixel_format = PIXFORMAT_RGB565;
      err = esp_camera_init(&config);
    }
    if (err != ESP_OK)
    {
      Serial.printf("Camera init failed with error 0x%x (%s)\n", err,
                    esp_err_to_name(err));
      return false;
    }
  }

  sensor_t *s = esp_camera_sensor_get();
  if (s != NULL)
  {
    const uint16_t pid = s->id.PID;
    Serial.printf("Camera initialized! Sensor PID: 0x%04X\n", pid);

    if (pid == OV2640_PID)
    {
      s->set_hmirror(s, 1);
      s->set_vflip(s, 1);
    }
    else if (pid == OV3660_PID)
    {
      s->set_hmirror(s, 1);
      s->set_vflip(s, 0);
    }
    else if (pid == GC2145_PID || pid == GC0308_PID)
    {
      s->set_hmirror(s, 0);
      delay(500);
      s->set_vflip(s, 0);
    }
    else
    {
      s->set_hmirror(s, 1);
      s->set_vflip(s, 0);
    }

    s->set_brightness(s, 1);
    s->set_saturation(s, 0);
    s->set_ae_level(s, -3);
  }

  return true;
}

void startCameraStreamServer()
{
  httpd_config_t streamConfig = HTTPD_DEFAULT_CONFIG();
  streamConfig.server_port = 81;
  streamConfig.ctrl_port = 32769;
  streamConfig.core_id = 1; // Dedicate Core 1 to video streaming
  streamConfig.task_priority = 5;
  streamConfig.stack_size = 8192; // Extra stack for software RGB565->JPEG conversion
  streamConfig.max_open_sockets = 2;
  streamConfig.recv_wait_timeout = 2;
  streamConfig.send_wait_timeout = 2;
  streamConfig.lru_purge_enable =
      true; // Drop old stream socket if Android reconnects

  if (httpd_start(&streamHttpd, &streamConfig) == ESP_OK)
  {
    httpd_uri_t streamUri = {};
    streamUri.uri = "/stream";
    streamUri.method = HTTP_GET;
    streamUri.handler = streamHandler;
    streamUri.user_ctx = NULL;
    if (httpd_register_uri_handler(streamHttpd, &streamUri) != ESP_OK)
    {
      Serial.println("ERROR: Failed to register /stream endpoint.");
    }
  }
  else
  {
    Serial.println("ERROR: Failed to start the camera stream server.");
  }
}