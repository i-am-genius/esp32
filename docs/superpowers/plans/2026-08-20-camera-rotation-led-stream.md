# Camera Rotation, Disabled LED, and MJPEG Preview Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Safely rotate every captured JPEG frame 90° counterclockwise, keep GPIO4 off, and expose an exclusive rotated MJPEG preview at `/stream`.

**Architecture:** `camera.cpp` owns all raw camera frames internally and exposes only generated rotated frames. A shared compile-time index helper defines the CCW mapping and is guarded by static assertions. The existing synchronous `WebServer` serves an exclusive MJPEG loop, which intentionally blocks other HTTP routes until the client disconnects.

**Tech Stack:** PlatformIO, Arduino ESP32 2.0.17, esp32-camera, Arduino `WebServer`, `WiFiClient`, C++11 compile-time assertions.

## Global Constraints

- Every still image and MJPEG frame must contain pixels rotated 90° counterclockwise.
- Rotated VGA output dimensions must be 480×640.
- GPIO4 must remain LOW after application startup; no startup blink, heartbeat, or capture illumination.
- `/stream` may exclusively block `/cmd`, `/capture`, and `/upload` until the stream client disconnects.
- Preserve the independent `config.h` multiple-definition fix.
- Do not modify Wi-Fi settings, upload protocol, existing route semantics, or camera initialization parameters.

---

### Task 1: Correct Rotation and Frame Ownership

**Files:**
- Modify: `src/camera.cpp`
- Modify: `src/camera.h`

**Interfaces:**
- Produces: `camera_fb_t* takePhoto()` for stale-frame-refreshed still capture.
- Produces: `camera_fb_t* takeStreamPhoto()` for direct stream capture.
- Produces: `void releasePhoto(camera_fb_t* fb)` for generated rotated frames only.
- Produces: `uint8_t* rotateJPEG90CCW(const uint8_t*, size_t, uint16_t, uint16_t, size_t*)`.

- [ ] **Step 1: Add compile-time failing checks for the desired mapping**

Add near the top of `src/camera.cpp`, before defining `rotatedRgbIndex90CCW`:

```cpp
static_assert(rotatedRgbIndex90CCW(0, 0, 3, 2) == 12,
              "top-left must move to bottom-left");
static_assert(rotatedRgbIndex90CCW(2, 0, 3, 2) == 0,
              "top-right must move to top-left");
static_assert(rotatedRgbIndex90CCW(0, 1, 3, 2) == 15,
              "bottom-left must move to bottom-right");
static_assert(rotatedRgbIndex90CCW(2, 1, 3, 2) == 3,
              "bottom-right must move to top-right");
```

- [ ] **Step 2: Run the build and confirm RED**

Run: `C:\Users\Lodge\.platformio\penv\Scripts\pio.exe run`

Expected: FAIL because `rotatedRgbIndex90CCW` is not declared.

- [ ] **Step 3: Implement the mapping helper and safe capture ownership**

Define the helper before the assertions and use it in the RGB loop:

```cpp
constexpr size_t rotatedRgbIndex90CCW(size_t oldX, size_t oldY,
                                      size_t oldWidth, size_t oldHeight) {
  return ((oldWidth - 1U - oldX) * oldHeight + oldY) * 3U;
}
```

Add a single generated-frame owner and a shared capture function:

```cpp
namespace {
constexpr uint8_t ROTATED_JPEG_QUALITY = 80;
camera_fb_t* generatedFrame = nullptr;

camera_fb_t* captureRotatedPhoto(bool discardStaleFrames) {
  if (generatedFrame != nullptr) {
    Serial.println("[CAM] 上一张旋转帧尚未释放");
    return nullptr;
  }

  if (discardStaleFrames) {
    for (int i = 0; i < 3; ++i) {
      camera_fb_t* stale = esp_camera_fb_get();
      if (stale) esp_camera_fb_return(stale);
      delay(50);
    }
  }

  camera_fb_t* source = esp_camera_fb_get();
  if (!source) return nullptr;

  const uint16_t oldWidth = source->width;
  const uint16_t oldHeight = source->height;
  size_t rotatedLength = 0;
  uint8_t* rotatedJpeg = rotateJPEG90CCW(
      source->buf, source->len, oldWidth, oldHeight, &rotatedLength);
  esp_camera_fb_return(source);

  if (!rotatedJpeg) return nullptr;

  camera_fb_t* result = static_cast<camera_fb_t*>(calloc(1, sizeof(camera_fb_t)));
  if (!result) {
    free(rotatedJpeg);
    return nullptr;
  }

  result->buf = rotatedJpeg;
  result->len = rotatedLength;
  result->width = oldHeight;
  result->height = oldWidth;
  result->format = PIXFORMAT_JPEG;
  generatedFrame = result;
  return result;
}
}  // namespace
```

Make `takePhoto()` call `captureRotatedPhoto(true)` and add:

```cpp
camera_fb_t* takeStreamPhoto() {
  return captureRotatedPhoto(false);
}
```

Replace address-based release logic with:

```cpp
void releasePhoto(camera_fb_t* fb) {
  if (!fb) return;
  if (fb != generatedFrame) {
    Serial.println("[CAM] 拒绝释放未知帧");
    return;
  }
  generatedFrame = nullptr;
  free(fb->buf);
  free(fb);
}
```

In `rotateJPEG90CCW`, reject null/zero/overflowing inputs, allocate both RGB buffers with `ps_malloc`, index with `size_t`, call `rotatedRgbIndex90CCW`, and pass `ROTATED_JPEG_QUALITY` to `fmt2jpg`. Return `nullptr` on every failure so no unrotated image escapes.

Declare `takeStreamPhoto()` in `src/camera.h` and update the ownership comments to state that successful calls return generated JPEG frames released only with `releasePhoto()`.

- [ ] **Step 4: Run the build and confirm GREEN**

Run: `C:\Users\Lodge\.platformio\penv\Scripts\pio.exe run`

Expected: SUCCESS, including all four static assertions.

- [ ] **Step 5: Commit the rotation fix**

```powershell
git add -- src/camera.cpp src/camera.h
git commit -m "fix: safely rotate camera frames counterclockwise"
```

### Task 2: Keep GPIO4 LED Disabled

**Files:**
- Create: `test/verify_no_led_high.ps1`
- Modify: `src/config.h`
- Modify: `src/main.cpp`
- Modify: `src/http_upload.cpp`

**Interfaces:**
- Consumes: `LED_PIN` as GPIO4.
- Produces: A startup path that immediately drives GPIO4 LOW and never drives it HIGH.

- [ ] **Step 1: Write the failing source invariant test**

Create `test/verify_no_led_high.ps1`:

```powershell
$ErrorActionPreference = 'Stop'
$sourceFiles = Get-ChildItem -LiteralPath "$PSScriptRoot\..\src" -Filter '*.cpp'
$sourceText = ($sourceFiles | Get-Content -Raw) -join "`n"
$configText = Get-Content -Raw "$PSScriptRoot\..\src\config.h"

if ($sourceText -match 'LED_ON\s*\(' -or
    $sourceText -match 'digitalWrite\s*\(\s*LED_PIN\s*,\s*HIGH\s*\)' -or
    $configText -match '#define\s+LED_ON') {
  throw 'GPIO4 still has a runtime path that drives it HIGH.'
}

'PASS: GPIO4 has no HIGH path.'
```

- [ ] **Step 2: Run the invariant test and confirm RED**

Run: `powershell -ExecutionPolicy Bypass -File test\verify_no_led_high.ps1`

Expected: FAIL with `GPIO4 still has a runtime path that drives it HIGH.`

- [ ] **Step 3: Remove every LED illumination path**

In `src/main.cpp`, make the first statements in `setup()`:

```cpp
digitalWrite(LED_PIN, LOW);
pinMode(LED_PIN, OUTPUT);
```

Remove the later duplicate LED initialization, the three startup flashes, and the entire heartbeat block in `loop()`.

Remove `LED_ON()` and `LED_OFF()` calls from `src/http_upload.cpp`. Remove both macros from `src/config.h`, retaining only `#define LED_PIN 4`.

- [ ] **Step 4: Run the invariant test and firmware build**

Run: `powershell -ExecutionPolicy Bypass -File test\verify_no_led_high.ps1`

Expected: `PASS: GPIO4 has no HIGH path.`

Run: `C:\Users\Lodge\.platformio\penv\Scripts\pio.exe run`

Expected: SUCCESS.

- [ ] **Step 5: Commit the LED change**

```powershell
git add -- test/verify_no_led_high.ps1 src/config.h src/main.cpp src/http_upload.cpp
git commit -m "fix: keep ESP32-CAM flash LED disabled"
```

### Task 3: Add Exclusive Rotated MJPEG Preview

**Files:**
- Create: `test/verify_stream_contract.ps1`
- Modify: `src/web_server.cpp`

**Interfaces:**
- Consumes: `camera_fb_t* takeStreamPhoto()` and `void releasePhoto(camera_fb_t*)`.
- Produces: `GET /stream` with content type `multipart/x-mixed-replace; boundary=frame`.
- Produces: Homepage `<img src='/stream'>` preview.

- [ ] **Step 1: Write and run the failing stream contract test**

Create `test/verify_stream_contract.ps1`:

```powershell
$ErrorActionPreference = 'Stop'
$webServer = Get-Content -Raw "$PSScriptRoot\..\src\web_server.cpp"
$requiredPatterns = @(
  'server\.on\s*\(\s*"/stream"',
  'multipart/x-mixed-replace; boundary=frame',
  'takeStreamPhoto\s*\(',
  '<img src=''/stream'''
)

foreach ($pattern in $requiredPatterns) {
  if ($webServer -notmatch $pattern) {
    throw "Missing stream contract: $pattern"
  }
}

'PASS: MJPEG stream route and preview are present.'
```

Run: `powershell -ExecutionPolicy Bypass -File test\verify_stream_contract.ps1`

Expected: FAIL with `Missing stream contract` because `/stream` has not been implemented.

- [ ] **Step 2: Add the stream handler**

Implement a synchronous handler that writes headers directly to `server.client()`:

```cpp
static void handleStream() {
  WiFiClient client = server.client();
  client.print(
      "HTTP/1.1 200 OK\r\n"
      "Content-Type: multipart/x-mixed-replace; boundary=frame\r\n"
      "Cache-Control: no-cache\r\n"
      "Access-Control-Allow-Origin: *\r\n"
      "Connection: close\r\n\r\n");

  while (client.connected()) {
    camera_fb_t* fb = takeStreamPhoto();
    if (!fb) break;

    char header[96];
    int headerLength = snprintf(
        header, sizeof(header),
        "--frame\r\nContent-Type: image/jpeg\r\nContent-Length: %u\r\n\r\n",
        static_cast<unsigned>(fb->len));

    bool sent = headerLength > 0 &&
                static_cast<size_t>(headerLength) < sizeof(header) &&
                client.write(reinterpret_cast<const uint8_t*>(header),
                             static_cast<size_t>(headerLength)) ==
                    static_cast<size_t>(headerLength) &&
                client.write(fb->buf, fb->len) == fb->len &&
                client.write(reinterpret_cast<const uint8_t*>("\r\n"), 2) == 2;
    releasePhoto(fb);
    if (!sent) break;
    delay(1);
  }

  client.stop();
}
```

Register `server.on("/stream", HTTP_GET, handleStream);` before `server.begin()`.

- [ ] **Step 3: Add the frontend preview**

Add to the existing homepage HTML:

```html
<h3>实时预览（逆时针 90°）</h3>
<p>打开预览时，其他 HTTP 命令会暂停，关闭或离开页面后恢复。</p>
<img src='/stream' alt='ESP32-CAM 视频流' style='display:block;max-width:100%;height:auto;border:1px solid #555'>
```

Add `/stream` to the not-found route hint and startup serial output.

- [ ] **Step 4: Run contract checks and build**

Run: `powershell -ExecutionPolicy Bypass -File test\verify_no_led_high.ps1`

Expected: `PASS: GPIO4 has no HIGH path.`

Run: `powershell -ExecutionPolicy Bypass -File test\verify_stream_contract.ps1`

Expected: `PASS: MJPEG stream route and preview are present.`

Run: `C:\Users\Lodge\.platformio\penv\Scripts\pio.exe run`

Expected: SUCCESS and a generated `.pio\build\esp32cam\firmware.bin`.

Run: `rg -n "server\.on\(\"/stream\"|takeStreamPhoto|multipart/x-mixed-replace" src`

Expected: one stream route, the declared/defined capture API, and the MJPEG response content type.

- [ ] **Step 5: Perform hardware acceptance checks**

After flashing, read the DHCP address from the serial log, open `http://<串口输出的IP>/`, and confirm the page shows a 480×640 CCW-rotated stream. Close the page or stop the stream request, then confirm `/cmd?c=R`, `/capture`, and `/upload` respond again. Confirm GPIO4 never lights after `setup()` begins.

- [ ] **Step 6: Commit the stream preview**

```powershell
git add -- test/verify_stream_contract.ps1 src/web_server.cpp
git commit -m "feat: add rotated MJPEG camera preview"
```
