# ESP32 Firmware

This folder contains the Arduino-style ESP32 firmware for the Smart Home IoT Monitoring and Control System.

## Required Libraries

Install these libraries in Arduino IDE or PlatformIO:

- `WiFi.h` from the ESP32 Arduino core
- `HTTPClient.h` from the ESP32 Arduino core
- `DHT sensor library` by Adafruit
- `Adafruit Unified Sensor`

## DHT22 Wiring

| DHT22 Pin | ESP32 |
| --- | --- |
| VCC | 3.3V |
| DATA | GPIO 4 |
| GND | GND |

Use a 10k pull-up resistor between VCC and DATA if your DHT22 module does not already include one.

## Configure Secrets

Copy the example secrets file:

```bash
cp secrets.example.h secrets.h
```

Then edit `secrets.h`:

```cpp
#define WIFI_SSID "Your WiFi name"
#define WIFI_PASSWORD "Your WiFi password"
#define FIREBASE_HOST "https://your-project-id-default-rtdb.firebaseio.com"
```

`secrets.h` is ignored by Git so private WiFi and Firebase values are not committed.

## Firebase Path

The ESP32 uploads one JSON object with HTTP `PUT` to:

```text
/sensor/current.json
```

The full URL is built from `FIREBASE_HOST`, for example:

```text
https://your-project-id-default-rtdb.firebaseio.com/sensor/current.json
```

## Upload Interval

The firmware uploads every 5 seconds:

```cpp
const unsigned long UPLOAD_INTERVAL_MS = 5000;
```

Avoid uploading every second because it can reduce stability and increase Firebase traffic.

## Humidity Control Logic

Device control happens locally on the ESP32:

- Humidity below `40%`: humidifier status becomes `ON`
- Humidity above `55%`: humidifier status becomes `OFF`
- Humidity from `40%` to `55%`: keep the previous status

The relay pin is reserved in `main.ino` but commented out until hardware is connected:

```cpp
// #define HUMIDIFIER_RELAY_PIN 16
```

This pattern can later be extended for a fan, light, smoke alarm, or other local automation.
