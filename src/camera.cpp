/**
 * @file camera.cpp
 * @brief 摄像头初始化与拍照实现
 */

#include "camera.h"
#include "config.h"
#include <Arduino.h>
#include <img_converters.h>

constexpr size_t rotatedPixelIndex90CCW(size_t oldX, size_t oldY,
                                        size_t oldWidth, size_t oldHeight) {
  return (oldWidth - 1U - oldX) * oldHeight + oldY;
}

static_assert(rotatedPixelIndex90CCW(0, 0, 3, 2) == 4,
              "top-left must move to bottom-left");
static_assert(rotatedPixelIndex90CCW(2, 0, 3, 2) == 0,
              "top-right must move to top-left");
static_assert(rotatedPixelIndex90CCW(0, 1, 3, 2) == 5,
              "bottom-left must move to bottom-right");
static_assert(rotatedPixelIndex90CCW(2, 1, 3, 2) == 1,
              "bottom-right must move to top-right");

#if defined(ESP32S3_CAM_TARGET)
static_assert(CAM_CAPTURE_FRAME_SIZE == FRAMESIZE_SXGA,
              "ESP32-S3 capture profile must use SXGA");
#else
static_assert(CAM_CAPTURE_FRAME_SIZE == FRAMESIZE_XGA,
              "Ai-Thinker capture profile must remain XGA");
#endif

namespace {
constexpr uint8_t ROTATED_JPEG_QUALITY = 80;
camera_fb_t* generatedFrame = nullptr;
bool dualQualityProfilesEnabled = false;

bool applyCameraProfile(framesize_t frameSize, int jpegQuality) {
  sensor_t* sensor = esp_camera_sensor_get();
  if (!sensor) {
    Serial.println("[CAM] 无法获取传感器配置");
    return false;
  }

  int frameResult = sensor->set_framesize(sensor, frameSize);
  int qualityResult = sensor->set_quality(sensor, jpegQuality);
  if (frameResult != 0 || qualityResult != 0) {
    Serial.printf("[CAM] 切换配置失败: frame=%d, quality=%d\n",
                  frameResult, qualityResult);
    return false;
  }
  return true;
}

camera_fb_t* captureRotatedPhoto(bool discardStaleFrames) {
  if (generatedFrame != nullptr) {
    Serial.println("[CAM] 上一张旋转帧尚未释放");
    return nullptr;
  }

  if (discardStaleFrames) {
    for (int i = 0; i < 3; ++i) {
      camera_fb_t* stale = esp_camera_fb_get();
      if (stale) esp_camera_fb_return(stale);
      delay(50);
    }
  }

  camera_fb_t* source = esp_camera_fb_get();
  if (!source) {
    Serial.println("[CAM] 拍照失败");
    return nullptr;
  }

  if (source->format != PIXFORMAT_JPEG) {
    Serial.printf("[CAM] 不支持的源图像格式: %d\n", source->format);
    esp_camera_fb_return(source);
    return nullptr;
  }

  const uint16_t oldWidth = source->width;
  const uint16_t oldHeight = source->height;
  Serial.printf("[CAM] 拍照成功 %dx%d, %zu bytes\n",
                oldWidth, oldHeight, source->len);

  size_t rotatedLength = 0;
  uint8_t* rotatedJpeg = rotateJPEG90CCW(
      source->buf, source->len, oldWidth, oldHeight, &rotatedLength);
  esp_camera_fb_return(source);

  if (!rotatedJpeg) {
    Serial.println("[CAM] 旋转失败");
    return nullptr;
  }

  camera_fb_t* result =
      static_cast<camera_fb_t*>(calloc(1, sizeof(camera_fb_t)));
  if (!result) {
    Serial.println("[CAM] 分配旋转帧结构失败");
    free(rotatedJpeg);
    return nullptr;
  }

  result->buf = rotatedJpeg;
  result->len = rotatedLength;
  result->width = oldHeight;
  result->height = oldWidth;
  result->format = PIXFORMAT_JPEG;
  generatedFrame = result;

  Serial.printf("[CAM] 旋转完成 %dx%d → %dx%d, %zu bytes\n",
                oldWidth, oldHeight, result->width, result->height,
                rotatedLength);
  return result;
}
}  // namespace

// ===========================
// 摄像头初始化
// ===========================
bool initCamera() {
  dualQualityProfilesEnabled = psramFound();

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
  config.grab_mode      = CAMERA_GRAB_WHEN_EMPTY;
  config.fb_location    = CAMERA_FB_IN_PSRAM;
  config.frame_size     = CAM_CAPTURE_FRAME_SIZE;
  config.jpeg_quality   = CAM_CAPTURE_JPEG_QUALITY;
  config.fb_count       = 1;

  // 无 PSRAM 时降级配置
  if (!dualQualityProfilesEnabled) {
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
    s->set_brightness(s, 0);
    s->set_saturation(s, 0);
    s->set_whitebal(s, 1);
    s->set_aec2(s, 1);
  } else if (s->id.PID == OV2640_PID) {
    Serial.println("[CAM] 检测到: OV2640 (2MP)");
  }
  s->set_sharpness(s, 1);
  s->set_ae_level(s, 0);

  if (dualQualityProfilesEnabled &&
      !applyCameraProfile(CAM_STREAM_FRAME_SIZE, CAM_STREAM_JPEG_QUALITY)) {
    Serial.println("[CAM] 无法启用视频预览配置");
    return false;
  }

  return true;
}

// ===========================
// 拍照（自动旋转 90° CCW）
// ===========================
camera_fb_t* takePhoto() {
  if (!dualQualityProfilesEnabled) {
    return captureRotatedPhoto(true);
  }

  if (!applyCameraProfile(CAM_CAPTURE_FRAME_SIZE,
                          CAM_CAPTURE_JPEG_QUALITY)) {
    applyCameraProfile(CAM_STREAM_FRAME_SIZE, CAM_STREAM_JPEG_QUALITY);
    return nullptr;
  }

  delay(100);
  camera_fb_t* result = captureRotatedPhoto(true);

  if (!applyCameraProfile(CAM_STREAM_FRAME_SIZE, CAM_STREAM_JPEG_QUALITY)) {
    Serial.println("[CAM] 恢复视频预览配置失败");
  }
  return result;
}

camera_fb_t* takeStreamPhoto() {
  camera_fb_t* frame = esp_camera_fb_get();
  if (!frame) {
    Serial.println("[CAM] 视频流取帧失败");
  }
  return frame;
}

void releaseStreamPhoto(camera_fb_t* fb) {
  if (fb) esp_camera_fb_return(fb);
}

// ===========================
// 释放帧缓冲区（自动判断来源）
// ===========================
void releasePhoto(camera_fb_t* fb) {
  if (!fb) return;
  if (fb != generatedFrame) {
    Serial.println("[CAM] 拒绝释放未知帧");
    return;
  }

  generatedFrame = nullptr;
  free(fb->buf);
  free(fb);
}

// ===========================
// JPEG 逆时针旋转 90°
// ===========================
uint8_t* rotateJPEG90CCW(const uint8_t* jpgData, size_t jpgLen,
                         uint16_t width, uint16_t height, size_t* outLen) {
  if (outLen) *outLen = 0;
  if (!jpgData || jpgLen == 0 || !outLen || width == 0 || height == 0) {
    Serial.println("[CAM] 无效的旋转参数");
    return nullptr;
  }

  if (static_cast<size_t>(width) > SIZE_MAX / static_cast<size_t>(height)) {
    Serial.println("[CAM] 图像尺寸溢出");
    return nullptr;
  }

  size_t pixelCount = static_cast<size_t>(width) * height;
  if (pixelCount > SIZE_MAX / 2U) {
    Serial.println("[CAM] RGB 缓冲区尺寸溢出");
    return nullptr;
  }

  // 1. 在 PSRAM 中分配 RGB565 缓冲区
  size_t rgbLen = pixelCount * 2U;
  uint8_t* rgbBuf = (uint8_t*)ps_malloc(rgbLen);
  if (!rgbBuf) {
    Serial.printf("[CAM] RGB 缓冲区分配失败 (%zu bytes)\n", rgbLen);
    return nullptr;
  }

  // 2. 解码 JPEG → RGB565
  if (!jpg2rgb565(jpgData, jpgLen, rgbBuf, JPG_SCALE_NONE)) {
    Serial.println("[CAM] JPEG 解码失败");
    free(rgbBuf);
    return nullptr;
  }

  // 3. 旋转像素（逆时针 90°）
  //    src(W×H) → dst(H×W)
  //    dst[y*(H*3) + x*3 + c] = src[(W-1-x)*(W*3) + y*3 + c]
  uint16_t newW = height;
  uint16_t newH = width;
  size_t rotRgbLen = rgbLen;
  uint8_t* rotRgb = (uint8_t*)ps_malloc(rotRgbLen);
  if (!rotRgb) {
    Serial.printf("[CAM] 旋转缓冲区分配失败 (%zu bytes)\n", rotRgbLen);
    free(rgbBuf);
    return nullptr;
  }

  for (size_t oldY = 0; oldY < height; ++oldY) {
    for (size_t oldX = 0; oldX < width; ++oldX) {
      size_t srcIdx = (oldY * width + oldX) * 2U;
      size_t dstIdx =
          rotatedPixelIndex90CCW(oldX, oldY, width, height) * 2U;
      rotRgb[dstIdx]     = rgbBuf[srcIdx];
      rotRgb[dstIdx + 1] = rgbBuf[srcIdx + 1];
    }
  }
  free(rgbBuf);
  rgbBuf = nullptr;

  // 4. 重新编码为 JPEG
  uint8_t* jpgOut = nullptr;
  size_t jpgOutLen = 0;
  if (!fmt2jpg(rotRgb, rotRgbLen, newW, newH, PIXFORMAT_RGB565,
               ROTATED_JPEG_QUALITY, &jpgOut, &jpgOutLen)) {
    Serial.println("[CAM] JPEG 重编码失败");
    free(rotRgb);
    return nullptr;
  }

  free(rotRgb);
  *outLen = jpgOutLen;
  return jpgOut;
}
