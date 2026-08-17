/**
 * @file http_upload.cpp
 * @brief HTTP 上传实现（WiFiClient + multipart/form-data）
 */

#include "http_upload.h"
#include "camera.h"
#include "config.h"
#include <WiFi.h>

// 外部全局变量（定义在 main.cpp）
extern bool     wifiConnected;
extern bool     g_captureBusy;
extern String   g_uploadUrl;
extern String   g_uploadToken;

// ===========================
// URL 解析辅助
// ===========================

String extractHost(const String& url) {
  int schemeEnd = url.indexOf("://");
  if (schemeEnd < 0) return url;
  int hostStart = schemeEnd + 3;
  int pathStart = url.indexOf('/', hostStart);
  String hostPort = (pathStart < 0) ? url.substring(hostStart)
                                     : url.substring(hostStart, pathStart);
  int colon = hostPort.indexOf(':');
  if (colon >= 0) return hostPort.substring(0, colon);
  return hostPort;
}

uint16_t extractPort(const String& url) {
  int schemeEnd = url.indexOf("://");
  if (schemeEnd < 0) return 80;
  int hostStart = schemeEnd + 3;
  int pathStart = url.indexOf('/', hostStart);
  String hostPort = (pathStart < 0) ? url.substring(hostStart)
                                     : url.substring(hostStart, pathStart);
  int colon = hostPort.indexOf(':');
  if (colon >= 0) return (uint16_t)hostPort.substring(colon + 1).toInt();
  if (url.startsWith("https://")) return 443;
  return 80;
}

String extractPath(const String& url) {
  int schemeEnd = url.indexOf("://");
  if (schemeEnd < 0) return "/";
  int pathStart = url.indexOf('/', schemeEnd + 3);
  if (pathStart < 0) return "/";
  return url.substring(pathStart);
}

// ===========================
// HTTP 上传（multipart/form-data）
// ===========================
bool uploadPhoto(const uint8_t* jpgData, size_t jpgLen) {
  if (!jpgData || jpgLen == 0) return false;
  if (!wifiConnected) {
    Serial.println("[HTTP] WiFi 未连接");
    return false;
  }
  if (g_uploadUrl.length() == 0) {
    Serial.println("[HTTP] 上传 URL 为空，请先通过 /cmd?c=U<url> 设置");
    return false;
  }

  // 解析 URL
  String   httpHost = extractHost(g_uploadUrl);
  uint16_t httpPort = extractPort(g_uploadUrl);
  String   httpPath = extractPath(g_uploadUrl);

  // 追加 token 查询参数
  String urlWithPath = httpPath;
  if (g_uploadToken.length() > 0) {
    urlWithPath += (urlWithPath.indexOf('?') >= 0 ? "&" : "?");
    urlWithPath += "token=" + g_uploadToken;
  }

  Serial.printf("[HTTP] 上传到: http://%s:%u%s\n",
                httpHost.c_str(), (unsigned)httpPort, urlWithPath.c_str());
  Serial.printf("[HTTP] 图片大小: %zu bytes (%.1f KB)\n", jpgLen, jpgLen / 1024.0f);

  // 连接服务器
  WiFiClient client;
  if (!client.connect(httpHost.c_str(), httpPort)) {
    Serial.println("[HTTP] 连接服务器失败");
    return false;
  }

  // 构建 multipart/form-data
  String boundary   = "----ESP32CAM" + String(millis());
  String partHeader = "--" + boundary + "\r\n"
                      "Content-Disposition: form-data; name=\"file\"; filename=\"capture.jpg\"\r\n"
                      "Content-Type: image/jpeg\r\n\r\n";
  String partFooter = "\r\n";
  String endBoundary = "--" + boundary + "--\r\n";

  size_t totalLen = partHeader.length() + jpgLen + partFooter.length() + endBoundary.length();

  // 发送 HTTP 请求头
  client.printf("POST %s HTTP/1.1\r\n"
                "Host: %s\r\n"
                "Content-Type: multipart/form-data; boundary=%s\r\n"
                "Content-Length: %zu\r\n"
                "Connection: close\r\n\r\n",
                urlWithPath.c_str(), httpHost.c_str(),
                boundary.c_str(), totalLen);

  // 发送 Part header
  client.print(partHeader);

  // 分块发送 JPEG 数据（避免单次写入过大）
  const size_t CHUNK = 4096;
  size_t written = 0;
  while (written < jpgLen) {
    size_t chunk = min(CHUNK, jpgLen - written);
    client.write(jpgData + written, chunk);
    written += chunk;
  }

  // 发送 Part footer + end boundary
  client.print(partFooter);
  client.print(endBoundary);
  client.flush();

  // 读取响应
  unsigned long timeout = millis() + 15000UL;
  while (!client.available() && millis() < timeout) {
    delay(10);
  }

  int httpCode = -1;
  if (client.available()) {
    String statusLine = client.readStringUntil('\n');
    statusLine.trim();
    Serial.printf("[HTTP] 响应状态行: %s\n", statusLine.c_str());

    int firstSpace = statusLine.indexOf(' ');
    if (firstSpace >= 0) {
      httpCode = statusLine.substring(firstSpace + 1, firstSpace + 4).toInt();
    }

    // 读取并丢弃响应头；打印响应体
    bool bodyStarted = false;
    String responseBody;
    while (client.available()) {
      String line = client.readStringUntil('\n');
      if (!bodyStarted) {
        if (line.length() <= 1) bodyStarted = true;
      } else {
        responseBody += line;
      }
    }
    if (responseBody.length() > 0 && responseBody.length() < 500) {
      Serial.printf("[HTTP] 服务器返回: %s\n", responseBody.c_str());
    }
  }

  client.stop();

  bool ok = (httpCode >= 200 && httpCode < 300);
  if (ok) {
    Serial.printf("[HTTP] 上传成功 (%d)\n", httpCode);
  } else {
    Serial.printf("[HTTP] 上传失败，HTTP code=%d\n", httpCode);
  }
  return ok;
}

// ===========================
// 拍照 + 上传完整流程
// ===========================
bool captureAndUpload() {
  if (g_captureBusy) {
    Serial.println("[CTRL] 上一张仍在处理，跳过");
    return false;
  }

  g_captureBusy = true;
  LED_ON();

  camera_fb_t* fb = takePhoto();
  if (!fb) {
    g_captureBusy = false;
    LED_OFF();
    return false;
  }

  bool ok = false;
  if (fb->format == PIXFORMAT_JPEG) {
    ok = uploadPhoto(fb->buf, fb->len);
  } else {
    Serial.printf("[CAM] 不支持的图像格式: %d\n", fb->format);
  }

  esp_camera_fb_return(fb);
  g_captureBusy = false;
  LED_OFF();

  Serial.println(ok ? "[CTRL] 拍照上传成功！" : "[CTRL] 拍照上传失败！");
  return ok;
}
