/**
 * @file wifi_manager.h
 * @brief WiFi 连接管理接口
 *
 * 封装 WiFi 扫描、静态 IP 配置与连接流程。
 * 使用固定静态 IP（172.20.10.4），与 ESP8266 侧 ESP32_CAM_HOST 保持一致。
 */

#pragma once

/**
 * @brief 扫描附近网络并连接目标 AP（配置静态 IP）。
 *
 * 连接超时约 20 秒（40 次 × 500ms）。
 * 成功后更新全局变量 wifiConnected 和 localIp。
 */
void connectWiFi();
