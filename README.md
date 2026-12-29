# ESP32-S3 InSight Camera

InSight is a standalone Wi-Fi camera and object-recognition project for an
ESP32-S3 N16R8 camera board. The board captures a live 320 x 240 JPEG preview,
serves a small web interface, and runs an Espressif YOLO11n COCO object
detector locally on the ESP32-S3. It does not send frames to a computer or
cloud service for inference.

The browser displays the preview in black and white and draws the most recent
detection boxes over it. The detector continues to process the original color
camera frame; grayscale display is a visual effect and does not reduce the
ESP32's model-inference workload.

## What it does

- Starts an open Wi-Fi access point named `esp32s3cam` (channel 6, up to four
  clients) and hosts the interface at `http://192.168.4.1/`.
- Captures QVGA (320 x 240) JPEG frames from the OV3660-compatible camera
  configuration, using three PSRAM frame buffers and latest-frame capture.
- Runs Espressif's `COCODetect::YOLO11N_320_S8_V1` model on the ESP32-S3. The
  model has 80 COCO classes; the score threshold is 15%.
- Runs camera capture and inference in separate FreeRTOS tasks, so a long
  inference does not stop camera capture.
- Shows the live preview, view and sensor frame-rate estimates, detection
  labels, confidence scores, boxes, and inference time in InSight.
- Provides a web control to turn the camera off and on without stopping the
  access point or web server.

The detection model takes roughly 1.2 seconds per scan on the current board
configuration. The observed time varies with hardware, scene, and system load.
The sensor capture rate and the browser's displayed-frame rate are different
measurements; Wi-Fi transfer, HTTP polling, decoding, and browser rendering
limit the displayed rate. A detected box is not a distance measurement or a
safety-rated obstacle-avoidance feature. COCO recognition can miss small,
partially visible, or unusual objects and can produce false positives.

## Use

1. Power the camera board.
2. Connect a phone or computer to the open `esp32s3cam` Wi-Fi network.
3. Open `http://192.168.4.1/#feeds`.
4. Use **Turn camera off/on** on the Live feed page to control capture.

The access point has no password. Anyone nearby who connects may be able to
view the feed; use it only in a trusted environment. A device connected
directly to this access point may temporarily lose its normal router or
internet connection.

Opening `InSight.html` from disk or a localhost development server is useful
for editing the page, but that local copy cannot access the ESP32's
same-origin camera API. For a live feed, connect to the ESP32 access point and
open the board-hosted URL above.

## Project files

| File or directory | Purpose |
| --- | --- |
| `platformio.ini` | Selects the `esp32-s3-n16r8-cam` PlatformIO environment, ESP-IDF framework, custom board directory, 16 MB flash, and partition table. |
| `boards/esp32-s3-n16r8-cam.json` | Custom PlatformIO board definition: ESP32-S3, 240 MHz CPU, 16 MB flash, and ESP-IDF. |
| `CMakeLists.txt` | ESP-IDF project entry point. |
| `src/main.cpp` | Firmware: camera pin map and initialization, Wi-Fi access point, HTTP API, frame capture, on-device detector, status LED, and camera control. |
| `src/CMakeLists.txt` | Registers firmware and required ESP-IDF components; generates the embedded web-page header from `InSight.html`. |
| `src/page_template.h.in` | CMake template used to embed the web page into firmware at build time. |
| `src/idf_component.yml` | ESP Component Manager requirements, including `coco_detect`, `esp32-camera`, and `led_strip`. |
| `InSight.html` | Authoritative web UI source embedded into firmware. Edit this file to change the board-hosted page. |
| `data/InSight.html` | Synchronized standalone copy of the InSight page; it is not the firmware's LittleFS source. Keep it aligned with the root `InSight.html` when editing the UI. |
| `insight_page.h` | Older checked-in generated page snapshot. The build generates the header it uses in the build directory from `InSight.html`; do not use this snapshot as the UI source. |
| `partitions.csv` | Flash layout: NVS, PHY data, the factory application, and the `coco_det` model partition. |
| `sdkconfig.defaults` | Default ESP-IDF options, including 240 MHz CPU, OPI PSRAM, 64 KB ESP32-S3 data cache, camera DMA setting, and the selected 320 model in flash. |
| `sdkconfig.esp32-s3-n16r8-cam` | Board-specific ESP-IDF configuration used by this PlatformIO environment. |
| `dependencies.lock` | Locked ESP Component Manager dependency versions and hashes. |
| `include/README` | This project overview and file guide. |
| `lib/README` | PlatformIO placeholder documentation for project-local libraries; no project-specific library is currently stored there. |
| `test/README` | PlatformIO test directory placeholder; no project-specific test cases are currently defined there. |
| `host/` | Reserved for host-side tools; currently empty. |
| `.vscode/` | Optional VS Code/C++ editor and debugger configuration. |
| `.gitignore` | Ignores PlatformIO build output and selected VS Code-generated files. |
| `managed_components/` | ESP-IDF Component Manager downloads, including Espressif camera, detector, and inference components. Generated/vendor-managed dependencies; normally modify dependency declarations rather than editing these files. |
| `.pio/` | PlatformIO build output, downloaded libraries, and generated files. Recreated by PlatformIO; do not edit by hand. |

### Main firmware responsibilities

`src/main.cpp` contains the following major pieces:

- **Camera setup:** configures the board's camera pins, JPEG format, QVGA
  resolution, 20 MHz camera clock, three PSRAM buffers, and latest-frame
  capture. The preview is grayscaled in the browser so color remains available
  to the detector.
- **Capture task:** validates JPEG frames, stores the latest good frame for
  HTTP clients, measures sensor capture FPS, and signals the inference task.
- **Inference task:** copies the latest frame, decodes it to RGB for the
  detector, runs YOLO11n, and publishes JSON detections and inference time.
- **HTTP service:** serves the embedded page and the status, frame, detection,
  and camera-control endpoints listed below.
- **Access point and LED:** starts the Wi-Fi network; the onboard RGB LED on
  GPIO 48 indicates successful camera initialization (green) or camera-off/
  initialization failure (red).

Camera pins in the firmware are: XCLK 15, SCCB SDA/SIOD 4, SCCB SCL/SIOC 5,
D0-D7 11, 9, 8, 10, 12, 18, 17, 16, VSYNC 6, HREF 7, and PCLK 13. Power-down
and reset pins are not connected in this board configuration.

## HTTP API

All endpoints are served by the ESP32 at `192.168.4.1`.

| Method and path | Purpose |
| --- | --- |
| `GET /` | Serves the embedded InSight page. |
| `GET /api/status` | Returns camera/detector readiness, camera state, sensor capture FPS, SSID, and IP address. |
| `GET /api/frame` | Returns the latest JPEG. `X-Frame-Id` identifies the captured frame. `/api/capture` is an alias. |
| `GET /api/detections` | Returns the latest inference sequence, image dimensions, inference time in milliseconds, and detection class/score/box data. |
| `POST /api/camera` | Turns capture on or off. Send `state=on` or `state=off` as `application/x-www-form-urlencoded`. |

## Build, flash, and monitor

Install PlatformIO with the Espressif32 platform and ESP-IDF toolchain, then
open this project folder. The configured environment is
`esp32-s3-n16r8-cam`.

```powershell
pio run -e esp32-s3-n16r8-cam
pio run -e esp32-s3-n16r8-cam -t upload --upload-port COM15
pio device monitor -p COM15 -b 115200
```

Replace `COM15` with the serial port assigned to the board. The serial monitor
prints startup errors and completed detector scan times; camera power is
controlled through the web interface.

The `coco_det` partition is separate from the application partition. The
selected ESP-DL model must be present in that partition for inference to
initialize. A normal firmware upload writes the application and partition
table, not a model image. If the detector reports a model/partition loading
error, provision the matching Espressif YOLO11n 320 S8 model image to
`coco_det` using the model component's supported flashing procedure.

After editing `InSight.html`, rebuild and upload the firmware to update the
embedded page. There is no filesystem image upload step for this project's
current web-page setup.

## Configuration and limitations

- The project targets the ESP32-S3 N16R8 board with 16 MB flash and 8 MB OPI
  PSRAM.
- `sdkconfig.defaults` enables performance compiler optimization, 240 MHz CPU
  operation, and a 64 KB data cache. These improve the current inference
  configuration but do not make the detector instantaneous.
- Detection uses the 320 x 320 YOLO11n model variant, independently of the
  320 x 240 camera preview dimensions.
- A lower score threshold can expose weaker detections but may increase false
  positives. The 15% setting is a recall/false-positive tradeoff, not a
  guarantee that every visible object will be identified.
- The black-and-white preview is a browser rendering effect. It does not turn
  the camera sensor into grayscale mode and does not reduce neural-network
  computation on the ESP32.
- This project is an educational camera/object-recognition demo, not a
  certified safety or security system.
