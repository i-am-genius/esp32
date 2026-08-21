# COM7 ESP32-S3 Recovery Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Replace COM7's invalid nested-Bootloader flash contents with a stable ESP32-S3 serial diagnostic firmware.

**Architecture:** A temporary PlatformIO project targets `esp32-s3-devkitc-1` with 8MB Flash and DIO mode. The firmware avoids PSRAM, camera, Wi-Fi, and GPIO initialization; after a full COM7 erase it prints hardware information and a one-second heartbeat for stability verification.

**Tech Stack:** PlatformIO, Arduino ESP32, esptool, ESP32-S3 UART0

## Global Constraints

- Operate only on COM7; do not erase or upload to COM3.
- Use 8MB Flash and DIO mode.
- Do not initialize PSRAM, camera, Wi-Fi, or unknown GPIO.
- Require a successful build, verified flash writes, and at least 10 seconds without `RTC_SW_SYS_RST`.

---

### Task 1: Create and build the isolated recovery firmware

**Files:**
- Create: `.pio/com7_recovery/platformio.ini`
- Create: `.pio/com7_recovery/src/main.cpp`

**Interfaces:**
- Consumes: Arduino `ESP` hardware information and `esp_reset_reason()`
- Produces: UART0 startup diagnostics and `RECOVERY uptime_s=<n>` once per second

- [ ] Create an ESP32-S3 PlatformIO environment with 8MB Flash, DIO mode, 115200 baud, and no PSRAM flags.
- [ ] Implement setup diagnostics and a monotonic one-second heartbeat without GPIO access.
- [ ] Run `pio run --project-dir .pio/com7_recovery` and require `SUCCESS`.

### Task 2: Erase and upload only COM7

**Files:**
- Use: `.pio/com7_recovery/.pio/build/esp32s3_recovery/*`

**Interfaces:**
- Consumes: COM7 ROM download mode
- Produces: valid Bootloader, partition table, and recovery application

- [ ] Run `pio run --project-dir .pio/com7_recovery --target erase --upload-port COM7` and require erase success.
- [ ] Run `pio run --project-dir .pio/com7_recovery --target upload --upload-port COM7` and require hash verification plus `SUCCESS`.

### Task 3: Verify stable execution

**Files:**
- Read: COM7 UART0

**Interfaces:**
- Consumes: 115200-baud COM7 output without toggling RTS/DTR
- Produces: reset count and heartbeat count

- [ ] Read COM7 for 12 seconds without actively resetting it.
- [ ] Require at least 10 heartbeat lines with increasing `uptime_s` values and zero `RTC_SW_SYS_RST` records.
- [ ] Confirm COM3 remains enumerated and untouched.
