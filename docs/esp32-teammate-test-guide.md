# ESP32 端测试操作手册

这份手册给负责硬件的组员使用。目标是把 ESP32 程序烧录到开发板，读取 DHT22 温湿度，并把数据上传到 Firebase Realtime Database。

## 1. 需要准备

硬件：

- ESP32 开发板
- DHT22 温湿度传感器
- USB 数据线
- 面包板和杜邦线

软件：

- Arduino IDE
- ESP32 board support package
- DHT sensor library
- Adafruit Unified Sensor

## 2. 拿到项目文件

从 GitHub 下载或拉取项目后，重点使用这个文件夹：

```text
esp32/
```

里面应该有：

```text
main.ino
secrets.example.h
README.md
```

## 3. 安装 Arduino IDE

Arduino IDE 是用来给 ESP32 编译和上传程序的软件。

下载地址：

```text
https://www.arduino.cc/en/software
```

安装完成后打开 Arduino IDE。

## 4. 安装 ESP32 开发板支持

在 Arduino IDE 中：

1. 打开 `File > Preferences`
2. 找到 `Additional boards manager URLs`
3. 添加：

```text
https://raw.githubusercontent.com/espressif/arduino-esp32/gh-pages/package_esp32_index.json
```

4. 打开 `Tools > Board > Boards Manager`
5. 搜索 `esp32`
6. 安装 `esp32 by Espressif Systems`

## 5. 安装依赖库

在 Arduino IDE 中：

1. 打开 `Tools > Manage Libraries`
2. 搜索并安装：

```text
DHT sensor library
Adafruit Unified Sensor
```

## 6. 创建 secrets.h

在 `esp32/` 文件夹里复制一份：

```text
secrets.example.h
```

然后把复制出来的新文件改名为：

```text
secrets.h
```

也可以用 PowerShell：

```powershell
cd esp32
Copy-Item secrets.example.h secrets.h
```

打开 `secrets.h`，把里面的占位内容改成项目负责人私下提供的真实配置：

```cpp
#ifndef SECRETS_H
#define SECRETS_H

#define WIFI_SSID "你的WiFi名称"
#define WIFI_PASSWORD "你的WiFi密码"
#define FIREBASE_HOST "你的Firebase Realtime Database地址"

#endif
```

注意：

- `FIREBASE_HOST` 最后不要加 `/`
- 不要把 `secrets.h` 提交到 GitHub
- `secrets.h` 只用于本地烧录测试

## 7. 连接 DHT22

按照下面方式接线：

```text
DHT22 VCC  -> ESP32 3.3V
DHT22 DATA -> ESP32 GPIO 4
DHT22 GND  -> ESP32 GND
```

如果使用的是裸 DHT22 传感器，建议在 VCC 和 DATA 之间接一个 10k 上拉电阻。如果是常见 DHT22 模块，通常已经带有上拉电阻。

## 8. 打开并上传程序

在 Arduino IDE 中打开：

```text
esp32/main.ino
```

然后：

1. 连接 ESP32 到电脑
2. 在 `Tools > Board` 选择对应 ESP32 开发板
3. 在 `Tools > Port` 选择 ESP32 的串口
4. 点击上传按钮

如果上传失败，可以尝试：

- 检查 USB 线是否支持数据传输
- 换一个 USB 接口
- 上传时按住 ESP32 的 `BOOT` 按钮
- 确认串口没有被 Serial Monitor 或其他软件占用

## 9. 查看串口日志

上传完成后，打开：

```text
Tools > Serial Monitor
```

波特率设置为：

```text
115200
```

正常情况下应该每隔约 5 秒看到一次类似日志：

```text
ESP32 Smart Home IoT Monitoring System starting...
Connecting to WiFi
WiFi connected.
Device time synced.
Temperature: 25.6 C, Humidity: 48.2 %
Uploading sensor data to Firebase
Firebase response code: 200
```

如果网页显示 Offline，但 Firebase 里还有旧的温湿度，通常说明 ESP32 已经停止继续上传。请重点检查串口里是否持续出现 `Firebase response code: 200`，而不是只出现一次。

如果看到：

```text
DHT22 read failed. Upload skipped to avoid invalid NaN data.
```

说明 DHT22 读取失败，优先检查接线、GPIO 引脚、电源和传感器型号。

如果看到：

```text
WiFi connection failed.
```

检查 WiFi 名称和密码是否正确，并确认 ESP32 能连接 2.4 GHz WiFi。

## 10. 检查 Firebase 数据

打开 Firebase Console，进入 Realtime Database，检查是否出现：

```text
/sensor/current
```

数据结构应该类似：

```json
{
  "temperature": 25.6,
  "humidity": 48.2,
  "pm25": null,
  "light": null,
  "smoke": null,
  "comfortIndex": null,
  "humidifierStatus": "OFF",
  "deviceOnline": true,
  "lastUpdated": 1710000000
}
```

## 11. 湿度控制逻辑

当前程序只做本地状态判断，继电器控制代码暂时是注释状态：

- 湿度低于 `40%`：`humidifierStatus = "ON"`
- 湿度高于 `55%`：`humidifierStatus = "OFF"`
- 湿度在 `40%` 到 `55%`：保持上一次状态

如果后续接入真实加湿器继电器，再启用 `main.ino` 中的继电器引脚代码。

## 12. 测试完成后反馈

请把以下结果反馈给前端同学：

- 是否能成功上传程序
- Serial Monitor 是否显示 WiFi connected
- DHT22 是否能读到温湿度
- Firebase response code 是多少
- Firebase `/sensor/current` 是否出现实时数据
- 如果失败，请截图 Serial Monitor 的错误日志
