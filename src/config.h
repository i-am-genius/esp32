/**
 * @file config.h
 * @brief ESP32-CAM 项目全局配置
 *
 * 包含 WiFi 凭证、摄像头型号选择及参数定义。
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
// IP、网关、DNS 均由路由器 DHCP 自动分配
// ===========================
const char *const WIFI_SSID = "NaHS";
const char *const WIFI_PASSWORD = "123456789";

// ===========================
// 摄像头参数
// ===========================
#define CAM_FRAME_SIZE FRAMESIZE_SVGA // 800×600，旋转后 600×800
#define CAM_JPEG_QUALITY 12          // 0-63，越小越清晰
#define CAM_XCLK_HZ 16000000         // 16 MHz

// ===========================
// LED 指示灯（Ai-Thinker ESP32-CAM 闪光灯 = GPIO4）
// ===========================
#define LED_PIN 4
