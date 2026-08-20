# ESP32-CAM DHCP 网络配置设计

## 目标

ESP32-CAM 不再使用固件中写死的 IP、网关、子网掩码或 DNS。每次连接热点或路由器时通过 DHCP 获取网络配置，并通过 115200 波特率串口日志告知用户实际地址。

## 连接流程

- 保留现有 SSID 扫描、目标网络诊断、STA 模式和关闭 Wi-Fi 睡眠逻辑。
- 删除 `WiFi.config(...)` 调用，让 `WiFi.begin(WIFI_SSID, WIFI_PASSWORD)` 直接触发 DHCP。
- 首次连接成功后更新全局 `localIp`，并打印分配的 IP、网关和 RSSI。
- 断线重连成功后重新读取并打印当前 IP，不能假设重连前后地址相同。
- 不增加 mDNS；用户从串口日志读取 IP 后访问首页和 `/stream`。

## 配置与文档清理

- 从 `src/config.h` 删除静态 IP、网关、子网和 DNS 常量。
- 更新 `src/wifi_manager.cpp`、`src/wifi_manager.h`、`platformio.ini` 和 `README.md` 中关于固定地址的说明。
- 更新已有的旋转/视频流计划文档，避免硬件验收步骤继续引用旧地址。
- 保留 Wi-Fi SSID、密码和其他摄像头配置不变。

## 兼容性

ESP8266 若仍把 ESP32-CAM 地址写死，需要根据 ESP32-CAM 串口输出同步更新。当前仓库没有 ESP8266 源码，因此本次改动不实现跨设备自动发现，也不加入 mDNS。

## 验证

1. 增加源码不变量检查，确保生产源码中没有 `WiFi.config(...)`、`CAM_LOCAL_IP` 或旧静态地址。
2. 运行完整 PlatformIO 构建并确认固件生成成功。
3. 刷机后检查串口依次输出 DHCP 获得的 IP 和网关。
4. 使用串口显示的地址访问首页和 `/stream`。
5. 触发一次断线重连，确认日志重新输出当前地址。
