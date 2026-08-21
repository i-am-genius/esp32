# COM7 Camera Pin Probe Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Identify COM7's OV2640 pin mapping by safely testing four known ESP32-S3 camera-board profiles.

**Architecture:** Replace the temporary recovery application's source with a deterministic camera probe. Each allowlisted profile is initialized at QVGA/JPEG with one DRAM framebuffer; success requires sensor PID `0x26` and a captured JPEG beginning with `FF D8`, and the final result repeats over UART.

**Tech Stack:** PlatformIO, Arduino ESP32-S3, esp32-camera, UART0

## Global Constraints

- Operate only on COM7 and preserve COM3.
- Test only XIAO ESP32-S3, ESP32-S3 CAM LCD, ESP32-S3-EYE/Freenove, and DFRobot S3 profiles.
- Use QVGA, JPEG, one DRAM framebuffer, and 10MHz XCLK.
- Do not enable PSRAM, Wi-Fi, LEDs, or unknown GPIO combinations.
- Restore the stable recovery firmware if the probe enters a reset loop.

---

### Task 1: Implement and build the allowlisted probe

**Files:**
- Modify: `.pio/com7_recovery/src/main.cpp`

**Interfaces:**
- Consumes: four `CameraPins` records and esp32-camera APIs
- Produces: `PROBE_RESULT MATCH <profile>` or `PROBE_RESULT NO_MATCH` repeated over UART0

- [ ] Define the four official camera pin records with D0 through D7 in driver order.
- [ ] Initialize each record at QVGA/JPEG, verify PID `0x26`, capture a frame, and validate JPEG `FF D8`.
- [ ] Deinitialize failed profiles and stop on the first fully verified match.
- [ ] Build the temporary ESP32-S3 project and require `SUCCESS`.

### Task 2: Upload and observe COM7

**Files:**
- Use: `.pio/com7_recovery/.pio/build/esp32s3_recovery/*`

**Interfaces:**
- Consumes: COM7 ROM downloader
- Produces: verified probe firmware and serial evidence

- [ ] Upload only to COM7 and require successful hash verification.
- [ ] Read UART0 without toggling reset for at least 12 seconds.
- [ ] Report every attempted profile, initialization error, PID, and JPEG validation result.
- [ ] If reset-loop records appear, immediately rebuild and restore the prior minimal recovery source.
- [ ] Confirm COM3 and COM7 remain enumerated.
