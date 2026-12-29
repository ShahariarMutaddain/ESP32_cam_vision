#include <algorithm>
#include <atomic>
#include <cinttypes>
#include <cstdio>
#include <cstring>
#include <list>
#include <new>

#include "coco_detect.hpp"
#include "dl_image_jpeg.hpp"
#include "esp_camera.h"
#include "esp_event.h"
#include "esp_heap_caps.h"
#include "esp_http_server.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_timer.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "led_strip.h"
#include "nvs_flash.h"
#include "insight_page.h"

namespace {

constexpr char TAG[] = "insight";
constexpr char AP_SSID[] = "esp32s3cam";
constexpr uint8_t STATUS_LED_PIN = 48;
constexpr size_t MAX_JPEG_BYTES = 64 * 1024;
constexpr size_t MAX_DETECTIONS = 20;
constexpr size_t MAX_DETECTION_JSON = 4096;
constexpr uint32_t DETECTION_INTERVAL_MS = 500;
constexpr uint8_t CAMERA_FRAME_BUFFER_COUNT = 3;
constexpr uint16_t CAMERA_WIDTH = 320;
constexpr uint16_t CAMERA_HEIGHT = 240;

constexpr int CAMERA_PIN_PWDN = -1;
constexpr int CAMERA_PIN_RESET = -1;
constexpr int CAMERA_PIN_XCLK = 15;
constexpr int CAMERA_PIN_SIOD = 4;
constexpr int CAMERA_PIN_SIOC = 5;
constexpr int CAMERA_PIN_D7 = 16;
constexpr int CAMERA_PIN_D6 = 17;
constexpr int CAMERA_PIN_D5 = 18;
constexpr int CAMERA_PIN_D4 = 12;
constexpr int CAMERA_PIN_D3 = 10;
constexpr int CAMERA_PIN_D2 = 8;
constexpr int CAMERA_PIN_D1 = 9;
constexpr int CAMERA_PIN_D0 = 11;
constexpr int CAMERA_PIN_VSYNC = 6;
constexpr int CAMERA_PIN_HREF = 7;
constexpr int CAMERA_PIN_PCLK = 13;

std::atomic<bool> cameraReady{false};
std::atomic<bool> cameraOn{false};
std::atomic<bool> detectorReady{false};
std::atomic<float> cameraFps{0.0F};

SemaphoreHandle_t cameraMutex = nullptr;
SemaphoreHandle_t frameMutex = nullptr;
SemaphoreHandle_t detectionsMutex = nullptr;
SemaphoreHandle_t inferenceSemaphore = nullptr;
led_strip_handle_t statusLed = nullptr;
httpd_handle_t httpServer = nullptr;
COCODetect *detector = nullptr;

uint8_t *latestJpeg = nullptr;
uint8_t *frameResponseBuffer = nullptr;
size_t latestJpegLength = 0;
uint16_t latestFrameWidth = CAMERA_WIDTH;
uint16_t latestFrameHeight = CAMERA_HEIGHT;
uint32_t latestFrameId = 0;

char latestDetections[MAX_DETECTION_JSON] =
    "{\"ready\":false,\"seq\":0,\"width\":320,\"height\":240,"
    "\"inferenceMs\":0,\"detections\":[]}";
uint32_t detectionSequence = 0;

void setStatusLed(bool enabled) {
  if (statusLed == nullptr) {
    return;
  }
  const esp_err_t setResult = led_strip_set_pixel(
      statusLed, 0, enabled ? 0 : 255, enabled ? 255 : 0, 0);
  if (setResult != ESP_OK) {
    ESP_LOGE(TAG, "Could not set status LED: %s", esp_err_to_name(setResult));
    return;
  }
  const esp_err_t refreshResult = led_strip_refresh(statusLed);
  if (refreshResult != ESP_OK) {
    ESP_LOGE(TAG, "Could not refresh status LED: %s",
             esp_err_to_name(refreshResult));
  }
}

void initializeStatusLed() {
  led_strip_config_t stripConfig = {};
  stripConfig.strip_gpio_num = STATUS_LED_PIN;
  stripConfig.max_leds = 1;
  stripConfig.led_model = LED_MODEL_WS2812;
  stripConfig.color_component_format = LED_STRIP_COLOR_COMPONENT_FMT_GRB;

  led_strip_rmt_config_t rmtConfig = {};
  rmtConfig.clk_src = RMT_CLK_SRC_DEFAULT;
  rmtConfig.resolution_hz = 10 * 1000 * 1000;
  rmtConfig.mem_block_symbols = 64;

  const esp_err_t result =
      led_strip_new_rmt_device(&stripConfig, &rmtConfig, &statusLed);
  if (result != ESP_OK) {
    ESP_LOGE(TAG, "Could not initialize status LED: %s",
             esp_err_to_name(result));
    return;
  }
  setStatusLed(false);
}

bool initializeCamera() {
  camera_config_t config = {};
  config.ledc_channel = LEDC_CHANNEL_0;
  config.ledc_timer = LEDC_TIMER_0;
  config.pin_d0 = CAMERA_PIN_D0;
  config.pin_d1 = CAMERA_PIN_D1;
  config.pin_d2 = CAMERA_PIN_D2;
  config.pin_d3 = CAMERA_PIN_D3;
  config.pin_d4 = CAMERA_PIN_D4;
  config.pin_d5 = CAMERA_PIN_D5;
  config.pin_d6 = CAMERA_PIN_D6;
  config.pin_d7 = CAMERA_PIN_D7;
  config.pin_xclk = CAMERA_PIN_XCLK;
  config.pin_pclk = CAMERA_PIN_PCLK;
  config.pin_vsync = CAMERA_PIN_VSYNC;
  config.pin_href = CAMERA_PIN_HREF;
  config.pin_sccb_sda = CAMERA_PIN_SIOD;
  config.pin_sccb_scl = CAMERA_PIN_SIOC;
  config.pin_pwdn = CAMERA_PIN_PWDN;
  config.pin_reset = CAMERA_PIN_RESET;
  config.xclk_freq_hz = 20000000;
  config.pixel_format = PIXFORMAT_JPEG;
  config.frame_size = FRAMESIZE_QVGA;
  config.jpeg_quality = 22;
  config.jpeg_buffer_size = MAX_JPEG_BYTES;
  config.fb_count = CAMERA_FRAME_BUFFER_COUNT;
  config.fb_location = CAMERA_FB_IN_PSRAM;
  config.grab_mode = CAMERA_GRAB_LATEST;

  const esp_err_t result = esp_camera_init(&config);
  if (result != ESP_OK) {
    ESP_LOGE(TAG, "Camera initialization failed: %s (0x%x)",
             esp_err_to_name(result), static_cast<unsigned int>(result));
    return false;
  }

  sensor_t *sensor = esp_camera_sensor_get();
  ESP_LOGI(TAG,
           "Camera ready: PID 0x%04x, %ux%u JPEG, %u-byte frame capacity, "
           "%u PSRAM buffers",
           sensor == nullptr ? 0 : sensor->id.PID, CAMERA_WIDTH,
           CAMERA_HEIGHT, static_cast<unsigned int>(MAX_JPEG_BYTES),
           static_cast<unsigned int>(CAMERA_FRAME_BUFFER_COUNT));
  return true;
}

bool setCameraPower(bool enabled) {
  if (cameraOn.load() == enabled) {
    return true;
  }

  if (enabled) {
    const bool ready = initializeCamera();
    cameraReady.store(ready);
    cameraOn.store(ready);
    setStatusLed(ready);
    return ready;
  }

  cameraOn.store(false);
  if (cameraReady.load()) {
    const esp_err_t result = esp_camera_deinit();
    if (result != ESP_OK) {
      ESP_LOGE(TAG, "Camera shutdown failed: %s", esp_err_to_name(result));
      cameraReady.store(true);
      cameraOn.store(true);
      setStatusLed(true);
      return false;
    }
  }
  cameraReady.store(false);
  setStatusLed(false);
  return true;
}

void setDetectionsError(const char *message) {
  if (xSemaphoreTake(detectionsMutex, portMAX_DELAY) != pdTRUE) {
    return;
  }
  snprintf(latestDetections, sizeof(latestDetections),
           "{\"ready\":%s,\"seq\":%" PRIu32
           ",\"width\":%u,\"height\":%u,\"inferenceMs\":0,"
           "\"error\":\"%s\",\"detections\":[]}",
           detectorReady.load() ? "true" : "false", detectionSequence,
           CAMERA_WIDTH, CAMERA_HEIGHT, message);
  xSemaphoreGive(detectionsMutex);
}

bool serializeDetections(
    const std::list<dl::detect::result_t> &results, uint32_t sequence,
    uint32_t inferenceMs, char *output, size_t outputSize) {
  int written = snprintf(
      output, outputSize,
      "{\"ready\":true,\"seq\":%" PRIu32
      ",\"width\":%u,\"height\":%u,\"inferenceMs\":%" PRIu32
      ",\"detections\":[",
      sequence, CAMERA_WIDTH, CAMERA_HEIGHT, inferenceMs);
  if (written < 0 || static_cast<size_t>(written) >= outputSize) {
    return false;
  }

  size_t used = static_cast<size_t>(written);
  size_t count = 0;
  for (const auto &result : results) {
    if (count >= MAX_DETECTIONS || result.box.size() < 4) {
      continue;
    }
    written = snprintf(output + used, outputSize - used,
                       "%s{\"class\":%d,\"score\":%.3f,"
                       "\"box\":[%d,%d,%d,%d]}",
                       count == 0 ? "" : ",", result.category, result.score,
                       result.box[0], result.box[1], result.box[2],
                       result.box[3]);
    if (written < 0 || static_cast<size_t>(written) >= outputSize - used) {
      return false;
    }
    used += static_cast<size_t>(written);
    ++count;
  }

  written = snprintf(output + used, outputSize - used, "]}");
  return written >= 0 && static_cast<size_t>(written) < outputSize - used;
}

void cameraCaptureTask(void *) {
  uint32_t framesInWindow = 0;
  uint32_t malformedFrames = 0;
  int64_t fpsWindowStart = esp_timer_get_time();
  int64_t lastInferenceSignal = 0;

  while (true) {
    if (!cameraOn.load()) {
      vTaskDelay(pdMS_TO_TICKS(40));
      continue;
    }
    if (xSemaphoreTake(cameraMutex, pdMS_TO_TICKS(100)) != pdTRUE) {
      continue;
    }
    camera_fb_t *frame = esp_camera_fb_get();
    if (frame == nullptr) {
      xSemaphoreGive(cameraMutex);
      vTaskDelay(pdMS_TO_TICKS(10));
      continue;
    }

    const bool validJpeg =
        frame->format == PIXFORMAT_JPEG && frame->buf != nullptr &&
        frame->len >= 4 && frame->len <= MAX_JPEG_BYTES &&
        frame->buf[0] == 0xFF && frame->buf[1] == 0xD8 &&
        frame->buf[frame->len - 2] == 0xFF &&
        frame->buf[frame->len - 1] == 0xD9;
    if (validJpeg &&
        xSemaphoreTake(frameMutex, pdMS_TO_TICKS(50)) == pdTRUE) {
      memcpy(latestJpeg, frame->buf, frame->len);
      latestJpegLength = frame->len;
      latestFrameWidth = frame->width;
      latestFrameHeight = frame->height;
      ++latestFrameId;
      xSemaphoreGive(frameMutex);
      ++framesInWindow;
    } else if (!validJpeg && ++malformedFrames % 30 == 1) {
      ESP_LOGW(TAG, "Skipping malformed camera JPEG frame (%u bytes)",
               static_cast<unsigned int>(frame->len));
    }
    esp_camera_fb_return(frame);
    xSemaphoreGive(cameraMutex);

    const int64_t now = esp_timer_get_time();
    const int64_t elapsed = now - fpsWindowStart;
    if (elapsed >= 1000000) {
      cameraFps.store(static_cast<float>(framesInWindow) * 1000000.0F /
                      static_cast<float>(elapsed));
      framesInWindow = 0;
      fpsWindowStart = now;
    }
    if (detectorReady.load() &&
        now - lastInferenceSignal >=
            static_cast<int64_t>(DETECTION_INTERVAL_MS) * 1000) {
      xSemaphoreGive(inferenceSemaphore);
      lastInferenceSignal = now;
    }
  }
}

void inferenceTask(void *) {
  uint8_t *jpegCopy = static_cast<uint8_t *>(
      heap_caps_malloc(MAX_JPEG_BYTES, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
  if (jpegCopy == nullptr) {
    ESP_LOGE(TAG, "Could not allocate PSRAM for detector input");
    setDetectionsError("not enough memory for detector input");
    vTaskDelete(nullptr);
    return;
  }

  while (true) {
    if (xSemaphoreTake(inferenceSemaphore, portMAX_DELAY) != pdTRUE) {
      continue;
    }
    if (!cameraOn.load() || !detectorReady.load() ||
        xSemaphoreTake(frameMutex, pdMS_TO_TICKS(100)) != pdTRUE) {
      continue;
    }

    const size_t jpegLength = latestJpegLength;
    if (jpegLength > 0 && jpegLength <= MAX_JPEG_BYTES) {
      memcpy(jpegCopy, latestJpeg, jpegLength);
    }
    xSemaphoreGive(frameMutex);
    if (jpegLength == 0 || jpegLength > MAX_JPEG_BYTES) {
      continue;
    }

    dl::image::jpeg_img_t jpeg = {};
    jpeg.data = jpegCopy;
    jpeg.data_len = jpegLength;
    dl::image::img_t image =
        dl::image::sw_decode_jpeg(jpeg, dl::image::DL_IMAGE_PIX_TYPE_RGB888);
    if (image.data == nullptr) {
      ESP_LOGW(TAG, "Skipping camera JPEG that the detector could not decode");
      vTaskDelay(pdMS_TO_TICKS(10));
      continue;
    }

    const int64_t startedAt = esp_timer_get_time();
    const auto &results = detector->run(image);
    const uint32_t inferenceMs = static_cast<uint32_t>(
        (esp_timer_get_time() - startedAt) / 1000);
    heap_caps_free(image.data);

    char response[MAX_DETECTION_JSON];
    const bool serialized = serializeDetections(
        results, ++detectionSequence, inferenceMs, response, sizeof(response));
    if (!serialized) {
      ESP_LOGE(TAG, "Could not serialize object detection results");
      setDetectionsError("detection response is too large");
      continue;
    }

    if (xSemaphoreTake(detectionsMutex, portMAX_DELAY) == pdTRUE) {
      memcpy(latestDetections, response, strlen(response) + 1);
      xSemaphoreGive(detectionsMutex);
    }
    ESP_LOGI(TAG, "Object scan complete: %u detections in %" PRIu32 " ms",
             static_cast<unsigned int>(results.size()), inferenceMs);
    vTaskDelay(pdMS_TO_TICKS(10));
  }
}

esp_err_t rootHandler(httpd_req_t *request) {
  httpd_resp_set_type(request, "text/html; charset=utf-8");
  httpd_resp_set_hdr(request, "Cache-Control",
                     "no-store, no-cache, must-revalidate");
  httpd_resp_set_hdr(request, "Pragma", "no-cache");
  return httpd_resp_send(request, kInSightPage, sizeof(kInSightPage) - 1);
}

esp_err_t sendServiceUnavailable(httpd_req_t *request, const char *message) {
  httpd_resp_set_status(request, "503 Service Unavailable");
  httpd_resp_set_type(request, "text/plain; charset=utf-8");
  return httpd_resp_send(request, message, HTTPD_RESP_USE_STRLEN);
}

esp_err_t statusHandler(httpd_req_t *request) {
  char response[224];
  snprintf(response, sizeof(response),
           "{\"cameraOn\":%s,\"cameraReady\":%s,\"detectorReady\":%s,"
           "\"captureFps\":%.1f,\"ssid\":\"%s\",\"ip\":\"192.168.4.1\"}",
           cameraOn.load() ? "true" : "false",
           cameraReady.load() ? "true" : "false",
           detectorReady.load() ? "true" : "false", cameraFps.load(), AP_SSID);
  httpd_resp_set_type(request, "application/json");
  httpd_resp_set_hdr(request, "Cache-Control", "no-store");
  return httpd_resp_send(request, response, HTTPD_RESP_USE_STRLEN);
}

esp_err_t frameHandler(httpd_req_t *request) {
  static size_t responseLength = 0;
  static uint32_t responseFrameId = 0;

  if (xSemaphoreTake(frameMutex, pdMS_TO_TICKS(100)) != pdTRUE) {
    return sendServiceUnavailable(request, "Camera frame is busy");
  }
  responseLength = latestJpegLength;
  responseFrameId = latestFrameId;
  if (responseLength > 0 && responseLength <= MAX_JPEG_BYTES) {
    memcpy(frameResponseBuffer, latestJpeg, responseLength);
  }
  xSemaphoreGive(frameMutex);

  if (responseLength == 0 || responseLength > MAX_JPEG_BYTES) {
    return sendServiceUnavailable(request, "Waiting for the first camera frame");
  }

  char frameId[16];
  snprintf(frameId, sizeof(frameId), "%" PRIu32, responseFrameId);
  httpd_resp_set_type(request, "image/jpeg");
  httpd_resp_set_hdr(request, "Cache-Control", "no-store, no-cache");
  httpd_resp_set_hdr(request, "X-Frame-Id", frameId);
  return httpd_resp_send(
      request, reinterpret_cast<const char *>(frameResponseBuffer),
      responseLength);
}

esp_err_t detectionsHandler(httpd_req_t *request) {
  char *response = static_cast<char *>(
      heap_caps_malloc(MAX_DETECTION_JSON, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
  if (response == nullptr) {
    return sendServiceUnavailable(request, "Could not allocate detection response");
  }
  if (xSemaphoreTake(detectionsMutex, pdMS_TO_TICKS(100)) != pdTRUE) {
    heap_caps_free(response);
    return sendServiceUnavailable(request, "Detection result is busy");
  }
  memcpy(response, latestDetections, MAX_DETECTION_JSON);
  xSemaphoreGive(detectionsMutex);
  response[MAX_DETECTION_JSON - 1] = '\0';
  httpd_resp_set_type(request, "application/json");
  httpd_resp_set_hdr(request, "Cache-Control", "no-store");
  const esp_err_t result =
      httpd_resp_send(request, response, HTTPD_RESP_USE_STRLEN);
  heap_caps_free(response);
  return result;
}

esp_err_t cameraControlHandler(httpd_req_t *request) {
  if (request->content_len == 0 || request->content_len >= 32) {
    return httpd_resp_send_err(request, HTTPD_400_BAD_REQUEST,
                               "state must be on or off");
  }
  char body[32] = {};
  size_t received = 0;
  while (received < request->content_len) {
    const int count = httpd_req_recv(request, body + received,
                                     request->content_len - received);
    if (count <= 0) {
      return ESP_FAIL;
    }
    received += static_cast<size_t>(count);
  }

  const bool enable = strcmp(body, "state=on") == 0;
  if (!enable && strcmp(body, "state=off") != 0) {
    return httpd_resp_send_err(request, HTTPD_400_BAD_REQUEST,
                               "state must be on or off");
  }
  if (xSemaphoreTake(cameraMutex, portMAX_DELAY) != pdTRUE) {
    return sendServiceUnavailable(request, "Camera is busy");
  }
  const bool success = setCameraPower(enable);
  xSemaphoreGive(cameraMutex);
  if (!success) {
    return sendServiceUnavailable(request, "Camera power change failed");
  }
  httpd_resp_set_hdr(request, "Cache-Control", "no-store");
  return httpd_resp_send(request, "{\"ok\":true}", HTTPD_RESP_USE_STRLEN);
}

bool registerUri(const char *uri, httpd_method_t method,
                 esp_err_t (*handler)(httpd_req_t *)) {
  httpd_uri_t endpoint = {};
  endpoint.uri = uri;
  endpoint.method = method;
  endpoint.handler = handler;
  const esp_err_t result = httpd_register_uri_handler(httpServer, &endpoint);
  if (result != ESP_OK) {
    ESP_LOGE(TAG, "Could not register %s: %s", uri, esp_err_to_name(result));
    return false;
  }
  return true;
}

bool startHttpServer() {
  httpd_config_t config = HTTPD_DEFAULT_CONFIG();
  config.max_open_sockets = 5;
  config.lru_purge_enable = true;
  const esp_err_t result = httpd_start(&httpServer, &config);
  if (result != ESP_OK) {
    ESP_LOGE(TAG, "Could not start HTTP server: %s", esp_err_to_name(result));
    return false;
  }
  return registerUri("/", HTTP_GET, rootHandler) &&
         registerUri("/api/status", HTTP_GET, statusHandler) &&
         registerUri("/api/frame", HTTP_GET, frameHandler) &&
         registerUri("/api/capture", HTTP_GET, frameHandler) &&
         registerUri("/api/detections", HTTP_GET, detectionsHandler) &&
         registerUri("/api/camera", HTTP_POST, cameraControlHandler);
}

bool startAccessPoint() {
  esp_err_t result = esp_netif_init();
  if (result != ESP_OK && result != ESP_ERR_INVALID_STATE) {
    ESP_LOGE(TAG, "Network interface init failed: %s", esp_err_to_name(result));
    return false;
  }
  result = esp_event_loop_create_default();
  if (result != ESP_OK && result != ESP_ERR_INVALID_STATE) {
    ESP_LOGE(TAG, "Event loop init failed: %s", esp_err_to_name(result));
    return false;
  }
  if (esp_netif_create_default_wifi_ap() == nullptr) {
    ESP_LOGE(TAG, "Could not create Wi-Fi access-point interface");
    return false;
  }

  wifi_init_config_t wifiInitConfig = WIFI_INIT_CONFIG_DEFAULT();
  result = esp_wifi_init(&wifiInitConfig);
  if (result != ESP_OK) {
    ESP_LOGE(TAG, "Wi-Fi init failed: %s", esp_err_to_name(result));
    return false;
  }
  wifi_config_t accessPointConfig = {};
  memcpy(accessPointConfig.ap.ssid, AP_SSID, sizeof(AP_SSID) - 1);
  accessPointConfig.ap.ssid_len = sizeof(AP_SSID) - 1;
  accessPointConfig.ap.channel = 6;
  accessPointConfig.ap.max_connection = 4;
  accessPointConfig.ap.authmode = WIFI_AUTH_OPEN;

  if ((result = esp_wifi_set_mode(WIFI_MODE_AP)) != ESP_OK ||
      (result = esp_wifi_set_config(WIFI_IF_AP, &accessPointConfig)) != ESP_OK ||
      (result = esp_wifi_set_ps(WIFI_PS_NONE)) != ESP_OK ||
      (result = esp_wifi_start()) != ESP_OK) {
    ESP_LOGE(TAG, "Could not start Wi-Fi hotspot: %s", esp_err_to_name(result));
    return false;
  }

  ESP_LOGI(TAG, "Hotspot %s is open. Connect, then open http://192.168.4.1/",
           AP_SSID);
  return true;
}

void initializeNvs() {
  esp_err_t result = nvs_flash_init();
  if (result == ESP_ERR_NVS_NO_FREE_PAGES ||
      result == ESP_ERR_NVS_NEW_VERSION_FOUND) {
    ESP_ERROR_CHECK(nvs_flash_erase());
    result = nvs_flash_init();
  }
  ESP_ERROR_CHECK(result);
}

}  // namespace

extern "C" void app_main(void) {
  initializeNvs();
  initializeStatusLed();

  cameraMutex = xSemaphoreCreateMutex();
  frameMutex = xSemaphoreCreateMutex();
  detectionsMutex = xSemaphoreCreateMutex();
  inferenceSemaphore = xSemaphoreCreateBinary();
  latestJpeg = static_cast<uint8_t *>(
      heap_caps_malloc(MAX_JPEG_BYTES, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
  frameResponseBuffer = static_cast<uint8_t *>(
      heap_caps_malloc(MAX_JPEG_BYTES, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
  if (cameraMutex == nullptr || frameMutex == nullptr ||
      detectionsMutex == nullptr || inferenceSemaphore == nullptr ||
      latestJpeg == nullptr || frameResponseBuffer == nullptr) {
    ESP_LOGE(TAG, "Could not allocate camera and detector synchronization");
    return;
  }

  if (!startAccessPoint()) {
    return;
  }
  if (!startHttpServer()) {
    return;
  }

  cameraReady.store(initializeCamera());
  cameraOn.store(cameraReady.load());
  setStatusLed(cameraOn.load());
  if (!cameraReady.load()) {
    ESP_LOGE(TAG, "Camera is off; use InSight to retry after checking the camera");
  }

  if (xTaskCreatePinnedToCore(cameraCaptureTask, "camera_capture", 4096,
                              nullptr, 5, nullptr, 0) != pdPASS) {
    ESP_LOGE(TAG, "Could not start camera capture task");
    return;
  }

  detector = new (std::nothrow) COCODetect(COCODetect::YOLO11N_320_S8_V1, false);
  if (detector == nullptr) {
    ESP_LOGE(TAG, "Could not initialize the YOLO11n COCO detector");
    setDetectionsError("model initialization failed");
  } else {
    detector->set_score_thr(0.15F);
    detectorReady.store(true);
    ESP_LOGI(TAG, "On-device YOLO11n COCO detector ready");
  }

  if (detectorReady.load() &&
      xTaskCreatePinnedToCore(inferenceTask, "object_detection", 12288, nullptr,
                              5, nullptr, 1) != pdPASS) {
    detectorReady.store(false);
    ESP_LOGE(TAG, "Could not start object detection task");
    setDetectionsError("detector task could not start");
  }
}
