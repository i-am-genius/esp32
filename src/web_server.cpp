/**
 * @file web_server.cpp
 * @brief 本地 Web 服务器实现（Arduino WebServer，端口 80）
 *
 * 路由列表：
 *   GET /          — 调试首页
 *   GET /stream    — 逆时针 90° MJPEG 视频流
 *   GET /capture   — 本地拍照预览
 *   GET /seturl    — 设置 URL/Token 表单
 *   GET /upload    — 触发拍照上传
 *   GET /status    — 状态 JSON
 *   GET /cmd?c=... — ESP8266 命令接口
 */

#include "web_server.h"
#include "camera.h"
#include "http_upload.h"
#include "serial_cmd.h"
#include <WebServer.h>
#include <WiFi.h>

// 外部全局变量（定义在 main.cpp）
extern bool   cameraReady;
extern bool   wifiConnected;
extern bool   serverStarted;
extern bool   g_captureBusy;
extern String localIp;
extern String g_uploadUrl;
extern String g_uploadToken;
extern String g_zone;
extern String g_trigger;
extern uint32_t g_noiseCount;

// 本地 Web 服务器实例（端口 80）
static WebServer server(80);

// ===========================
// 路由处理函数
// ===========================

static void handleRoot() {
  String html =
    "<!DOCTYPE html><html><head>"
    "<meta charset='UTF-8'>"
    "<title>ESP32-CAM</title>"
    "<style>"
    "body{font-family:monospace;margin:20px;background:#222;color:#eee}"
    "a{color:#0ff}"
    "input{width:100%;margin:5px 0;padding:8px;box-sizing:border-box}"
    "button{padding:10px 20px;margin:5px 0;background:#080;color:#fff;border:none;cursor:pointer}"
    "hr{border-color:#444}"
    "code{background:#333;padding:2px 6px;border-radius:3px}"
    ".stream-wrap{position:relative;width:100%;max-width:600px;aspect-ratio:3/4;overflow:hidden;background:#000;border:1px solid #555}"
    ".stream-wrap img{position:absolute;width:133.333%;max-width:none;height:auto;left:50%;top:50%;transform:translate(-50%,-50%) rotate(-90deg)}"
    "</style></head><body>"
    "<h1>ESP32-CAM 拍照上传 (V3 WiFi HTTP)</h1>"
    "<p>IP: <b>" + localIp + "</b></p>"
    "<p>WiFi: <b>" + String(wifiConnected ? "已连接" : "未连接") + "</b></p>"
    "<p>摄像头: <b>" + String(cameraReady ? "就绪" : "未就绪") + "</b></p>"
    "<hr>"
    "<h3>实时预览（前端逆时针 90°）</h3>"
    "<p>预览打开时其他 HTTP 命令暂停，关闭或离开页面后恢复。</p>"
    "<div class='stream-wrap'><img src='/stream' alt='ESP32-CAM 视频流'></div>"
    "<hr>"
    "<h3>上传配置</h3>"
    "<p>URL: <code>" + (g_uploadUrl.length() > 0 ? g_uploadUrl : "(未设置)") + "</code></p>"
    "<p>Token: <b>" + String(g_uploadToken.length() > 0 ? "已设置" : "未设置") + "</b></p>"
    "<form action='/seturl' method='GET'>"
    "<label>上传 URL:</label>"
    "<input name='url' placeholder='https://api.example.com/device/cam/photo'>"
    "<label>Token:</label>"
    "<input name='token' placeholder='可选'>"
    "<button type='submit'>保存</button>"
    "</form>"
    "<hr>"
    "<h3>操作</h3>"
    "<p><a href='/capture'>本地拍照预览 (/capture)</a></p>"
    "<p><a href='/upload'>触发拍照上传 (/upload)</a></p>"
    "<p><a href='/status'>查看状态 (/status)</a></p>"
    "<p><a href='/cmd?c=R'>状态查询 (/cmd?c=R)</a></p>"
    "<hr>"
    "<h3>HTTP 命令接口（供 ESP8266 调用）</h3>"
    "<p><code>GET /cmd?c=U&lt;url&gt;</code> — 设置上传 URL</p>"
    "<p><code>GET /cmd?c=K&lt;token&gt;</code> — 设置 Token</p>"
    "<p><code>GET /cmd?c=C</code> — 拍照上传</p>"
    "<p><code>GET /cmd?c=R</code> — 状态查询</p>"
    "</body></html>";

  server.send(200, "text/html; charset=utf-8", html);
}

static void handleCapture() {
  if (!cameraReady) {
    server.send(503, "text/plain", "Camera not ready");
    return;
  }
  camera_fb_t* fb = takePhoto();
  if (!fb) {
    server.send(500, "text/plain", "Capture failed");
    return;
  }
  server.setContentLength(fb->len);
  server.sendHeader("Content-Disposition", "inline; filename=capture.jpg");
  server.sendHeader("Access-Control-Allow-Origin", "*");
  server.send(200, "image/jpeg", "");
  server.sendContent((const char*)fb->buf, fb->len);
  releasePhoto(fb);
}

static void handleStream() {
  if (!cameraReady) {
    server.send(503, "text/plain", "Camera not ready");
    return;
  }

  WiFiClient client = server.client();
  client.setNoDelay(true);
  client.print(
      "HTTP/1.1 200 OK\r\n"
      "Content-Type: multipart/x-mixed-replace; boundary=frame\r\n"
      "Cache-Control: no-cache\r\n"
      "Access-Control-Allow-Origin: *\r\n"
      "Connection: close\r\n\r\n");

  while (client.connected()) {
    camera_fb_t* fb = takeStreamPhoto();
    if (!fb) break;

    char header[96];
    int headerLength = snprintf(
        header, sizeof(header),
        "--frame\r\nContent-Type: image/jpeg\r\nContent-Length: %u\r\n\r\n",
        static_cast<unsigned>(fb->len));

    bool sent = headerLength > 0 &&
                static_cast<size_t>(headerLength) < sizeof(header) &&
                client.write(reinterpret_cast<const uint8_t*>(header),
                             static_cast<size_t>(headerLength)) ==
                    static_cast<size_t>(headerLength) &&
                client.write(fb->buf, fb->len) == fb->len &&
                client.write(reinterpret_cast<const uint8_t*>("\r\n"), 2) == 2;
    releaseStreamPhoto(fb);

    if (!sent) break;
    delay(1);
  }

  client.stop();
}

static void handleSetUrl() {
  if (server.hasArg("url")) {
    g_uploadUrl = server.arg("url");
    g_uploadUrl.trim();
  }
  if (server.hasArg("token")) {
    g_uploadToken = server.arg("token");
    g_uploadToken.trim();
  }
  server.sendHeader("Location", "/");
  server.send(303);
}

static void handleUpload() {
  if (!cameraReady) {
    server.send(503, "application/json",
                "{\"success\":false,\"error\":\"camera not ready\"}");
    return;
  }
  if (g_uploadUrl.length() == 0) {
    server.send(400, "application/json",
                "{\"success\":false,\"error\":\"upload URL not set. GET /cmd?c=U<url> first\"}");
    return;
  }
  bool ok = captureAndUpload();
  String json = "{\"success\":" + String(ok ? "true" : "false") +
                ",\"url\":\"" + g_uploadUrl + "\"" +
                ",\"hasToken\":" + String(g_uploadToken.length() > 0 ? "true" : "false") + "}";
  server.sendHeader("Access-Control-Allow-Origin", "*");
  server.send(ok ? 200 : 502, "application/json", json);
}

static void handleStatus() {
  String json = "{";
  json += "\"ip\":\"" + localIp + "\"";
  json += ",\"wifi\":"   + String(wifiConnected  ? "true" : "false");
  json += ",\"camera\":" + String(cameraReady    ? "true" : "false");
  json += ",\"busy\":"   + String(g_captureBusy  ? "true" : "false");
  json += ",\"server\":" + String(serverStarted  ? "true" : "false");
  json += ",\"hasUrl\":" + String(g_uploadUrl.length()   > 0 ? "true" : "false");
  json += ",\"hasToken\":" + String(g_uploadToken.length() > 0 ? "true" : "false");
  json += ",\"url\":\"" + g_uploadUrl + "\"";
  json += ",\"noiseCount\":" + String(g_noiseCount);
  json += ",\"uptime\":"    + String(millis());
  json += "}";
  server.sendHeader("Access-Control-Allow-Origin", "*");
  server.send(200, "application/json", json);
}

// HTTP 命令接口 — 供 ESP8266 通过 WiFi 调用
// 用法: /cmd?c=R  /cmd?c=U<url>  /cmd?c=K<token>  /cmd?c=C
static void handleHttpCmd() {
  if (!server.hasArg("c")) {
    server.send(400, "application/json", "{\"error\":\"missing param 'c'\"}");
    return;
  }
  String cmd = server.arg("c");
  if (cmd.length() == 0) {
    server.send(400, "application/json", "{\"error\":\"empty command\"}");
    return;
  }
  Serial.printf("[HTTP-CMD] %s\n", cmd.c_str());

  // 将命令字符串复制到局部缓冲区
  char buf[512];
  size_t len = cmd.length();
  if (len >= sizeof(buf)) len = sizeof(buf) - 1;
  memcpy(buf, cmd.c_str(), len);
  buf[len] = '\0';

  // 拦截 R 命令，直接返回 JSON 状态（不复用串口状态打印）
  char c = buf[0];
  if (c == 'R' || c == 'r') {
    String json = "{";
    json += "\"wifi\":"    + String(wifiConnected  ? "true" : "false");
    json += ",\"camera\":" + String(cameraReady    ? "true" : "false");
    json += ",\"busy\":"   + String(g_captureBusy  ? "true" : "false");
    json += ",\"hasUrl\":" + String(g_uploadUrl.length()   > 0 ? "true" : "false");
    json += ",\"hasToken\":" + String(g_uploadToken.length() > 0 ? "true" : "false");
    json += ",\"url\":\"" + g_uploadUrl + "\"";
    json += ",\"ip\":\""  + localIp + "\"";
    json += ",\"noiseCount\":" + String(g_noiseCount);
    json += "}";
    server.sendHeader("Access-Control-Allow-Origin", "*");
    server.send(200, "application/json", json);
    return;
  }

  // 其他命令直接执行
  handleSerialCmd(buf, (uint8_t)len);

  String json = "{\"ok\":true,\"cmd\":\"" + cmd + "\"";
  json += ",\"url\":\"" + g_uploadUrl + "\"";
  json += ",\"hasToken\":" + String(g_uploadToken.length() > 0 ? "true" : "false");
  json += "}";
  server.sendHeader("Access-Control-Allow-Origin", "*");
  server.send(200, "application/json", json);
}

static void handleNotFound() {
  server.send(404, "text/plain",
              "Not Found\nUse /, /stream, /capture, /upload, /status, /cmd?c=...");
}

// ===========================
// 公共接口
// ===========================

void startWebServer() {
  if (serverStarted) return;
  if (!wifiConnected) return;

  localIp = WiFi.localIP().toString();

  server.on("/",        HTTP_GET, handleRoot);
  server.on("/stream",  HTTP_GET, handleStream);
  server.on("/capture", HTTP_GET, handleCapture);
  server.on("/seturl",  HTTP_GET, handleSetUrl);
  server.on("/upload",  HTTP_GET, handleUpload);
  server.on("/status",  HTTP_GET, handleStatus);
  server.on("/cmd",     HTTP_GET, handleHttpCmd);  // ESP8266 WiFi 命令接口
  server.onNotFound(handleNotFound);
  server.begin();
  serverStarted = true;

  Serial.println("[WEB] Web 服务器已启动（端口 80）");
  Serial.println("[WEB] 调试页面: http://" + localIp + "/");
  Serial.println("[WEB] 视频预览: http://" + localIp + "/stream");
  Serial.println("[WEB] 命令接口: http://" + localIp + "/cmd?c=R");
  Serial.println("[WEB] 拍照上传: http://" + localIp + "/upload");
}

void handleWebServer() {
  server.handleClient();
}
