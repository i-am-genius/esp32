/**
 * @file wifi_manager.h
 * @brief WiFi 连接管理接口
 *
 * 封装 WiFi 扫描、DHCP 配置与连接流程。
 */

#pragma once

/**
 * @brief 扫描附近网络并通过 DHCP 连接目标 AP。
 *
 * 连接超时约 20 秒（40 次 × 500ms）。
 * 成功后更新全局变量 wifiConnected 和 localIp。
 */
void connectWiFi();
