# ESP32-CAM 拍照上传固件

适配当前 `platformio.ini` 中的 Ai-Thinker ESP32-CAM。ESP32-CAM 从 ESP8266
拍照控制器接收 UART 命令，完成拍照后通过 Wi-Fi 将图片直接上传到后端。

## 正式链路

```text
后端 --WebSocket--> ESP8266 cam_capture --UART--> ESP32-CAM --HTTP POST--> 后端
```

ESP32 使用 DHCP 获取网络地址，但该 IP 只用于本地预览和调试，不需要配置到
ESP8266。

## UART 协议

当前 Ai-Thinker 构建使用 UART0 RX / GPIO3，波特率 115200：

| 命令 | 说明 |
|---|---|
| `U<url>` | 设置本次任务的完整上传地址 |
| `K<token>` | 设置本次任务 Token |
| `C` | 校验 URL/Token 后将拍照任务入队 |
| `R` | 输出状态 |
| `Z<zone>`、`T<type>`、`S` | 兼容调试命令 |

每条命令以换行结束。拍照忙时固件拒绝修改 URL/Token 和重复触发；正式任务
上传结束后会清除 URL/Token，防止复用旧凭据。

接线为 ESP8266 GPIO2/Serial1 TX → ESP32-CAM GPIO3/UART0 RX，并共地。
烧录或使用 USB-TTL 时，不要让 USB-TTL TX 与 ESP8266 TX 同时驱动 RX0。
如果实物是 ESP32-S3 GPIO7/RX2，应在 `serial_cmd.h` 中将 `COMMAND_SERIAL`
改为已按该引脚初始化的独立 HardwareSerial。

## HTTP 调试接口

这些接口保留给浏览器和本地调试，不是 ESP8266 的正式控制链路：

| 路由 | 说明 |
|---|---|
| `GET /stream` | MJPEG 实时预览 |
| `GET /capture` | 本地拍照预览 |
| `GET /upload` | 使用当前 URL/Token 拍照上传 |
| `GET /cmd?c=...` | 模拟串口命令 |
| `GET /status` | 状态 JSON |
| `GET /` | 调试面板 |

## 上传格式

```text
Content-Type: multipart/form-data
字段名: file
文件名: capture.jpg
Token: 上传地址 query 参数 token
```

## 硬件约束

- 摄像头：OV3660 或 OV2640
- GPIO4 闪光灯始终保持关闭
- 拍照和视频流保持现有逆时针 90° 旋转逻辑
- ESP32 必须能访问后端上传地址

## 构建与验证

```bash
python3 test/verify_capture_task_contract.py
pio run
pio run -t upload
pio device monitor -b 115200
```
