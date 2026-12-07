/**
 * @file camera_server.cpp
 * @brief Initializes the OV2640 and serves camera frames over HTTP.
 */

#include "camera_server.h"
#include "config.h"
#include "esp_camera.h"
#include "esp_http_server.h"

static httpd_handle_t streamHttpd = NULL;

static esp_err_t streamHandler(httpd_req_t *req)
{
  camera_fb_t *fb = NULL;
  esp_err_t res = ESP_OK;
  char partBuf[64];

  res = httpd_resp_set_type(req, "multipart/x-mixed-replace;boundary=frame");
  if (res != ESP_OK)
    return res;

  httpd_resp_set_hdr(req, "Access-Control-Allow-Origin", "*");
  httpd_resp_set_hdr(req, "Cache-Control",
                     "no-store, no-cache, must-revalidate");

  while (true)
  {
    fb = esp_camera_fb_get();
    if (!fb)
    {
      res = ESP_FAIL;
    }
    else
    {
      size_t hlen = snprintf(
          partBuf, sizeof(partBuf),
          "--frame\r\nContent-Type: image/jpeg\r\nContent-Length: %u\r\n\r\n",
          static_cast<unsigned>(fb->len));
      res = httpd_resp_send_chunk(req, partBuf, hlen);
      if (res == ESP_OK)
      {
        res = httpd_resp_send_chunk(req, (const char *)fb->buf, fb->len);
      }
      if (res == ESP_OK)
      {
        res = httpd_resp_send_chunk(req, "\r\n", 2);
      }
      esp_camera_fb_return(fb);
      fb = NULL;
    }
    if (res != ESP_OK)
      break;
  }
  return res;
}

bool initCamera()
{
  camera_config_t config = {};
  config.ledc_channel = LEDC_CHANNEL_0;
  config.ledc_timer = LEDC_TIMER_0;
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
  config.xclk_freq_hz = 20000000;
  config.pixel_format = PIXFORMAT_JPEG;

  // Low-latency double-buffered PSRAM configuration
  config.frame_size = FRAMESIZE_HVGA; // 480x320 for fast Wi-Fi streaming
  config.jpeg_quality = 14;           // 10-63 (lower = higher quality)
  config.fb_count = 2;
  config.fb_location = CAMERA_FB_IN_PSRAM;
  config.grab_mode =
      CAMERA_GRAB_LATEST; // Always send freshest frame, drop stale ones

  return (esp_camera_init(&config) == ESP_OK);
}

void startCameraStreamServer()
{
  httpd_config_t streamConfig = HTTPD_DEFAULT_CONFIG();
  streamConfig.server_port = 81;
  streamConfig.ctrl_port = 32769;
  streamConfig.core_id = 1; // Dedicate Core 1 to video streaming
  streamConfig.task_priority = 5;
  streamConfig.max_open_sockets = 2;
  streamConfig.lru_purge_enable =
      true; // Drop old stream socket if Android reconnects

  if (httpd_start(&streamHttpd, &streamConfig) == ESP_OK)
  {
    httpd_uri_t streamUri = {};
    streamUri.uri = "/stream";
    streamUri.method = HTTP_GET;
    streamUri.handler = streamHandler;
    streamUri.user_ctx = NULL;
    httpd_register_uri_handler(streamHttpd, &streamUri);
  }
}