/**
 * @file serial_cmd.h
 * @brief ESP8266 拍照控制器串口命令解析接口
 *
 * 支持以下命令（大小写均可）：
 *   U<url>   — 设置上传 URL
 *   K<token> — 设置上传 Token
 *   C        — 触发拍照上传
 *   Z<zone>  — 设置区域（center/left/right/...）
 *   T<type>  — 设置触发类型
 *   S        — 停止（重置为 manual）
 *   R        — 打印当前状态
 */

#pragma once

#include <Arduino.h>

// 当前 Ai-Thinker ESP32-CAM 使用 UART0 RX(GPIO3) 接收 ESP8266 指令。
// 如果迁移到 ESP32-S3 独立 UART，只需把该别名改为对应 HardwareSerial。
#define COMMAND_SERIAL Serial

/**
 * @brief 处理一条完整的串口命令。
 * @param cmd 命令字符串（null-terminated）
 * @param len 有效字节长度
 */
void handleSerialCmd(const char* cmd, size_t len);

/**
 * @brief 在 loop() 中调用，轮询串口并解析命令。
 *
 * 内置噪声过滤：仅接受可打印 ASCII 字符和换行符，
 * 缓冲区首字节必须为有效命令起始字符（U/K/C/Z/T/S/R）。
 */
void pollSerial();
