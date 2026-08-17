/**
 * @file web_server.h
 * @brief 本地 Web 服务器接口（端口 80）
 *
 * 提供以下 HTTP 路由：
 *   GET /          — 调试页面（HTML）
 *   GET /capture   — 本地拍照预览（image/jpeg）
 *   GET /seturl    — 设置上传 URL 和 Token（表单提交）
 *   GET /upload    — 触发拍照上传（返回 JSON）
 *   GET /status    — 完整状态 JSON
 *   GET /cmd?c=... — ESP8266 命令接口（返回 JSON）
 */

#pragma once

/**
 * @brief 初始化并启动 Web 服务器（仅在 WiFi 已连接时生效）。
 *
 * 幂等调用，已启动时直接返回。
 * 绑定所有 HTTP 路由并调用 server.begin()。
 */
void startWebServer();

/**
 * @brief 在 loop() 中调用，处理入站 HTTP 请求。
 */
void handleWebServer();
