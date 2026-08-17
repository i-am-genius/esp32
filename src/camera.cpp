/**
 * @file camera.cpp
 * @brief 摄像头初始化与拍照实现
 */

#include "camera.h"
#include "config.h"
#include <Arduino.h>

// ===========================
// 摄像头初始化
// ===========================
bool initCamera() {
  camera_config_t config;
  config.ledc_channel   = LEDC_CHANNEL_0;
  config.ledc_timer     = LEDC_TIMER_0;
  config.pin_d0         = Y2_GPIO_NUM;
  config.pin_d1         = Y3_GPIO_NUM;
  config.pin_d2         = Y4_GPIO_NUM;
  config.pin_d3         = Y5_GPIO_NUM;
  config.pin_d4         = Y6_GPIO_NUM;
  config.pin_d5         = Y7_GPIO_NUM;
  config.pin_d6         = Y8_GPIO_NUM;
  config.pin_d7         = Y9_GPIO_NUM;
  config.pin_xclk       = XCLK_GPIO_NUM;
  config.pin_pclk       = PCLK_GPIO_NUM;
  config.pin_vsync      = VSYNC_GPIO_NUM;
  config.pin_href       = HREF_GPIO_NUM;
  config.pin_sccb_sda   = SIOD_GPIO_NUM;
  config.pin_sccb_scl   = SIOC_GPIO_NUM;
  config.pin_pwdn       = PWDN_GPIO_NUM;
  config.pin_reset      = RESET_GPIO_NUM;
  config.xclk_freq_hz   = CAM_XCLK_HZ;
  config.pixel_format   = PIXFORMAT_JPEG;
  config.grab_mode      = CAMERA_GRAB_LATEST;
  config.fb_location    = CAMERA_FB_IN_PSRAM;
  config.frame_size     = CAM_FRAME_SIZE;
  config.jpeg_quality   = CAM_JPEG_QUALITY;
  config.fb_count       = 2;

  // 无 PSRAM 时降级配置
  if (!psramFound()) {
    Serial.println("[CAM] 未检测到 PSRAM，降级到 QVGA + DRAM");
    config.frame_size  = FRAMESIZE_QVGA;
    config.fb_location = CAMERA_FB_IN_DRAM;
    config.fb_count    = 1;
  }

  esp_err_t err = esp_camera_init(&config);
  if (err != ESP_OK) {
    Serial.printf("[CAM] 初始化失败: 0x%x (%s)\n", err, esp_err_to_name(err));
    return false;
  }

  sensor_t* s = esp_camera_sensor_get();
  Serial.printf("[CAM] 传感器 PID: 0x%04X\n", s->id.PID);

  if (s->id.PID == OV3660_PID) {
    Serial.println("[CAM] 检测到: OV3660 (3MP)");
    s->set_vflip(s, 1);       // Ai-Thinker 板安装方向需要翻转
    s->set_brightness(s, 1);
    s->set_saturation(s, -2);
    s->set_whitebal(s, 1);
    s->set_aec2(s, 1);
  } else if (s->id.PID == OV2640_PID) {
    Serial.println("[CAM] 检测到: OV2640 (2MP)");
  }

  return true;
}

// ===========================
// 拍照
// ===========================
camera_fb_t* takePhoto() {
  // 丢弃旧帧，让 AEC/AWB 曝光更新
  for (int i = 0; i < 3; i++) {
    camera_fb_t* tmp = esp_camera_fb_get();
    if (tmp) esp_camera_fb_return(tmp);
    delay(50);
  }

  camera_fb_t* fb = esp_camera_fb_get();
  if (!fb) {
    Serial.println("[CAM] 拍照失败");
    return nullptr;
  }

  Serial.printf("[CAM] 拍照成功 %dx%d, %zu bytes\n",
                fb->width, fb->height, fb->len);
  return fb;
}
