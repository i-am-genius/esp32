/**
 * @file camera.h
 * @brief 摄像头初始化与拍照接口
 *
 * 支持 OV3660 (3MP) 和 OV2640 (2MP)，自动适配 PSRAM 配置。
 */

#pragma once

#include <esp_camera.h>
#include <stdbool.h>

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
 * @brief 拍摄一张照片，返回帧缓冲区指针。
 *
 * 拍照前会先丢弃若干旧帧以刷新曝光值。
 * 调用方用完后必须调用 esp_camera_fb_return(fb) 释放帧缓冲区。
 *
 * @return camera_fb_t* 成功返回帧缓冲区指针；失败返回 nullptr
 */
camera_fb_t* takePhoto();
