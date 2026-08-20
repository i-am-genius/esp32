# ESP32-S3 Camera Migration Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Add an independently selectable ESP32-S3-WROOM-1U-N8R8 + OV2640 build, flash it only to COM7, and retain the existing COM3 Ai-Thinker build.

**Architecture:** Keep one shared application source tree and select board-specific camera, clock, LED, flash, PSRAM, and partition settings at compile time. The existing `esp32cam` environment remains the default; the new `esp32s3cam` environment must be named explicitly for build and upload.

**Tech Stack:** PlatformIO, Arduino-ESP32, esp32-camera, ESP32-S3-WROOM-1U-N8R8, OV2640, Arduino WebServer

## Global Constraints

- Preserve `default_envs = esp32cam` and do not upload to COM3.
- COM7 uses the verified ESP32-S3-EYE/Freenove pin map: XCLK 15, SIOD 4, SIOC 5, D0-D7 11/9/8/10/12/18/17/16, VSYNC 6, HREF 7, PCLK 13.
- COM7 uses 10 MHz XCLK, 8 MB flash, 8 MB OPI PSRAM, DIO flash mode, `qio_opi` Arduino memory type, and the standard 8 MB partition table.
- GPIO4 LED initialization must not be compiled into the ESP32-S3 target because GPIO4 is camera SIOD.
- Preserve DHCP, current Wi-Fi credentials, HTTP and serial commands, SVGA stream, XGA still capture/upload, 768x1024 JPEG output after actual 90-degree counterclockwise rotation, and one camera framebuffer.
- Do not edit unrelated existing dirty files beyond the exact board migration lines described below.

---

### Task 1: Add the ESP32-S3 build target

**Files:**
- Modify: `platformio.ini`

**Interfaces:**
- Consumes: PlatformIO's `esp32-s3-devkitc-1` board manifest and the existing ArduinoJson dependency.
- Produces: An `esp32s3cam` PlatformIO environment defining `ESP32S3_CAM_TARGET`.

- [ ] **Step 1: Verify the new target does not exist yet**

Run:

```powershell
rg -n "env:esp32s3cam|ESP32S3_CAM_TARGET" platformio.ini
```

Expected: no matches and exit code 1.

- [ ] **Step 2: Add the minimal ESP32-S3 environment**

Append this environment without changing `[platformio]` or `[env:esp32cam]`:

```ini
[env:esp32s3cam]
platform  = espressif32
board     = esp32-s3-devkitc-1
framework = arduino

board_build.flash_mode = dio
board_build.arduino.memory_type = qio_opi
board_build.partitions = default_8MB.csv

monitor_speed = 115200
upload_speed  = 460800

lib_deps =
    bblanchon/ArduinoJson @ ^6.21.5

build_flags =
    -DESP32S3_CAM_TARGET
    -DBOARD_HAS_PSRAM
    -DCORE_DEBUG_LEVEL=0
```

- [ ] **Step 3: Inspect PlatformIO's resolved environments**

Run:

```powershell
C:\Users\Lodge\.platformio\penv\Scripts\pio.exe project config
```

Expected: both `env:esp32cam` and `env:esp32s3cam` appear; `platformio.default_envs` remains `esp32cam`.

### Task 2: Select board-safe camera and hardware settings

**Files:**
- Modify: `src/config.h`
- Modify: `src/main.cpp`
- Read only: `include/camera_pins.h`

**Interfaces:**
- Consumes: `ESP32S3_CAM_TARGET` from Task 1 and existing `CAMERA_MODEL_ESP32S3_EYE` pin definitions.
- Produces: `CAM_XCLK_HZ` and `LED_PIN` values safe for each build target.

- [ ] **Step 1: Record the current unsafe unconditional settings**

Run:

```powershell
rg -n "CAMERA_MODEL_AI_THINKER|CAM_XCLK_HZ|LED_PIN|digitalWrite|pinMode" src/config.h src/main.cpp
```

Expected: Ai-Thinker, 20 MHz, GPIO4, and LED initialization are unconditional.

- [ ] **Step 2: Add compile-time board selection in `src/config.h`**

Replace the unconditional camera model with:

```cpp
#if defined(ESP32S3_CAM_TARGET)
#define CAMERA_MODEL_ESP32S3_EYE
#else
#define CAMERA_MODEL_AI_THINKER
#endif
```

Replace the unconditional XCLK and LED definitions with:

```cpp
#if defined(ESP32S3_CAM_TARGET)
#define CAM_XCLK_HZ 10000000
#define LED_PIN -1
#else
#define CAM_XCLK_HZ 20000000
#define LED_PIN 4
#endif
```

- [ ] **Step 3: Compile LED initialization out of the ESP32-S3 build**

Change the start of `setup()` in `src/main.cpp` to:

```cpp
void setup() {
#if LED_PIN >= 0
  digitalWrite(LED_PIN, LOW);
  pinMode(LED_PIN, OUTPUT);
#endif
```

- [ ] **Step 4: Make PSRAM capacity logging exact and readable**

Replace the integer-truncating PSRAM log in `src/main.cpp` with:

```cpp
  if (psramFound()) {
    const uint32_t psramBytes = ESP.getPsramSize();
    const uint32_t psramMiB =
        (psramBytes + (1024U * 1024U - 1U)) / (1024U * 1024U);
    Serial.printf("[HW] PSRAM: %u bytes (%u MB)\n", psramBytes, psramMiB);
  } else {
```

- [ ] **Step 5: Verify board selection and GPIO4 safety statically**

Run:

```powershell
rg -n -C 3 "ESP32S3_CAM_TARGET|CAMERA_MODEL_ESP32S3_EYE|CAM_XCLK_HZ|LED_PIN|#if LED_PIN" src/config.h src/main.cpp
rg -n -A 22 "CAMERA_MODEL_ESP32S3_EYE" include/camera_pins.h
```

Expected: S3 selects the verified pins and 10 MHz clock; its LED value is -1; all LED GPIO calls are inside `#if LED_PIN >= 0`.

### Task 3: Build, flash, and validate both targets

**Files:**
- Build artifact: `.pio/build/esp32cam/firmware.bin`
- Build artifact: `.pio/build/esp32s3cam/firmware.bin`
- Verification artifact: `.pio/com7_capture.jpg`

**Interfaces:**
- Consumes: the two PlatformIO environments and board-safe application configuration.
- Produces: a validated COM7 ESP32-S3 deployment while leaving COM3 untouched.

- [ ] **Step 1: Build the retained COM3 target**

Run:

```powershell
C:\Users\Lodge\.platformio\penv\Scripts\pio.exe run -e esp32cam
```

Expected: `SUCCESS`; this verifies the original target remains compilable but performs no upload.

- [ ] **Step 2: Build the new COM7 target**

Run:

```powershell
C:\Users\Lodge\.platformio\penv\Scripts\pio.exe run -e esp32s3cam
```

Expected: `SUCCESS`; output identifies ESP32-S3, 8 MB flash configuration, and PSRAM-enabled compilation.

- [ ] **Step 3: Confirm serial-port identity before writing**

Run:

```powershell
C:\Users\Lodge\.platformio\penv\Scripts\pio.exe device list
```

Expected: COM7 is present. The upload command in the next step names COM7 explicitly and never names COM3.

- [ ] **Step 4: Upload only the ESP32-S3 environment to COM7**

Run:

```powershell
C:\Users\Lodge\.platformio\penv\Scripts\pio.exe run -e esp32s3cam --target upload --upload-port COM7
```

Expected: all written regions pass hash verification and the board resets once after upload.

- [ ] **Step 5: Capture COM7 boot output**

Open COM7 at 115200 baud, reset the board once, and capture at least 20 seconds of output.

Expected output includes:

```text
[HW] PSRAM: 8388608 bytes (8 MB)
[CAM] Sensor PID: 0x0026
[WIFI] ... DHCP IP: <router-assigned address>
[READY]
```

Expected: no repeating `Software reset`, panic, watchdog, or reboot sequence.

- [ ] **Step 6: Validate the HTTP status and rotated capture**

Use the DHCP address printed by COM7 rather than a hard-coded IP:

```powershell
Invoke-RestMethod -Uri "http://<COM7-DHCP-IP>/status"
Invoke-WebRequest -Uri "http://<COM7-DHCP-IP>/capture" -OutFile ".pio/com7_capture.jpg"
```

Expected: status reports `wifi=true`, `camera=true`, and `server=true`; the capture response is JPEG. Inspect the JPEG dimensions with an available image decoder and expect width 768, height 1024.

- [ ] **Step 7: Review the final diff and preserve unrelated work**

Run:

```powershell
git diff --check
git diff -- platformio.ini src/config.h src/main.cpp
git status --short
```

Expected: migration changes are limited to the new environment and board-safe configuration/logging; pre-existing unrelated dirty files remain unmodified by this migration.
