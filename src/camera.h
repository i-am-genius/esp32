/**
 * @file camera.h
 * @brief 摄像头初始化与拍照接口
 *
 * 支持 OV3660 (3MP) 和 OV2640 (2MP)，自动适配 PSRAM 配置。
 */

#pragma once

#include <esp_camera.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/**
 * @brief 初始化摄像头。
 *
 * 根据是否检测到 PSRAM 自动调整帧大小与帧缓冲区位置。
 * 检测到 OV3660 时自动配置翻转、亮度、饱和度等参数。
 *
 * @return true  初始化成功
 * @return false 初始化失败
 */
bool initCamera();

/**
 * @brief 拍摄一张照片并自动逆时针旋转 90°。
 *
 * 拍照前会先丢弃若干旧帧以刷新曝光值。
 * 内部自动将 JPEG 解码、旋转像素、重新编码。
 * 调用方用完后必须调用 releasePhoto(fb) 释放帧缓冲区。
 *
 * 成功时只返回动态生成的旋转 JPEG 帧，失败时不会退回未旋转原图。
 *
 * @return camera_fb_t* 成功返回旋转帧缓冲区指针；失败返回 nullptr
 */
camera_fb_t* takePhoto();

/**
 * @brief 获取一帧用于视频流的原始 JPEG。
 *
 * 视频流由浏览器使用 CSS 逆时针旋转，避免 ESP32 每帧解码和重编码。
 * 调用方用完后必须调用 releaseStreamPhoto(fb) 归还相机驱动。
 *
 * @return camera_fb_t* 成功返回相机帧缓冲区指针；失败返回 nullptr
 */
camera_fb_t* takeStreamPhoto();

/**
 * @brief 归还 takeStreamPhoto() 获取的原始相机帧。
 */
void releaseStreamPhoto(camera_fb_t* fb);

/**
 * @brief 释放 takePhoto() 返回的帧缓冲区。
 *
 * 只接受 takePhoto() 返回的动态生成帧。
 * 原始摄像头帧由 camera.cpp 内部直接归还给驱动，不会暴露给调用方。
 *
 * @param fb 帧缓冲区指针
 */
void releasePhoto(camera_fb_t* fb);

/**
 * @brief 将 JPEG 帧逆时针旋转 90°。
 *
 * 解码为 RGB565 → 旋转像素 → 重新编码为 JPEG。
 * 需要约 2×width×height×2 字节 PSRAM（XGA 约 3MB）。
 *
 * @param jpgData 原始 JPEG 数据
 * @param jpgLen  原始 JPEG 长度
 * @param width   原始图像宽度
 * @param height  原始图像高度
 * @param outLen  [out] 输出 JPEG 长度
 * @return 新的 JPEG 缓冲区（需 free()），失败返回 nullptr
 */
uint8_t* rotateJPEG90CCW(const uint8_t* jpgData, size_t jpgLen,
                         uint16_t width, uint16_t height, size_t* outLen);
