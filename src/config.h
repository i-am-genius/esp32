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
#if defined(ESP32S3_CAM_TARGET)
#define CAMERA_MODEL_ESP32S3_EYE
#else
#define CAMERA_MODEL_AI_THINKER
#endif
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
const char *const WIFI_SSID = "somebody的iPhone";
const char *const WIFI_PASSWORD = "20040000";

// ===========================
// 摄像头参数
// ===========================
#if defined(ESP32S3_CAM_TARGET)
#define CAM_CAPTURE_FRAME_SIZE FRAMESIZE_SXGA // 1280×1024，旋转后 1024×1280
#else
#define CAM_CAPTURE_FRAME_SIZE FRAMESIZE_XGA  // 1024×768，旋转后 768×1024
#endif
#define CAM_CAPTURE_JPEG_QUALITY 8           // 拍照质量，0-63，越小越清晰
#define CAM_STREAM_FRAME_SIZE FRAMESIZE_SVGA // 800×600，不裁剪
#define CAM_STREAM_JPEG_QUALITY 12           // 预览压缩率，兼顾细节与带宽
#if defined(ESP32S3_CAM_TARGET)
#define CAM_XCLK_HZ 10000000                  // ESP32-S3 实机验证使用 10 MHz
#else
#define CAM_XCLK_HZ 20000000                  // Ai-Thinker 使用 20 MHz
#endif

// ===========================
// LED 指示灯（Ai-Thinker ESP32-CAM 闪光灯 = GPIO4）
// ===========================
#if defined(ESP32S3_CAM_TARGET)
#define LED_PIN -1 // GPIO4 是摄像头 SIOD，不能作为 LED 使用
#else
#define LED_PIN 4
#endif
