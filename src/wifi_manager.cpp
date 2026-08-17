/**
 * @file wifi_manager.cpp
 * @brief WiFi 连接实现（扫描 + 静态 IP）
 */

#include "wifi_manager.h"
#include "config.h"
#include <WiFi.h>

// 外部全局变量（定义在 main.cpp）
extern bool   wifiConnected;
extern String localIp;

// ===========================
// WiFi 连接（带网络扫描 + 静态 IP）
// ===========================
void connectWiFi() {
  // 扫描可用网络，辅助排查信号问题
  Serial.println("[WIFI] 扫描附近网络...");
  int n = WiFi.scanNetworks();
  Serial.printf("[WIFI] 发现 %d 个网络:\n", n);

  bool targetFound = false;
  for (int i = 0; i < n; i++) {
    String ssid = WiFi.SSID(i);
    int    rssi = WiFi.RSSI(i);
    Serial.printf("  [%d] %s (RSSI: %d dBm, %s)\n",
                  i + 1, ssid.c_str(), rssi,
                  WiFi.encryptionType(i) == WIFI_AUTH_OPEN ? "OPEN" : "ENC");
    // 支持部分匹配（处理系统语言不同导致的 SSID 编码差异）
    if (ssid == WIFI_SSID ||
        ssid.indexOf(WIFI_SSID) >= 0 ||
        String(WIFI_SSID).indexOf(ssid) >= 0) {
      targetFound = true;
    }
  }
  WiFi.scanDelete();

  if (!targetFound) {
    Serial.printf("[WIFI] *** 未找到目标 SSID: '%s' ***\n", WIFI_SSID);
    Serial.println("[WIFI] 尝试直接连接...");
  } else {
    Serial.printf("[WIFI] 找到目标 SSID，开始连接: %s ...\n", WIFI_SSID);
  }

  WiFi.mode(WIFI_STA);
  WiFi.setSleep(false);

  // 固定静态 IP（ESP8266 侧 ESP32_CAM_HOST 写死为 172.20.10.4）
  if (!WiFi.config(CAM_LOCAL_IP, CAM_GATEWAY, CAM_SUBNET, CAM_DNS1, CAM_DNS2)) {
    Serial.println("[WIFI] *** 静态 IP 配置失败，将使用 DHCP ***");
  } else {
    Serial.printf("[WIFI] 静态 IP: %s，网关: %s\n",
                  CAM_LOCAL_IP.toString().c_str(),
                  CAM_GATEWAY.toString().c_str());
  }

  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

  int attempts = 0;
  while (WiFi.status() != WL_CONNECTED && attempts < 40) {
    delay(500);
    Serial.print(".");
    attempts++;
  }
  Serial.println();

  if (WiFi.status() == WL_CONNECTED) {
    wifiConnected = true;
    localIp = WiFi.localIP().toString();
    Serial.printf("[WIFI] 已连接，IP: %s，RSSI: %d dBm\n",
                  localIp.c_str(), WiFi.RSSI());
  } else {
    wifiConnected = false;
    Serial.println("[WIFI] 连接超时，请检查 SSID / 密码！");
  }
}
