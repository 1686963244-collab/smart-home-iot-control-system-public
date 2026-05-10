# 本地 MQTT 展示方案策划书

本文档用于说明 ESP32 智能家居 IoT 监测与控制系统的本地 MQTT 展示方案。目标是在课堂、实验室或项目展示时，让硬件数据传输更稳定、延迟更低、现场可控性更强。

## 1. 方案目的

当前云端方案是：

```text
ESP32 -> Firebase Realtime Database -> React Dashboard
```

这个方案适合远程访问和公网展示，但现场实时性会受到以下因素影响：

- 公网网络质量
- Firebase 写入延迟
- ESP32 HTTP 请求稳定性
- ESP32 时间戳是否持续刷新
- DHT22 读取是否偶尔失败

为了让现场展示更稳定，可以增加一套本地 MQTT 方案：

```text
ESP32 -> 本地 MQTT Broker -> React Dashboard
```

这套方案把实时传感器数据留在局域网内传输，不依赖公网服务，更适合硬件联调和现场演示。

## 2. 推荐展示架构

```text
DHT22 传感器
    |
ESP32
    |
WiFi / 笔记本热点
    |
本地 MQTT Broker，运行在笔记本上的 Mosquitto
    |
React Dashboard，通过 MQTT over WebSocket 订阅数据
```

在这个方案里，笔记本相当于本地 IoT 网关：

- 给 ESP32 提供 WiFi 热点
- 运行 MQTT Broker
- 运行或打开 Dashboard 页面
- 连接投影或大屏用于展示

## 3. 主要组成部分

### 3.1 ESP32

ESP32 负责：

- 连接本地 WiFi 或笔记本热点
- 读取 DHT22 温度和湿度
- 执行本地湿度控制逻辑
- 将传感器数据发布到 MQTT topic
- 发布设备在线/离线状态

推荐 Arduino 库：

```text
PubSubClient
```

### 3.2 本地 MQTT Broker

推荐使用：

```text
Mosquitto
```

MQTT Broker 负责：

- 接收 ESP32 发布的 MQTT 消息
- 通过 `1883` 端口提供普通 MQTT TCP 连接给 ESP32
- 通过 `9001` 端口提供 MQTT WebSocket 连接给浏览器
- 保留最新一条传感器数据
- 通过 MQTT Last Will 自动发布设备离线状态

### 3.3 React Dashboard

React Dashboard 负责：

- 通过 WebSocket 连接 MQTT Broker
- 订阅温湿度遥测 topic
- 收到 MQTT 消息后立即更新页面卡片
- 显示设备在线/离线状态
- 如果一段时间没有新数据，显示数据过期提示

推荐前端库：

```text
mqtt
```

## 4. 网络连接方式

### 4.1 方案 A：笔记本热点，推荐

这是最适合课堂展示的方式。

```text
笔记本热点
    |
    +-- ESP32
    |
    +-- 笔记本浏览器 Dashboard
```

Windows 笔记本热点常见 IP：

```text
192.168.137.1
```

ESP32 连接 MQTT Broker：

```cpp
const char* MQTT_HOST = "192.168.137.1";
const int MQTT_PORT = 1883;
```

前端连接 MQTT WebSocket：

```text
ws://192.168.137.1:9001
```

优点：

- 不依赖学校 WiFi
- 不依赖公网
- 现场网络由展示者自己控制
- 适合带到教室或实验室展示

限制：

- 笔记本热点必须能让 ESP32 连接
- Windows 防火墙可能拦截端口
- 展示前需要确认热点 IP

### 4.2 方案 B：同一个路由器或实验室 WiFi

```text
实验室 WiFi / 路由器
    |
    +-- 运行 Mosquitto 的笔记本
    |
    +-- ESP32
    |
    +-- 其他打开 Dashboard 的设备
```

ESP32 和浏览器客户端都必须能访问笔记本 IP。

示例：

```text
笔记本 IP: 192.168.1.103
ESP32 MQTT Host: 192.168.1.103
Dashboard WebSocket URL: ws://192.168.1.103:9001
```

优点：

- 组员可以用自己的电脑或手机打开页面
- 不需要开启笔记本热点

限制：

- 部分校园网会隔离设备，导致 ESP32 访问不到笔记本
- 笔记本 IP 可能变化
- 防火墙可能拦截本地端口
- 公共网络拥堵时会影响展示

### 4.3 方案 C：只在展示笔记本上运行

```text
ESP32 -> 笔记本 MQTT Broker
笔记本浏览器 -> Dashboard
```

Dashboard 页面可以打开：

```text
http://localhost:5173
```

MQTT WebSocket 通常仍建议使用笔记本的局域网 IP：

```text
ws://192.168.137.1:9001
```

这个方案适合单人演示和投影展示。

## 5. MQTT Topic 设计

推荐 topic 前缀：

```text
smart-home/esp32-001
```

传感器数据 topic：

```text
smart-home/esp32-001/telemetry
```

设备状态 topic：

```text
smart-home/esp32-001/status
```

未来设备控制 topic：

```text
smart-home/esp32-001/control
```

未来报警 topic：

```text
smart-home/esp32-001/alert
```

## 6. 传感器数据格式

ESP32 发布的 JSON 数据建议保持和当前 Firebase 数据结构一致，方便前端复用。

```json
{
  "temperature": 26.2,
  "humidity": 59.4,
  "pm25": null,
  "light": null,
  "smoke": null,
  "comfortIndex": null,
  "humidifierStatus": "OFF",
  "deviceOnline": true,
  "lastUpdated": 1777304019
}
```

推荐发布参数：

```text
Topic: smart-home/esp32-001/telemetry
QoS: 0 或 1
Retained: true
Interval: 2 到 5 秒
```

课堂展示时，`2 秒` 会更有实时感；长期运行时，`5 秒` 更稳。

## 7. 在线/离线状态

MQTT 支持 Last Will and Testament，适合做 IoT 设备在线状态。

ESP32 正常连接后发布：

```json
{
  "deviceOnline": true
}
```

如果 ESP32 意外断开连接，Broker 自动发布：

```json
{
  "deviceOnline": false
}
```

推荐状态 topic：

```text
smart-home/esp32-001/status
```

推荐设置：

```text
Retained: true
```

这样比前端单纯通过时间戳判断离线更可靠。

## 8. Mosquitto 本地配置

演示用 `mosquitto.conf` 示例：

```conf
listener 1883
protocol mqtt

listener 9001
protocol websockets

allow_anonymous true
```

端口用途：

```text
1883: ESP32 使用的普通 MQTT TCP 端口
9001: 浏览器使用的 MQTT WebSocket 端口
```

说明：

- 测试阶段可以使用 `allow_anonymous true`
- 正式环境不建议匿名访问
- 如果部署到公网，应加用户名密码或 TLS

## 9. 前端页面行为

Dashboard 应该实现：

- 连接 `ws://<broker-ip>:9001`
- 订阅 `smart-home/esp32-001/telemetry`
- 订阅 `smart-home/esp32-001/status`
- 收到传感器消息后立即更新温湿度卡片
- 显示最后更新时间
- 如果 status topic 显示离线，则设备显示 Offline
- 如果长时间没有新 telemetry，则显示数据可能过期
- 保留 PM2.5、光照、烟雾、舒适度指数占位卡片

建议过期判断：

```text
传感器上传间隔: 2 到 5 秒
数据过期提醒: 15 秒
离线判断: 30 秒
```

## 10. ESP32 行为

ESP32 固件应该实现：

- 连接 WiFi
- 连接 MQTT Broker
- WiFi 或 MQTT 断开后自动重连
- 读取 DHT22
- 如果 DHT22 返回 NaN，则跳过本次发布
- 执行本地湿度控制逻辑
- 周期性发布 telemetry JSON
- 使用 Last Will 发布离线状态

湿度控制仍然在 ESP32 本地执行：

```text
humidity < 40: humidifierStatus = ON
humidity > 55: humidifierStatus = OFF
40 <= humidity <= 55: 保持上一次状态
```

## 11. 现场展示启动流程

推荐展示流程：

1. 打开笔记本热点。
2. 确认笔记本热点 IP，Windows 常见为 `192.168.137.1`。
3. 启动 Mosquitto，并确保 WebSocket 端口开启。
4. 让 ESP32 连接笔记本热点。
5. 打开 Arduino Serial Monitor，确认 ESP32 已连接 MQTT。
6. 启动 React Dashboard。
7. 在浏览器打开 Dashboard。
8. 触摸 DHT22 或对着 DHT22 轻微呼气，观察湿度变化。
9. 确认页面在几秒内更新。

## 12. 展示前检查清单

正式展示前需要确认：

- ESP32 能连接 WiFi
- ESP32 能连接 MQTT Broker
- Mosquitto 能收到 telemetry 消息
- Dashboard 能连接 WebSocket
- Dashboard 能实时更新温度和湿度
- 断开 ESP32 电源后，页面能显示 Offline
- Windows 防火墙允许 `1883`、`9001`、`5173` 端口
- 笔记本不会因为省电模式关闭热点或 WiFi
- Firebase 公网页面仍然可用，作为备用方案

## 13. 相比 Firebase-only 方案的优点

- 本地网络延迟更低
- 更符合 IoT 发布/订阅通信模型
- 现场展示不依赖公网
- MQTT Last Will 可以更可靠地判断设备离线
- 后续扩展设备控制 topic 更自然
- 仍然可以保留 Firebase Hosting 作为网页托管方案

## 14. 限制和风险

- ESP32、Broker、Dashboard 必须在同一个可互通的网络内
- 浏览器不能直接连接普通 MQTT `1883` 端口，必须使用 WebSocket `9001`
- 展示笔记本必须一直开机
- 本地 IP 地址可能变化
- Windows 防火墙可能拦截端口
- 匿名 MQTT 只适合本地测试，不适合公开环境
- 如果其他人也要打开页面，他们必须连接同一个网络，或者页面需要另外部署到公网

## 15. 安全注意事项

演示阶段可以使用：

```text
allow_anonymous true
```

但这只适合可信局域网。

更安全的版本应考虑：

- 给 MQTT Broker 添加用户名和密码
- 不要把 MQTT Broker 端口暴露到公网
- 公网部署 MQTT 时使用 TLS
- 每个设备使用唯一 client ID
- 前端对收到的 JSON 做基础校验

## 16. 推荐迁移路线

第一步：保留当前 Firebase 版本作为备用。

```text
ESP32 -> Firebase -> Hosted Dashboard
```

第二步：增加本地 MQTT 展示模式。

```text
ESP32 -> Local MQTT -> Local Dashboard
```

第三步：前端增加数据源切换。

```text
VITE_DATA_SOURCE=firebase
VITE_DATA_SOURCE=mqtt
```

第四步：现场展示使用 MQTT，远程访问使用 Firebase Hosting。

第五步：后续增加历史数据存储。

```text
MQTT 实时数据 -> 数据库存储 -> 历史曲线
```

## 17. 最终建议

课堂或项目展示推荐使用：

```text
笔记本热点 + Mosquitto + MQTT WebSocket + React Dashboard
```

同时保留当前 Firebase Hosting 公网页面作为备用和远程访问方案。

这样项目可以同时拥有两种运行模式：

```text
本地展示模式: 现场更稳定，实时性更好
云端访问模式: 可以通过公网 URL 远程查看
```

