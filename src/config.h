/**
 * @file config.h
 * @brief ESP32-CAM 项目全局配置
 *
 * 包含 WiFi 凭证、静态 IP、摄像头型号选择、参数及 LED 宏定义。
 * 修改此文件来适配不同的部署环境，不建议将密码提交到版本库。
 */

#pragma once

#include <Arduino.h>

// ===========================
// 摄像头型号选择
// 取消注释对应的板卡，或在 platformio.ini build_flags 中定义
// ===========================
#define CAMERA_MODEL_AI_THINKER // Ai-Thinker ESP32-CAM (当前使用)
// #define CAMERA_MODEL_WROVER_KIT
// #define CAMERA_MODEL_ESP_EYE
// #define CAMERA_MODEL_M5STACK_PSRAM
// #define CAMERA_MODEL_XIAO_ESP32S3

// 引入引脚定义（必须在型号宏之后）
#include "camera_pins.h"

// ===========================
// WiFi 配置
// 固定静态 IP 172.20.10.4，与 ESP8266 侧 ESP32_CAM_HOST 保持一致
// ===========================
const char *WIFI_SSID = "somebody的iPhone";
const char *WIFI_PASSWORD = "20040000";

// 静态 IP 配置（iPhone 热点网段: 网关 172.20.10.1, 掩码 /28）
const IPAddress CAM_LOCAL_IP(172, 20, 10, 4);
const IPAddress CAM_GATEWAY(172, 20, 10, 1);
const IPAddress CAM_SUBNET(255, 255, 255, 240);
const IPAddress CAM_DNS1(172, 20, 10, 1);
const IPAddress CAM_DNS2(8, 8, 8, 8);

// ===========================
// 摄像头参数
// ===========================
#define CAM_FRAME_SIZE FRAMESIZE_VGA // 640×480
#define CAM_JPEG_QUALITY 12          // 0-63，越小越清晰
#define CAM_XCLK_HZ 16000000         // 16 MHz

// ===========================
// LED 指示灯（Ai-Thinker ESP32-CAM 闪光灯 = GPIO4）
// ===========================
#define LED_PIN 4
#define LED_ON() digitalWrite(LED_PIN, HIGH)
#define LED_OFF() digitalWrite(LED_PIN, LOW)
