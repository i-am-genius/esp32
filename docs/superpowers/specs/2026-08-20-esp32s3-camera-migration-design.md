# ESP32-S3 摄像头双目标迁移设计

## 目标

将当前 ESP32-CAM 固件迁移到 COM7 的 ESP32-S3-WROOM-1U-N8R8 + OV2640，同时保留 COM3 Ai-Thinker ESP32-CAM 的独立编译能力。

## 构建目标

- `esp32cam`：现有 COM3，经典 ESP32、4MB Flash、Ai-Thinker 引脚。
- `esp32s3cam`：COM7，ESP32-S3、8MB Flash、8MB OPI PSRAM、ESP32-S3-EYE/Freenove 引脚。

两个环境共享业务源码，通过构建宏选择板级配置；默认环境继续保持 `esp32cam`，烧录 COM7 时必须显式指定 `esp32s3cam` 和 COM7。

## COM7 摄像头配置

- OV2640 PID：`0x0026`。
- 引脚采用已经实机验证的 ESP32-S3-EYE/Freenove 配置：XCLK 15、SIOD 4、SIOC 5、D0-D7 为 11/9/8/10/12/18/17/16、VSYNC 6、HREF 7、PCLK 13。
- S3 的 XCLK 使用探测固件已验证的 10MHz。
- 使用标准 8MB 分区表，避免旧 `fr` 空子类型导致重复 OTA 数据分区。
- 使用 DIO Flash 模式和 `qio_opi` Arduino 内存类型启用 8MB OPI PSRAM。

## LED 安全

COM3 的闪光灯为 GPIO4；COM7 的 GPIO4 是摄像头 SIOD。S3 构建中将 LED 引脚设为不可用，并在主程序中通过编译期条件完全移除 GPIO4 的 LED 初始化，避免破坏 SCCB 通信。

## 保持的功能

- DHCP 获取 IP 并通过串口输出。
- 当前 Wi-Fi 凭证和 HTTP/串口命令。
- SVGA 视频流，浏览器前端逆时针显示。
- XGA 拍照和上传，RGB565 像素级逆时针旋转后输出 768×1024 JPEG。
- 单相机帧缓冲配置。

## 验收

- `esp32cam` 和 `esp32s3cam` 两个环境均编译成功。
- 只将 `esp32s3cam` 烧录到 COM7，所有写入区域通过 Hash 校验。
- COM7 启动日志确认 8MB PSRAM、OV2640 PID `0x0026`、摄像头就绪及 DHCP 地址。
- COM7 不出现持续软件重启循环。
- `/capture` 返回有效 JPEG，尺寸为 768×1024。
- COM3 保持正常枚举且未被烧录。
