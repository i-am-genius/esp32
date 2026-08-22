/**
 * @file serial_cmd.cpp
 * @brief 串口命令解析实现（带噪声过滤）
 */

#include "serial_cmd.h"
#include <Arduino.h>

// 外部全局变量（定义在 main.cpp）
extern bool     wifiConnected;
extern bool     cameraReady;
extern bool     g_captureBusy;
extern bool     g_capturePending;
extern bool     serverStarted;
extern String   g_uploadUrl;
extern String   g_uploadToken;
extern String   g_zone;
extern String   g_trigger;
extern String   localIp;

// 串口命令缓冲（URL 可能较长）
static char    g_cmdBuf[512];
static size_t  g_cmdLen = 0;

// 噪声字节计数
extern uint32_t g_noiseCount;

// ===========================
// 有效命令起始字符检测
// ===========================
static bool isValidCmdStart(char c) {
  c = (char)toupper((unsigned char)c);
  return c == 'U' || c == 'K' || c == 'C' || c == 'Z' ||
         c == 'T' || c == 'S' || c == 'R';
}

// ===========================
// 命令处理
// ===========================
void handleSerialCmd(const char* cmd, size_t len) {
  if (len == 0) return;
  char c = (char)toupper((unsigned char)cmd[0]);

  switch (c) {
    case 'C':
      if (g_capturePending || g_captureBusy) {
        Serial.println("[CMD] 拍照任务忙，忽略 C");
      } else if (!wifiConnected || !cameraReady) {
        Serial.println("[CMD] WiFi 或摄像头未就绪，忽略 C");
      } else if (g_uploadUrl.length() == 0 || g_uploadToken.length() == 0) {
        Serial.println("[CMD] URL/Token 不完整，忽略 C");
      } else {
        g_capturePending = true;
        Serial.println("[CMD] 拍照任务已入队 (C)");
      }
      break;

    case 'U':
      if (g_capturePending || g_captureBusy) {
        Serial.println("[CMD] 拍照任务忙，忽略 URL 更新");
      } else if (len > 1) {
        g_uploadUrl = String(cmd + 1);
        g_uploadUrl.trim();
        Serial.printf("[CMD] 上传 URL 已设置: %s\n", g_uploadUrl.c_str());
      } else {
        Serial.printf("[CMD] 当前 URL: %s\n",
                      g_uploadUrl.length() > 0 ? g_uploadUrl.c_str() : "(空)");
      }
      break;

    case 'K':
      if (g_capturePending || g_captureBusy) {
        Serial.println("[CMD] 拍照任务忙，忽略 Token 更新");
      } else if (len > 1) {
        g_uploadToken = String(cmd + 1);
        g_uploadToken.trim();
        Serial.println("[CMD] 上传 Token 已设置");
      } else {
        Serial.printf("[CMD] 当前 Token: %s\n",
                      g_uploadToken.length() > 0 ? "已设置" : "(空)");
      }
      break;

    case 'Z':
      if (len > 1) {
        g_zone = String(cmd + 1);
        g_zone.trim();
        g_zone.toLowerCase();
        if (g_zone == "middle") g_zone = "center";
        Serial.printf("[CMD] 区域: %s\n", g_zone.c_str());
      }
      break;

    case 'T':
      if (len > 1) {
        g_trigger = String(cmd + 1);
        g_trigger.trim();
        g_trigger.toLowerCase();
        Serial.printf("[CMD] 触发类型: %s\n", g_trigger.c_str());
      }
      break;

    case 'S':
      Serial.println("[CMD] 停止");
      g_trigger = "manual";
      break;

    case 'R':
      Serial.printf("[CMD] 状态: wifi=%d cam=%d busy=%d server=%d url=%s token=%s ip=%s\n",
                    wifiConnected  ? 1 : 0,
                    cameraReady    ? 1 : 0,
                    g_captureBusy  ? 1 : 0,
                    serverStarted  ? 1 : 0,
                    g_uploadUrl.length()   > 0 ? "已设置" : "空",
                    g_uploadToken.length() > 0 ? "已设置" : "空",
                    localIp.length()       > 0 ? localIp.c_str() : "(无)");
      break;

    default:
      Serial.printf("[CMD] 未知指令: '%c'\n", c);
      Serial.println("[CMD] 可用: U<url>  K<token>  C  Z<zone>  T<type>  S  R");
      break;
  }
}

// ===========================
// 串口轮询（带噪声过滤）
// ===========================
void pollSerial() {
  while (COMMAND_SERIAL.available() > 0) {
    char ch = (char)COMMAND_SERIAL.read();
    unsigned char uc = (unsigned char)ch;

    // 过滤噪声：只接受可打印 ASCII 和换行符
    bool isPrintable = (uc >= 32 && uc <= 126);
    bool isLineEnd   = (ch == '\r' || ch == '\n');

    if (!isPrintable && !isLineEnd) {
      g_noiseCount++;
      if (g_noiseCount <= 5) {
        Serial.printf("[RX-NOISE] 0x%02X (已丢弃，累计 %lu 个)\n",
                      uc, (unsigned long)g_noiseCount);
        if (g_noiseCount == 5) {
          Serial.println("[RX-NOISE] 后续噪声字节不再打印");
        }
      }
      continue;
    }

    if (ch == '\r') continue;

    if (ch == '\n') {
      if (g_cmdLen > 0) {
        g_cmdBuf[g_cmdLen] = '\0';
        if (isValidCmdStart(g_cmdBuf[0])) {
          Serial.printf("[RX] %s\n", g_cmdBuf);
          handleSerialCmd(g_cmdBuf, g_cmdLen);
        } else {
          Serial.printf("[RX] 丢弃无效行: %s\n", g_cmdBuf);
        }
        g_cmdLen = 0;
      }
      continue;
    }

    // 缓冲区为空时，只接受有效命令起始字符
    if (g_cmdLen == 0) {
      if (isValidCmdStart(ch)) {
        g_cmdBuf[g_cmdLen++] = ch;
      }
    } else {
      if (g_cmdLen < sizeof(g_cmdBuf) - 1) {
        g_cmdBuf[g_cmdLen++] = ch;
      } else {
        g_cmdLen = 0;  // 缓冲区溢出，丢弃当前行
      }
    }
  }
}
