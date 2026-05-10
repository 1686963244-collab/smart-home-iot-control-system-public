# ESP32 Smart Home IoT Dashboard

An ESP32-based Smart Home IoT Monitoring and Control System that reads indoor temperature and humidity from a DHT22 sensor, controls a humidifier locally based on humidity thresholds, uploads the current device state to Firebase Realtime Database, and displays live data in a responsive React dashboard.

## System Architecture

```text
DHT22 Sensor
    |
ESP32 local control logic
    | HTTP PUT
Firebase Realtime Database
    | realtime listener
React + Vite Web Dashboard
```

No custom backend server is required at this stage. Firebase acts as the cloud data layer.

## Features

- ESP32 reads DHT22 temperature and humidity on GPIO 4
- WiFi reconnect logic with clear Serial Monitor logs
- Firebase upload to `/sensor/current.json`
- Single extensible JSON payload for current and future sensors
- Invalid DHT22 readings are skipped
- Local humidity control logic for humidifier status
- React dashboard with realtime Firebase updates
- Responsive dark UI for desktop and mobile
- Placeholder cards for PM2.5, light, smoke, and comfort index
- Private WiFi and Firebase values kept out of Git

## Tech Stack

- ESP32 Arduino
- `WiFi.h`
- `HTTPClient.h`
- `DHT.h`
- Firebase Realtime Database
- React
- Vite
- Firebase Web SDK
- Lucide React icons

## Folder Structure

```text
esp32-smart-home-iot-dashboard/
+-- esp32/
|   +-- main.ino
|   +-- secrets.example.h
|   +-- README.md
+-- web-dashboard/
|   +-- index.html
|   +-- src/
|   |   +-- main.jsx
|   |   +-- App.jsx
|   |   +-- firebase.js
|   |   +-- components/
|   |   |   +-- SensorCard.jsx
|   |   |   +-- Dashboard.jsx
|   |   |   +-- StatusBadge.jsx
|   |   +-- styles/
|   |       +-- App.css
|   +-- .env.example
|   +-- package.json
|   +-- vite.config.js
|   +-- README.md
+-- docs/
|   +-- database-structure.md
+-- .gitignore
+-- README.md
```

## Run ESP32 Code

1. Open `esp32/main.ino` in Arduino IDE or use it from a PlatformIO project.
2. Install the ESP32 board support package.
3. Install the DHT sensor libraries listed in `esp32/README.md`.
4. Copy `esp32/secrets.example.h` to `esp32/secrets.h`.
5. Add your WiFi and Firebase Realtime Database host values to `secrets.h`.
6. Upload the firmware to the ESP32.
7. Open Serial Monitor at `115200` baud.

For the hardware teammate's step-by-step test guide, see `docs/esp32-teammate-test-guide.md`.

## Run Frontend

```bash
cd web-dashboard
npm install
cp .env.example .env
npm run dev
```

Fill `.env` with your Firebase web app configuration before running the dashboard.

## Future Development Plan

- Add PM2.5 sensor support
- Add light intensity sensor support
- Add smoke concentration monitoring and alarm logic
- Calculate comfort index from multiple sensor values
- Add configurable thresholds in Firebase
- Add historical charts for sensor trends
- Add manual override controls for safe device operation
