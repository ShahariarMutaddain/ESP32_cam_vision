

https://github.com/user-attachments/assets/29f21e41-4899-4984-ab17-e4b161a40b14



# ESP32-S3 InSight Camera

**InSight** is a self-contained Wi-Fi camera and object-recognition system that runs entirely on an **ESP32-S3 N16R8** microcontroller board. When powered on, the board creates its own Wi-Fi hotspot, serves a lightweight web app directly from flash memory, captures live `320 x 240` JPEG video, and runs an **Espressif YOLO11n COCO** neural network locally to detect 80 everyday object categories (people, bottles, chairs, cars, etc.).

Nothing leaves the device. No laptop, Raspberry Pi, cloud API, or internet connection is required to run detection.

| At a glance | Value |
| --- | --- |
| **Target board** | ESP32-S3 N16R8 CAM (16 MB QIO flash, 8 MB OPI PSRAM, 240 MHz dual-core CPU) |
| **Camera sensor** | OV3660-compatible, QVGA (`320 x 240`) JPEG, 3 PSRAM frame buffers |
| **AI model** | Espressif `COCODetect::YOLO11N_320_S8_V1` (80 COCO classes, INT8 quantized, `320 x 320` input) |
| **Framework** | PlatformIO + ESP-IDF 6.1.0 (C++17) |
| **Wi-Fi hotspot** | Open AP named `esp32s3cam` (channel 6, up to 4 clients) |
| **Web interface** | `http://192.168.4.1/` (live feed at `http://192.168.4.1/#feeds`) |
| **License** | MIT (see [LICENSE](LICENSE)) |

---

## How It Works

The ESP32-S3 has two CPU cores, and the firmware splits camera capture and AI inference across them so slow neural-network scans never freeze the live video feed:

```mermaid
flowchart LR
    Cam[OV3660 Camera<br/>320x240 Color JPEG] --> C0[Core 0: cameraCaptureTask<br/>Validates JPEG & updates FPS]
    C0 --> Buf[(Latest JPEG Buffer<br/>in PSRAM)]
    Buf -->|GET /api/frame| UI[Browser: InSight Web UI<br/>Grayscale canvas + boxes]
    Buf -->|Every 500 ms signal| C1[Core 1: inferenceTask<br/>Decode RGB888 & run YOLO11n]
    C1 --> Det[(Latest Detections JSON<br/>max 20 boxes)]
    Det -->|GET /api/detections| UI
    UI -->|POST /api/camera| Power[Camera On/Off Control<br/>& GPIO 48 Status LED]
```

1. **Color capture for AI, grayscale look in the browser:** The camera always captures full-color JPEG frames so the YOLO11n model gets normal RGB input. The black-and-white appearance in the web UI is purely a browser canvas filter (`grayscale(100%)`), not a sensor mode, so it does not change the ESP32's AI workload.
2. **Non-blocking dual-core pipeline:** Core 0 continuously grabs the newest valid JPEG frame and keeps it ready for browsers. Core 1 independently wakes up, decodes a copy of the latest frame to RGB888 in PSRAM, runs YOLO11n (typically around **1.2 seconds per scan**), and publishes the bounding boxes as JSON.
3. **Zero external assets:** The web interface (`InSight.html`) is compiled straight into the firmware binary at build time. The browser loads everything from the ESP32 itself.

---

## Features

- **Standalone Wi-Fi access point:** Broadcasts `esp32s3cam` with no router needed; supports up to 4 simultaneous clients.
- **On-device YOLO11n object detection:** Identifies up to 20 objects per scan across 80 COCO classes with a 15% confidence threshold (`0.15`), reporting class labels, confidence scores, bounding boxes, and inference duration in milliseconds.
- **Live InSight web UI:**
  - Two views: an overview/connection screen (`#home`) and the live camera screen (`#feeds`).
  - Side-by-side **view FPS** (browser draw rate) and **sensor FPS** (ESP32 capture rate) indicators.
  - **Turn camera off / on** button that powers down or re-initializes the camera sensor without dropping Wi-Fi or the web server.
  - **Save snapshot** button that downloads the current frame with detection boxes drawn on it as `insight-snapshot.png`.
  - **Switch theme** button toggling light and dark mode (saved in browser `localStorage`).
- **Onboard status LED (WS2812 RGB on GPIO 48):**
  - **Green:** camera initialized and running.
  - **Red:** camera turned off or initialization failed.
- **JPEG validation and safety buffers:** Frames are checked for valid JPEG start/end markers (`0xFF 0xD8` ... `0xFF 0xD9`) and capped at 64 KB before being exposed to HTTP clients or the detector.

---

## Quick Start (Using the Camera)

1. Power the ESP32-S3 camera board.
2. On your phone or computer, connect to the open Wi-Fi network named **`esp32s3cam`**.
3. Open **`http://192.168.4.1/#feeds`** in a web browser (or `http://192.168.4.1/` to start on the overview page).
4. Use **Turn camera off / on** to pause or resume capture, **Save snapshot** to download an annotated PNG, and **Switch theme** to toggle light/dark mode.

> **Security & connectivity note:** The `esp32s3cam` access point has **no password**, so anyone nearby who joins it can view the camera feed. Use it only in trusted environments. Because your phone or PC connects directly to the board, it will temporarily lose normal router/internet access while connected.
>
> Opening `InSight.html` directly from disk or `localhost` is fine for previewing layout edits, but live video and detections only work when served by the ESP32 itself (same-origin `/api/*` requests).

---

## Hardware Requirements & Pinout

The firmware targets a generic **ESP32-S3 N16R8 CAM** board:

- **MCU:** ESP32-S3 dual-core at 240 MHz
- **Flash:** 16 MB (QIO mode, 80 MHz)
- **PSRAM:** 8 MB Octal (OPI mode, 80 MHz)
- **Camera interface:** DVP parallel interface, 20 MHz `XCLK`

| Signal | ESP32-S3 GPIO | Notes |
| --- | --- | --- |
| `XCLK` | `15` | 20 MHz camera clock |
| `SIOD` (SDA) | `4` | SCCB / I2C data |
| `SIOC` (SCL) | `5` | SCCB / I2C clock |
| `VSYNC` | `6` | Vertical sync |
| `HREF` | `7` | Horizontal reference |
| `PCLK` | `13` | Pixel clock |
| `D0` - `D7` | `11, 9, 8, 10, 12, 18, 17, 16` | 8-bit parallel pixel bus (D0 = 11 ... D7 = 16) |
| `PWDN` / `RESET` | Not connected (`-1`) | Disabled in software |
| Status RGB LED | `48` | Single WS2812 pixel (green = on, red = off/error) |

---

## Build, Flash, and Monitor

### Prerequisites

- [PlatformIO](https://platformio.org/) (CLI or the VS Code PlatformIO IDE extension) with the `espressif32` platform and ESP-IDF toolchain installed.
- A USB connection to your ESP32-S3 N16R8 board.

### Commands

Run these from the repository root. Replace `COM15` with your board's serial port (for example `/dev/ttyACM0` on Linux or `/dev/cu.usbmodem*` on macOS).

```powershell
# Build the firmware (environment: esp32-s3-n16r8-cam)
pio run -e esp32-s3-n16r8-cam

# Flash firmware and partition table
pio run -e esp32-s3-n16r8-cam -t upload --upload-port COM15

# Open serial logs (startup diagnostics & scan timings)
pio device monitor -p COM15 -b 115200
```

### Important: Flashing the AI Model Partition

The flash layout reserves a separate **`coco_det`** partition (`8000 KB` at offset `0x7E0000`) for the quantized YOLO11n model weights. A standard firmware upload flashes only the bootloader, partition table, and `factory` application, **not** the model image.

If the serial monitor logs a model/partition loading error on boot, flash the matching Espressif `YOLO11N_320_S8_V1` model binary into the `coco_det` partition using the `espressif/coco_detect` component's supported flashing workflow.

### Updating the Web UI

Whenever you edit `InSight.html`, rebuild and re-upload the firmware. There is no separate LittleFS/SPIFFS filesystem upload step because CMake embeds `InSight.html` straight into the C++ binary during compilation.

---

## Flash Partition Layout (`partitions.csv`)

| Partition | Type / SubType | Offset | Size | Purpose |
| --- | --- | --- | --- | --- |
| `nvs` | `data` / `nvs` | `0xA000` | `20 KB` | Non-volatile key-value storage (Wi-Fi & system settings) |
| `phy_init` | `data` / `phy` | `0xF000` | `4 KB` | RF / Wi-Fi PHY calibration data |
| `factory` | `app` / `factory` | `0x010000` | `8000 KB` | Main ESP-IDF firmware binary (including embedded web UI) |
| `coco_det` | `data` / `0x40` | `0x7E0000` | `8000 KB` | Quantized YOLO11n (`320 x 320`, INT8) model weights |

---

## HTTP API Reference

All endpoints are served by the ESP32 at `http://192.168.4.1` with caching disabled (`Cache-Control: no-store`).

| Method | Path | Response / Details |
| --- | --- | --- |
| `GET` | `/` | Serves the embedded `InSight.html` web interface (`text/html; charset=utf-8`). |
| `GET` | `/api/status` | JSON status snapshot: `cameraOn`, `cameraReady`, `detectorReady`, `captureFps`, `ssid`, `ip`. Polled every `2000 ms` by the UI. |
| `GET` | `/api/frame` | Returns the latest validated JPEG (`image/jpeg`) with header `X-Frame-Id`. Returns `503` if no frame is available yet or the buffer is busy. |
| `GET` | `/api/capture` | Alias for `/api/frame`. |
| `GET` | `/api/detections` | JSON object containing `ready`, `seq`, `width`, `height`, `inferenceMs`, optional `error`, and `detections` (up to 20 entries, each with `class` ID, `score`, and `box: [x1, y1, x2, y2]`). Polled every `100 ms` by the UI. |
| `POST` | `/api/camera` | Turns the camera sensor on or off. Send body `state=on` or `state=off` (`application/x-www-form-urlencoded`). Returns `{"ok":true}` or HTTP `400`/`503`. |

Example `/api/status` response:

```json
{"cameraOn":true,"cameraReady":true,"detectorReady":true,"captureFps":12.4,"ssid":"esp32s3cam","ip":"192.168.4.1"}
```

Example `/api/detections` response:

```json
{"ready":true,"seq":42,"width":320,"height":240,"inferenceMs":1185,"detections":[{"class":0,"score":0.742,"box":[84,22,218,236]}]}
```

---

## Project Structure & What Each File Does

```text
ESP32_cam_vision/
├── CMakeLists.txt                  # Top-level ESP-IDF project entry point
├── platformio.ini                  # PlatformIO build/upload configuration
├── partitions.csv                  # 16 MB flash partition table
├── sdkconfig.defaults              # Maintained ESP-IDF configuration overrides
├── sdkconfig.esp32-s3-n16r8-cam    # Auto-generated full ESP-IDF 6.1.0 config snapshot
├── dependencies.lock               # Locked versions & hashes for managed components
├── InSight.html                    # Authoritative web UI (embedded at build time)
├── insight_page.h                  # Older checked-in generated header snapshot (unused by build)
├── LICENSE                         # MIT License (Copyright (c) 2026 Shahariar Mutaddain)
├── README.md                       # This guide
├── .gitignore                      # Git ignore rules for PlatformIO / VS Code artifacts
├── .vscode/
│   └── extensions.json             # Recommended VS Code extensions (PlatformIO IDE)
├── boards/
│   └── esp32-s3-n16r8-cam.json     # Custom PlatformIO board definition
├── src/
│   ├── CMakeLists.txt              # Component registration & HTML-to-header build step
│   ├── idf_component.yml           # Direct ESP Component Manager dependencies
│   ├── main.cpp                    # Complete ESP32 firmware
│   └── page_template.h.in          # CMake template wrapping InSight.html as a C++ raw string
├── data/
│   └── InSight.html                # Synchronized standalone copy of root InSight.html
├── include/
│   └── README                      # Project overview copy (PlatformIO include directory)
├── lib/
│   └── README                      # PlatformIO placeholder for local libraries (unused)
├── test/
│   └── README                      # PlatformIO placeholder for unit tests (unused)
└── managed_components/             # Vendored Espressif ESP-IDF components (7 packages)
```

### Root Configuration & Documentation Files

| File | What it does |
| --- | --- |
| `platformio.ini` | Configures PlatformIO: points `boards_dir` to `boards/`, defines the `esp32-s3-n16r8-cam` environment using the `espressif32` platform and `espidf` framework, sets serial monitor baud to `115200`, flash size to `16MB`, and selects `partitions.csv`. |
| `CMakeLists.txt` | Minimal ESP-IDF project file required to build the project with CMake (`project(opcv1)`). Loads `$ENV{IDF_PATH}/tools/cmake/project.cmake`. |
| `partitions.csv` | Defines the 16 MB flash layout so the bootloader knows where NVS, Wi-Fi PHY data, the `8000 KB` firmware (`factory`), and the `8000 KB` YOLO11n model (`coco_det`) live. |
| `sdkconfig.defaults` | Stores the intentional ESP-IDF settings chosen for this project: ESP32-S3 target, 240 MHz CPU, 16 MB QIO flash, 80 MHz OPI PSRAM with `malloc` enabled, 64 KB data cache, performance compiler optimization (`CONFIG_COMPILER_OPTIMIZATION_PERF`), custom partition table offset `0x9000`, `CONFIG_CAMERA_PSRAM_DMA=n`, and loading `YOLO11N_320_S8_V1` from the flash partition rather than firmware rodata. |
| `sdkconfig.esp32-s3-n16r8-cam` | Full auto-generated ESP-IDF `6.1.0` configuration file (~100 KB) combining `sdkconfig.defaults` with all framework defaults for this environment. Do not edit by hand; change `sdkconfig.defaults` instead. |
| `dependencies.lock` | Locks exact component versions and SHA-256 hashes resolved by the ESP Component Manager so builds stay reproducible. |
| `InSight.html` | **Source of truth** for the browser UI (`InSight by Team R.E.D.`). Contains all HTML, CSS (light/dark themes), the 80-class COCO label list, adaptive frame/detection polling, grayscale canvas rendering, bounding-box overlay drawing, camera power button, and PNG snapshot download. Edit this file to change the web app. |
| `insight_page.h` | An older checked-in snapshot of the generated C++ header containing `kInSightPage[]`. The build does **not** use this root file; `src/CMakeLists.txt` generates a fresh `insight_page.h` inside the build folder from `InSight.html`. |
| `LICENSE` | MIT License text granting free use, modification, and redistribution with attribution (`Copyright (c) 2026 Shahariar Mutaddain`). |
| `README.md` | Complete human-readable documentation covering architecture, setup, API endpoints, and file purposes. |
| `.gitignore` | Tells Git to ignore generated folders and VS Code IntelliSense files (`.pio`, `.vscode/.browse.c_cpp.db*`, `.vscode/c_cpp_properties.json`, `.vscode/launch.json`, `.vscode/ipch`). |

### Firmware & Board Files (`src/`, `boards/`, `.vscode/`)

| File | What it does |
| --- | --- |
| `boards/esp32-s3-n16r8-cam.json` | Custom PlatformIO board definition describing the ESP32-S3 N16R8 CAM hardware: `esp32s3` MCU, `240 MHz` CPU, `80 MHz` QIO flash (`16 MB`), `327680` bytes internal RAM, `460800` upload baud, Wi-Fi connectivity, and `espidf` framework support. |
| `src/main.cpp` | The entire ESP32 firmware: initializes NVS and the GPIO 48 WS2812 LED, allocates PSRAM buffers and FreeRTOS mutexes/semaphores, starts the `esp32s3cam` Wi-Fi AP and HTTP server, initializes the OV3660-compatible camera, runs `cameraCaptureTask` on Core 0 and `inferenceTask` on Core 1, serializes up to 20 YOLO11n detections to JSON, and handles all `/api/*` requests including camera power cycling. |
| `src/CMakeLists.txt` | Reads root `InSight.html`, substitutes it into `src/page_template.h.in` to generate `insight_page.h` inside the build directory, registers `main.cpp` as an ESP-IDF component with its required dependencies (`coco_detect`, `esp32-camera`, `esp_event`, `esp_http_server`, `esp_netif`, `esp_wifi`, `led_strip`, `nvs_flash`), and enables C++17. |
| `src/page_template.h.in` | 3-line CMake template wrapping the raw HTML contents of `InSight.html` into `static constexpr char kInSightPage[] = R"INSIGHT_PAGE(...)INSIGHT_PAGE";` so the web page compiles straight into flash. |
| `src/idf_component.yml` | Declares the three top-level ESP Component Manager dependencies (`espressif/coco_detect ~0.4.3`, `espressif/esp32-camera *`, `espressif/led_strip ~3.1.1`). Transitive dependencies are pulled automatically and pinned in `dependencies.lock`. |
| `.vscode/extensions.json` | Recommends `platformio.platformio-ide` in VS Code and flags conflicting extensions (`ms-vscode.cpptools-extension-pack`, `pioarduino.pioarduino-ide`) as unwanted. |

### Secondary & Placeholder Directories (`data/`, `include/`, `lib/`, `test/`)

| File | What it does |
| --- | --- |
| `data/InSight.html` | Identical standalone copy of the root `InSight.html`. **Not** used as a LittleFS filesystem image by the current firmware build; if you edit `InSight.html`, keep this copy in sync if you rely on it. |
| `include/README` | Holds a copy of the project overview notes inside PlatformIO's default header directory. No custom `.h` files live here yet. |
| `lib/README` | Standard PlatformIO instructions explaining how to add private project-local libraries. Empty aside from this README. |
| `test/README` | Standard PlatformIO instructions for adding unit tests. No automated tests are defined yet. |

### Vendored Dependencies (`managed_components/`)

These folders are downloaded and managed by the **ESP-IDF Component Manager** (do not edit them directly; update `src/idf_component.yml` instead). Versions below match `dependencies.lock`:

| Component | Locked Version | What it provides |
| --- | --- | --- |
| `espressif__coco_detect` | `0.4.3` | High-level `COCODetect` wrapper and pre/post-processing for YOLO11n COCO object detection (`YOLO11N_320_S8_V1`). |
| `espressif__esp-dl` | `3.3.18` | Espressif's quantized neural-network inference engine optimized for ESP32-S3 SIMD instructions. |
| `espressif__esp32-camera` | `2.2.0` | Camera sensor drivers (OV3660, etc.), DVP capture pipeline, and PSRAM frame buffer management. |
| `espressif__led_strip` | `3.1.1` | RMT-backed WS2812 addressable RGB LED driver used for the GPIO 48 status LED. |
| `espressif__esp_jpeg` | `1.3.2` | Transitive JPEG support pulled in by `espressif/esp32-camera`. |
| `espressif__esp_new_jpeg` | `1.0.2` | Transitive JPEG codec dependency pulled in by `espressif/esp-dl`. |
| `espressif__dl_fft` | `0.8.1` | Transitive FFT math library pulled in by `espressif/esp-dl`. |

> **Generated locally (not committed):** `.pio/` is created automatically by PlatformIO during builds and is ignored by Git.

---

## Limitations & Practical Notes

- **Inference speed:** Each YOLO11n scan takes roughly **1.2 seconds** on the ESP32-S3 (varies with scene complexity and system load). The firmware waits at least `500 ms` (`DETECTION_INTERVAL_MS`) between triggering scans.
- **View FPS vs. sensor FPS:** Sensor capture runs independently of the browser. Wi-Fi bandwidth, HTTP polling, JPEG decoding, and canvas drawing determine the displayed `view` FPS, which is usually lower than the sensor's capture rate.
- **Detection accuracy:** Using a `15%` score threshold prioritizes catching more objects (higher recall) at the cost of occasional false positives. Small, distant, occluded, or unusual objects may still be missed.
- **Not a measurement or safety system:** Bounding boxes are purely visual labels on a `320 x 240` image; they do not provide distance estimates and are not certified for safety-critical or security applications.
- **Open Wi-Fi:** No WPA2 password is configured on `esp32s3cam`. Add authentication in `startAccessPoint()` (`src/main.cpp`) before using it in public or shared spaces.

---

## License

This project is licensed under the **MIT License**. See [LICENSE](LICENSE) for full terms (`Copyright (c) 2026 Shahariar Mutaddain`). Third-party components inside `managed_components/` remain under their respective upstream licenses.
