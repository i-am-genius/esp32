# ESP32-CAM Dual Quality Profile Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Keep the MJPEG preview responsive at SVGA while capturing and uploading truly rotated XGA still images.

**Architecture:** Allocate camera buffers for XGA during initialization, then run the sensor in an SVGA streaming profile. Still capture temporarily switches to the XGA profile, rotates decoded RGB565 pixels in PSRAM, restores the streaming profile on every success or failure path, and returns the encoded JPEG through the existing interfaces.

**Tech Stack:** PlatformIO, Arduino ESP32, esp32-camera, `img_converters.h`, ESP32 PSRAM

## Global Constraints

- Do not crop or change the field of view.
- Keep the LED disabled and preserve Wi-Fi, DHCP, HTTP routes, upload settings, and serial commands.
- Keep browser-side rotation for preview and pixel-level 90° counterclockwise rotation for still images.
- Do not create a separate test project; use compile-time mapping checks, a PlatformIO build, and firmware upload.

---

### Task 1: Add stream and still camera profiles

**Files:**
- Modify: `src/config.h`
- Modify: `src/camera.cpp`

**Interfaces:**
- Consumes: existing esp32-camera `sensor_t` setters
- Produces: unchanged public camera API

- [ ] Define XGA/quality 8 for still capture and SVGA/quality 12 for streaming.
- [ ] Initialize buffers at XGA and switch the sensor to SVGA after detection.
- [ ] Switch to XGA before still capture and restore SVGA on every exit path.

### Task 2: Make XGA rotation fit PSRAM

**Files:**
- Modify: `src/camera.cpp`
- Modify: `src/camera.h`

**Interfaces:**
- Consumes: `jpg2rgb565(...)`, `fmt2jpg(...)`
- Produces: unchanged `rotateJPEG90CCW(...)`

- [ ] Express rotation mapping in pixels and retain four compile-time corner assertions.
- [ ] Decode, rotate, and encode as RGB565 using two bytes per pixel.
- [ ] Update the memory documentation to approximately 3 MiB for XGA.

### Task 3: Build and upload

**Files:**
- Verify: all modified firmware sources

- [ ] Run `C:\Users\Lodge\.platformio\penv\Scripts\pio.exe run` and require `SUCCESS`.
- [ ] Run `C:\Users\Lodge\.platformio\penv\Scripts\pio.exe run --target upload --upload-port COM3` and require verified flash plus `SUCCESS`.
