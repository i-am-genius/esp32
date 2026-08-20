# DHCP Network Configuration Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Remove firmware-level static network configuration and report the DHCP-assigned address through the serial log after every successful connection.

**Architecture:** `wifi_manager.cpp` keeps the existing STA connection flow but calls `WiFi.begin()` without `WiFi.config()`, allowing the access point DHCP server to provide all network settings. Configuration constants and misleading fixed-address documentation are removed, while `localIp` remains the runtime source used by the web UI.

**Tech Stack:** PlatformIO, Arduino ESP32 WiFi library, PowerShell source-invariant test.

## Global Constraints

- Do not add mDNS or another discovery protocol.
- Keep SSID, password, camera behavior, LED behavior, upload behavior, and HTTP routes unchanged.
- Print the DHCP-assigned IP and gateway at initial connection and after reconnection.
- Remove the old static IP, gateway, subnet, and DNS configuration from production source.
- Preserve all previously completed rotation and MJPEG behavior.

---

### Task 1: Replace Static Networking with DHCP

**Files:**
- Create: `test/verify_dhcp_config.ps1`
- Modify: `src/config.h`
- Modify: `src/wifi_manager.cpp`
- Modify: `src/wifi_manager.h`
- Modify: `src/main.cpp`
- Modify: `platformio.ini`
- Modify: `README.md`
- Modify: `docs/superpowers/plans/2026-08-20-camera-rotation-led-stream.md`

**Interfaces:**
- Consumes: `WIFI_SSID` and `WIFI_PASSWORD` from `src/config.h`.
- Produces: `connectWiFi()` using DHCP and updating `localIp` from `WiFi.localIP()`.
- Produces: serial lines containing the assigned IP, gateway, and RSSI.

- [ ] **Step 1: Write the failing static-network invariant test**

Create `test/verify_dhcp_config.ps1`:

```powershell
$ErrorActionPreference = 'Stop'

$paths = @(
  "$PSScriptRoot\..\src",
  "$PSScriptRoot\..\platformio.ini",
  "$PSScriptRoot\..\README.md",
  "$PSScriptRoot\..\docs\superpowers\plans\2026-08-20-camera-rotation-led-stream.md"
)
$text = ($paths | ForEach-Object {
  if (Test-Path -LiteralPath $_ -PathType Container) {
    Get-ChildItem -LiteralPath $_ -File -Filter '*.cpp' |
      ForEach-Object { Get-Content -Raw -LiteralPath $_.FullName }
    Get-ChildItem -LiteralPath $_ -File -Filter '*.h' |
      ForEach-Object { Get-Content -Raw -LiteralPath $_.FullName }
  } else {
    Get-Content -Raw -LiteralPath $_
  }
}) -join "`n"

$forbiddenPatterns = @(
  'WiFi\.config\s*\(',
  'CAM_LOCAL_IP',
  'CAM_GATEWAY',
  'CAM_SUBNET',
  'CAM_DNS[12]',
  '172\.20\.10\.4'
)

foreach ($pattern in $forbiddenPatterns) {
  if ($text -match $pattern) {
    throw "Static network configuration remains: $pattern"
  }
}

'PASS: firmware and user documentation use DHCP.'
```

- [ ] **Step 2: Run the invariant test and confirm RED**

Run: `powershell -NoProfile -ExecutionPolicy Bypass -File test\verify_dhcp_config.ps1`

Expected: FAIL with `Static network configuration remains`.

- [ ] **Step 3: Remove static constants and use DHCP**

Delete `CAM_LOCAL_IP`, `CAM_GATEWAY`, `CAM_SUBNET`, `CAM_DNS1`, and `CAM_DNS2` from `src/config.h`. Replace the static-IP block in `connectWiFi()` with:

```cpp
Serial.println("[WIFI] 网络配置: DHCP");
WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
```

On initial connection, report runtime values:

```cpp
wifiConnected = true;
localIp = WiFi.localIP().toString();
String gateway = WiFi.gatewayIP().toString();
Serial.printf("[WIFI] 已连接，DHCP IP: %s，网关: %s，RSSI: %d dBm\n",
              localIp.c_str(), gateway.c_str(), WiFi.RSSI());
```

In the reconnection-success branch of `src/main.cpp`, likewise refresh `localIp`, create `gateway` from `WiFi.gatewayIP()`, and print both values plus RSSI.

- [ ] **Step 4: Remove misleading fixed-address documentation**

Update `src/config.h`, `src/wifi_manager.cpp`, `src/wifi_manager.h`, and `platformio.ini` comments to say DHCP. In `README.md`:

- Replace the fixed-address architecture bullet with instructions to read the assigned address from the 115200-baud serial log.
- Change project structure descriptions from static IP to DHCP.
- Add `GET /stream` to the route table.
- Change the hardware line to state GPIO4 flash LED is disabled.
- Remove `CAM_LOCAL_IP` from the configuration example.

In `docs/superpowers/plans/2026-08-20-camera-rotation-led-stream.md`, replace the hardcoded acceptance URL with `http://<串口输出的IP>/`.

- [ ] **Step 5: Run tests and the complete build**

Run: `powershell -NoProfile -ExecutionPolicy Bypass -File test\verify_dhcp_config.ps1`

Expected: `PASS: firmware and user documentation use DHCP.`

Run: `powershell -NoProfile -ExecutionPolicy Bypass -File test\verify_no_led_high.ps1`

Expected: `PASS: GPIO4 has no HIGH path.`

Run: `powershell -NoProfile -ExecutionPolicy Bypass -File test\verify_stream_contract.ps1`

Expected: `PASS: MJPEG stream route and preview are present.`

Run: `C:\Users\Lodge\.platformio\penv\Scripts\pio.exe run`

Expected: SUCCESS and `.pio\build\esp32cam\firmware.bin`.

- [ ] **Step 6: Commit**

```powershell
git add -- test/verify_dhcp_config.ps1 src/config.h src/wifi_manager.cpp src/wifi_manager.h src/main.cpp platformio.ini README.md docs/superpowers/plans/2026-08-20-camera-rotation-led-stream.md
git commit -m "fix: obtain ESP32-CAM network settings with DHCP"
```
