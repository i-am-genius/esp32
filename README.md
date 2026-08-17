# ESP32-CAM 视界随光系统 V3

ESP32-CAM 拍照上传固件，适配 **Ai-Thinker ESP32-CAM**（OV3660 / OV2640），
基于 **PlatformIO + Arduino Framework** 构建。

## 系统架构

```
服务器 ──(WebSocket)──► ESP8266 ──(WiFi HTTP)──► ESP32-CAM ──(HTTP POST)──► 服务器
```

- ESP8266 通过 HTTP `/cmd` 接口向 ESP32-CAM 发送命令，无需额外串口接线
- ESP32-CAM 使用固定静态 IP `172.20.10.4`，ESP8266 侧写死此地址进行通信

## HTTP 命令接口

| 路由 | 说明 |
|------|------|
| `GET /cmd?c=R` | 状态查询（返回 JSON）|
| `GET /cmd?c=U<url>` | 设置上传 URL |
| `GET /cmd?c=K<token>` | 设置上传 Token |
| `GET /cmd?c=C` | 触发拍照并上传 |
| `GET /cmd?c=Z<zone>` | 设置区域 |
| `GET /cmd?c=T<type>` | 设置触发类型 |
| `GET /cmd?c=S` | 停止 |
| `GET /upload` | 拍照+上传（返回详细 JSON）|
| `GET /capture` | 本地拍照预览 |
| `GET /status` | 完整状态 JSON |
| `GET /` | 调试 Web 面板 |

## 上传格式

```
POST <url>?token=<token>
Content-Type: multipart/form-data
字段名: file，文件名: capture.jpg
```

## 串口命令（USB 调试，115200 baud）

| 命令 | 说明 |
|------|------|
| `U<url>` | 设置上传 URL |
| `K<token>` | 设置上传 Token |
| `C` | 触发拍照上传 |
| `Z<zone>` | 设置区域 |
| `T<type>` | 设置触发类型 |
| `S` | 停止 |
| `R` | 打印当前状态 |

## 项目结构

```
ESP32CAM/
├── platformio.ini          # 编译环境配置
├── partitions.csv          # Flash 分区表（4MB + fr 分区）
├── .gitignore
├── README.md
├── include/
│   └── camera_pins.h       # 各型号摄像头引脚定义
├── src/
│   ├── config.h            # WiFi / IP / 摄像头参数
│   ├── main.cpp            # setup() / loop() 入口
│   ├── camera.cpp/.h       # 摄像头初始化与拍照
│   ├── http_upload.cpp/.h  # HTTP multipart 上传
│   ├── serial_cmd.cpp/.h   # 串口命令解析（噪声过滤）
│   ├── wifi_manager.cpp/.h # WiFi 连接与静态 IP
│   └── web_server.cpp/.h   # 本地 HTTP 服务器路由
├── doc/
│   └── app_httpd.cpp       # 参考：ESP-IDF 风格 httpd（未编译）
└── test/
    └── README
```

## 硬件

- 开发板：Ai-Thinker ESP32-CAM
- 传感器：OV3660（3MP）或 OV2640（2MP）
- PSRAM：必须开启（4MB PSRAM 板）
- 闪光灯 / 心跳 LED：GPIO4

## 编译烧录

```bash
# 编译
pio run

# 编译并烧录
pio run --target upload

# 打开串口监视器
pio device monitor
```

> **注意**: 烧录时需按住 ESP32-CAM 上的 IO0 按钮（或将 IO0 接 GND），
> 烧录完成后重置开发板。

## 配置修改

打开 [`src/config.h`](src/config.h) 修改以下参数：

```cpp
inline const char* WIFI_SSID     = "your_ssid";
inline const char* WIFI_PASSWORD = "your_password";
inline IPAddress   CAM_LOCAL_IP(172, 20, 10, 4);  // 静态 IP
```
