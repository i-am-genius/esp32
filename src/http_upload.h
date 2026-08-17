/**
 * @file http_upload.h
 * @brief HTTP 上传模块接口
 *
 * 提供 URL 解析辅助函数和 multipart/form-data JPEG 上传功能。
 * 上传地址与 token 由外部通过串口或 HTTP 命令设置（见 serial_cmd.h）。
 */

#pragma once

#include <Arduino.h>
#include <stdint.h>
#include <stddef.h>

// ===========================
// URL 解析辅助
// ===========================

/**
 * @brief 从 URL 中提取纯 host（不含端口）。
 * @example "http://192.168.1.100:8080/api" → "192.168.1.100"
 */
String extractHost(const String& url);

/**
 * @brief 从 URL 中提取端口，默认 http=80，https=443。
 */
uint16_t extractPort(const String& url);

/**
 * @brief 从 URL 中提取路径（含查询字符串）。
 * @example "http://host:8080/api/upload?a=1" → "/api/upload?a=1"
 */
String extractPath(const String& url);

// ===========================
// 上传
// ===========================

/**
 * @brief 将 JPEG 数据以 multipart/form-data 格式 POST 到服务器。
 *
 * 上传目标 URL 和 Token 从全局变量 g_uploadUrl / g_uploadToken 读取。
 * 使用 WiFiClient 分块发送，单块 4096 字节。
 *
 * @param jpgData JPEG 数据指针
 * @param jpgLen  JPEG 数据长度（字节）
 * @return true  HTTP 2xx 响应
 * @return false 连接失败或非 2xx 响应
 */
bool uploadPhoto(const uint8_t* jpgData, size_t jpgLen);

/**
 * @brief 拍照并立即上传的完整流程。
 *
 * 内部管理 g_captureBusy 状态与 LED 指示。
 *
 * @return true  拍照+上传均成功
 * @return false 任一步骤失败，或当前正忙
 */
bool captureAndUpload();
