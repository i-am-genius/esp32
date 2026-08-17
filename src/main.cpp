/**
 * @file main.cpp
 * @brief ESP32-CAM 追光系统主程序入口（V3 — WiFi HTTP 命令版）
 *
 * 架构（与 ESP8266 侧 main.cpp 一致）：
 *   服务器 →(WebSocket)→ ESP8266 →(WiFi HTTP)→ ESP32-CAM →(HTTP)→ 服务器
 *
 * 支持三种触发方式：
 *   1. WiFi HTTP 命令 (/cmd?c=...)  — 对接 ESP8266（主要方式）
 *   2. 串口命令 (U/K/C/Z/T/S/R)    — USB 调试
 *   3. 本地 Web 调试页面            — 浏览器直接触发
 *
 * 模块分布：
 *   camera.cpp       — 摄像头初始化与拍照
 *   http_upload.cpp  — HTTP multipart 上传
 *   serial_cmd.cpp   — 串口命令解析
 *   wifi_manager.cpp — WiFi 连接与保活
 *   web_server.cpp   — 本地 HTTP 服务器路由
 *   config.h         — WiFi / IP / 摄像头参数配置
 */

#include "config.h"
#include "camera.h"
#include "http_upload.h"
#include "serial_cmd.h"
#include "wifi_manager.h"
#include "web_server.h"
#include <Arduino.h>
#include <WiFi.h>

// ===========================
// 全局变量定义
// （各模块通过 extern 声明引用）
// ===========================
bool    cameraReady   = false;
bool    wifiConnected = false;
bool    serverStarted = false;
bool    g_captureBusy = false;
String  localIp       = "";
String  deviceId      = "";

// 动态上传配置（由 HTTP /cmd 或串口命令设置）
String  g_uploadUrl   = "";
String  g_uploadToken = "";

// 可选元数据
String  g_zone    = "center";
String  g_trigger = "manual";

// 噪声字节计数（由 serial_cmd.cpp 维护）
uint32_t g_noiseCount = 0;

// ===========================
// setup
// ===========================
void setup() {
  Serial.begin(115200);
  Serial.setDebugOutput(true);
  delay(500);

  Serial.println("\n\n========================================");
  Serial.println("  ESP32-CAM 视界随光系统 V3 (WiFi HTTP)");
  Serial.println("  架构: 服务器 → 8266 →(WiFi HTTP)→ ESP32-CAM →(HTTP)→ 服务器");
  Serial.println("  命令: U<url>  K<token>  C(拍照)  Z<zone>  T<type>  S(停止)  R(状态)");
  Serial.println("========================================");
  Serial.flush();

  // LED 初始化
  pinMode(LED_PIN, OUTPUT);
  LED_OFF();

  // 设备 ID（基于 MAC 地址）
  uint64_t mac = ESP.getEfuseMac();
  deviceId = "CAM-" + String((uint32_t)(mac >> 32), HEX) + String((uint32_t)mac, HEX);
  deviceId.toUpperCase();
  Serial.printf("[BOOT] 设备 ID: %s\n", deviceId.c_str());
  Serial.flush();

  // PSRAM 检查
  if (psramFound()) {
    Serial.printf("[HW] PSRAM: %d MB\n", ESP.getPsramSize() / (1024 * 1024));
  } else {
    Serial.println("[HW] *** 未检测到 PSRAM！图像质量将降级 ***");
  }
  Serial.flush();

  // 摄像头初始化
  Serial.println("[BOOT] 初始化摄像头...");
  Serial.flush();
  cameraReady = initCamera();
  if (!cameraReady) {
    Serial.println("[CAM] 摄像头初始化失败，固件继续运行（无摄像头功能）");
  }
  Serial.flush();

  // WiFi 连接
  connectWiFi();

  // Web 服务器（WiFi 未连接时会在 loop 中补启动）
  startWebServer();

  // 启动指示：快闪 3 次
  for (int i = 0; i < 3; i++) {
    LED_ON();  delay(100);
    LED_OFF(); delay(100);
  }

  // 就绪摘要
  Serial.println("\n[READY] 等待指令...");
  Serial.printf("  摄像头: %s\n", cameraReady ? "就绪" : "未就绪");
  Serial.printf("  WiFi: %s，IP: %s\n",
                wifiConnected ? "已连接" : "未连接",
                localIp.length() > 0 ? localIp.c_str() : "(无)");
  Serial.println("  - HTTP /cmd : ESP8266 WiFi 命令");
  Serial.println("  - 串口      : U/K/C 命令（USB 调试）");
  if (wifiConnected) {
    Serial.println("  - 浏览器    : http://" + localIp + "/capture  预览");
    Serial.println("  - 浏览器    : http://" + localIp + "/  调试面板");
  }
}

// ===========================
// loop
// ===========================
void loop() {
  unsigned long now = millis();

  // WiFi 保活检测（每 10 秒）
  static unsigned long lastWifiCheck = 0;
  if (now - lastWifiCheck >= 10000UL) {
    lastWifiCheck = now;
    if (WiFi.status() != WL_CONNECTED) {
      wifiConnected = false;
      serverStarted = false;
      Serial.println("[WIFI] 断开，重连中...");
      WiFi.reconnect();
    } else {
      if (!wifiConnected) {
        wifiConnected = true;
        localIp = WiFi.localIP().toString();
        Serial.printf("[WIFI] 已重新连接，IP: %s，RSSI: %d dBm\n",
                      localIp.c_str(), WiFi.RSSI());
      }
    }
  }

  // WiFi 已连接但 Web 服务器未启动时，补启动
  if (wifiConnected && !serverStarted) {
    startWebServer();
  }

  // 处理 Web 请求
  handleWebServer();

  // 串口命令（USB 调试）
  pollSerial();

  // 心跳 LED（慢闪=待机，常亮=忙碌）
  static unsigned long lastLedToggle = 0;
  if (!g_captureBusy) {
    if (now - lastLedToggle >= 2000UL) {
      lastLedToggle = now;
      static bool ledState = false;
      ledState = !ledState;
      digitalWrite(LED_PIN, ledState ? HIGH : LOW);
    }
  }

  delay(5);  // yield to WiFi stack
}
