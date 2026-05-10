#include <Arduino.h>
#include <SPI.h>
#include <Wire.h>
#include <DHT.h>
#include <BH1750.h>
#include <Adafruit_NeoPixel.h>
#include <ctype.h>
#include <WiFi.h>
#include <HTTPClient.h>
#include <time.h>
#include "secrets.h"

// =====================================================
// 引脚规划
// TFT:        MOSI=13, SCK=18, CS=5, DC=14, RST=16, LED=15
// DHT22:      DHTPIN=4
// PM2.5:      LED=26, ANALOG=34
// 风扇1:      GPIO23 (PM2.5控制)
// 风扇2:      GPIO19 (温度控制)
// 雾化器:     GPIO27
// 按键:       GPIO0
// BH1750:     SDA=21, SCL=22
// 原灯环:     GPIO17
// MQ-2:       GPIO35
// 蜂鸣器:     GPIO25
// 报警灯环:   GPIO32
// =====================================================

#define TFT_MOSI 13
#define TFT_SCK 18
#define TFT_CS 5
#define TFT_DC 14   // 已从 GPIO2 改到 GPIO14，避免 D2/GPIO2 启动敏感脚被 TFT 刷新反复拉高拉低
#define TFT_RST 16
#define TFT_LED 15

#define TFT_WIDTH 240
#define TFT_HEIGHT 320

#define DHTPIN 4
#define DHTTYPE DHT22

#define PM_LED_PIN 26
#define PM_ANALOG 34

#define FAN_PM_PIN 23
#define FAN_TEMP_PIN 19

#define MIST_PIN 27
#define BUTTON_PIN 0

#define MIST_ACTIVE_HIGH 1   // 如果你的雾化器模块是低电平触发，把这个改成 0

#define LED_PIN 17
#define LED_COUNT 24
#define LOW_LUX 300.0
#define HIGH_LUX 500.0
#define RING_MORE_COUNT 24
#define RING_FEWER_COUNT 12

#define MQ2_PIN 35
#define BUZZER_PIN 25
#define LED_RING_PIN 32
#define GAS_LED_COUNT 12
#define MQ2_THRESHOLD 1500

#define PWM_FREQ 5000
#define PWM_RES 8
#define FAN_LOW 110
#define FAN_MID 160
#define FAN_HIGH 255

#define PM_HIGH 50.0
#define PM_MID 15.0
#define TEMP_HIGH 29.0
#define TEMP_MID 15.0
#define HUM_ON 60.0
#define HUM_OFF 65.0

#define UPDATE_INTERVAL_MS 2000
#define BUTTON_DEBOUNCE_MS 30
#define GAS_BLINK_INTERVAL_MS 300
#define FIREBASE_UPLOAD_INTERVAL_MS 2000
#define WIFI_RETRY_INTERVAL_MS 5000

// ===================== 颜色 =====================
#define BLACK 0x0000
#define WHITE 0xFFFF
#define RED 0xF800
#define GREEN 0x07E0
#define BLUE 0x001F
#define YELLOW 0xFFE0
#define CYAN 0x07FF
#define GRAY 0x8410
#define DARKGRAY 0x4208
#define ORANGE 0xFD20
#define NAVY 0x000F

DHT dht(DHTPIN, DHTTYPE);
BH1750 lightMeter;
Adafruit_NeoPixel ring(LED_COUNT, LED_PIN, NEO_GRB + NEO_KHZ800);
Adafruit_NeoPixel gasRing(GAS_LED_COUNT, LED_RING_PIN, NEO_GRB + NEO_KHZ800);

// ===================== TFT 底层 =====================
void Lcd_Write_Com(uint8_t cmd) {
  digitalWrite(TFT_DC, LOW);
  digitalWrite(TFT_CS, LOW);
  SPI.transfer(cmd);
  digitalWrite(TFT_CS, HIGH);
}

void Lcd_Write_Data(uint8_t data) {
  digitalWrite(TFT_DC, HIGH);
  digitalWrite(TFT_CS, LOW);
  SPI.transfer(data);
  digitalWrite(TFT_CS, HIGH);
}

void Address_set(unsigned int x1, unsigned int y1, unsigned int x2, unsigned int y2) {
  Lcd_Write_Com(0x2A);
  Lcd_Write_Data(x1 >> 8);
  Lcd_Write_Data(x1);
  Lcd_Write_Data(x2 >> 8);
  Lcd_Write_Data(x2);

  Lcd_Write_Com(0x2B);
  Lcd_Write_Data(y1 >> 8);
  Lcd_Write_Data(y1);
  Lcd_Write_Data(y2 >> 8);
  Lcd_Write_Data(y2);

  Lcd_Write_Com(0x2C);
}

void SPI_Init() {
  SPI.begin(TFT_SCK, -1, TFT_MOSI, TFT_CS);
  SPI.setFrequency(10000000);  // 已从 40MHz 降到 10MHz，提高杜邦线/TFT 模块稳定性
}

void Lcd_Init() {
  digitalWrite(TFT_RST, HIGH);
  delay(5);
  digitalWrite(TFT_RST, LOW);
  delay(15);
  digitalWrite(TFT_RST, HIGH);
  delay(15);

  Lcd_Write_Com(0x36);
  Lcd_Write_Data(0x48);
  Lcd_Write_Com(0x3A);
  Lcd_Write_Data(0x55);
  Lcd_Write_Com(0x11);
  delay(120);
  Lcd_Write_Com(0x29);
}

// ===================== 基础绘图 =====================
void H_line(int x, int y, int l, int c) {
  if (l <= 0) return;
  Address_set(x, y, x + l - 1, y);
  for (int i = 0; i < l; i++) {
    Lcd_Write_Data(c >> 8);
    Lcd_Write_Data(c);
  }
}

void V_line(int x, int y, int l, int c) {
  if (l <= 0) return;
  Address_set(x, y, x, y + l - 1);
  for (int i = 0; i < l; i++) {
    Lcd_Write_Data(c >> 8);
    Lcd_Write_Data(c);
  }
}

void Rect(int x, int y, int w, int h, int c) {
  if (w <= 0 || h <= 0) return;
  H_line(x, y, w, c);
  H_line(x, y + h - 1, w, c);
  V_line(x, y, h, c);
  V_line(x + w - 1, y, h, c);
}

void Rectf(int x, int y, int w, int h, int c) {
  if (w <= 0 || h <= 0) return;
  for (int i = 0; i < h; i++) H_line(x, y + i, w, c);
}

void LCD_Clear(int color) {
  // 优化版清屏：设定一次地址窗口后连续写入像素，避免每个 byte 都切换 CS，稳定性更好
  Address_set(0, 0, TFT_WIDTH - 1, TFT_HEIGHT - 1);

  digitalWrite(TFT_DC, HIGH);
  digitalWrite(TFT_CS, LOW);

  uint8_t hi = color >> 8;
  uint8_t lo = color & 0xFF;

  for (int j = 0; j < TFT_HEIGHT; j++) {
    for (int i = 0; i < TFT_WIDTH; i++) {
      SPI.transfer(hi);
      SPI.transfer(lo);
    }

    // 防止长时间清屏过程中触发看门狗或造成系统卡死
    if (j % 20 == 0) {
      yield();
    }
  }

  digitalWrite(TFT_CS, HIGH);
}

// ===================== 5x7 字体 =====================
void drawGlyph5x7(char ch, int x, int y, int scale, int color) {
  const uint8_t* bmp = nullptr;

  static const uint8_t BLANK[7] = {0, 0, 0, 0, 0, 0, 0};

  static const uint8_t A[7] = {0b01110, 0b10001, 0b10001, 0b11111, 0b10001, 0b10001, 0b10001};
  static const uint8_t B[7] = {0b11110, 0b10001, 0b10001, 0b11110, 0b10001, 0b10001, 0b11110};
  static const uint8_t C[7] = {0b01110, 0b10001, 0b10000, 0b10000, 0b10000, 0b10001, 0b01110};
  static const uint8_t D[7] = {0b11110, 0b10001, 0b10001, 0b10001, 0b10001, 0b10001, 0b11110};
  static const uint8_t E[7] = {0b11111, 0b10000, 0b10000, 0b11110, 0b10000, 0b10000, 0b11111};
  static const uint8_t F[7] = {0b11111, 0b10000, 0b10000, 0b11110, 0b10000, 0b10000, 0b10000};
  static const uint8_t G[7] = {0b01110, 0b10001, 0b10000, 0b10111, 0b10001, 0b10001, 0b01110};
  static const uint8_t H[7] = {0b10001, 0b10001, 0b10001, 0b11111, 0b10001, 0b10001, 0b10001};
  static const uint8_t I[7] = {0b11111, 0b00100, 0b00100, 0b00100, 0b00100, 0b00100, 0b11111};
  static const uint8_t J[7] = {0b00111, 0b00010, 0b00010, 0b00010, 0b10010, 0b10010, 0b01100};
  static const uint8_t K[7] = {0b10001, 0b10010, 0b10100, 0b11000, 0b10100, 0b10010, 0b10001};
  static const uint8_t L[7] = {0b10000, 0b10000, 0b10000, 0b10000, 0b10000, 0b10000, 0b11111};
  static const uint8_t M[7] = {0b10001, 0b11011, 0b10101, 0b10101, 0b10001, 0b10001, 0b10001};
  static const uint8_t N[7] = {0b10001, 0b11001, 0b10101, 0b10011, 0b10001, 0b10001, 0b10001};
  static const uint8_t O[7] = {0b01110, 0b10001, 0b10001, 0b10001, 0b10001, 0b10001, 0b01110};
  static const uint8_t P[7] = {0b11110, 0b10001, 0b10001, 0b11110, 0b10000, 0b10000, 0b10000};
  static const uint8_t Q[7] = {0b01110, 0b10001, 0b10001, 0b10001, 0b10101, 0b10010, 0b01101};
  static const uint8_t R[7] = {0b11110, 0b10001, 0b10001, 0b11110, 0b10100, 0b10010, 0b10001};
  static const uint8_t S[7] = {0b01111, 0b10000, 0b10000, 0b01110, 0b00001, 0b00001, 0b11110};
  static const uint8_t T[7] = {0b11111, 0b00100, 0b00100, 0b00100, 0b00100, 0b00100, 0b00100};
  static const uint8_t U[7] = {0b10001, 0b10001, 0b10001, 0b10001, 0b10001, 0b10001, 0b01110};
  static const uint8_t V[7] = {0b10001, 0b10001, 0b10001, 0b10001, 0b10001, 0b01010, 0b00100};
  static const uint8_t W[7] = {0b10001, 0b10001, 0b10001, 0b10101, 0b10101, 0b10101, 0b01010};
  static const uint8_t X[7] = {0b10001, 0b01010, 0b00100, 0b00100, 0b00100, 0b01010, 0b10001};
  static const uint8_t Y[7] = {0b10001, 0b01010, 0b00100, 0b00100, 0b00100, 0b00100, 0b00100};
  static const uint8_t Z[7] = {0b11111, 0b00001, 0b00010, 0b00100, 0b01000, 0b10000, 0b11111};

  static const uint8_t D0[7] = {0b01110, 0b10001, 0b10011, 0b10101, 0b11001, 0b10001, 0b01110};
  static const uint8_t D1[7] = {0b00100, 0b01100, 0b00100, 0b00100, 0b00100, 0b00100, 0b01110};
  static const uint8_t D2[7] = {0b01110, 0b10001, 0b00001, 0b00010, 0b00100, 0b01000, 0b11111};
  static const uint8_t D3[7] = {0b11110, 0b00001, 0b00001, 0b01110, 0b00001, 0b00001, 0b11110};
  static const uint8_t D4[7] = {0b00010, 0b00110, 0b01010, 0b10010, 0b11111, 0b00010, 0b00010};
  static const uint8_t D5[7] = {0b11111, 0b10000, 0b10000, 0b11110, 0b00001, 0b00001, 0b11110};
  static const uint8_t D6[7] = {0b01110, 0b10000, 0b10000, 0b11110, 0b10001, 0b10001, 0b01110};
  static const uint8_t D7[7] = {0b11111, 0b00001, 0b00010, 0b00100, 0b01000, 0b01000, 0b01000};
  static const uint8_t D8[7] = {0b01110, 0b10001, 0b10001, 0b01110, 0b10001, 0b10001, 0b01110};
  static const uint8_t D9[7] = {0b01110, 0b10001, 0b10001, 0b01111, 0b00001, 0b00001, 0b01110};

  static const uint8_t DOT[7]   = {0b00000, 0b00000, 0b00000, 0b00000, 0b00000, 0b00110, 0b00110};
  static const uint8_t SLASH[7] = {0b00001, 0b00010, 0b00100, 0b01000, 0b10000, 0b00000, 0b00000};
  static const uint8_t PCT[7]   = {0b11001, 0b11010, 0b00100, 0b01000, 0b10110, 0b10011, 0b00000};
  static const uint8_t MINUS[7] = {0b00000, 0b00000, 0b00000, 0b01110, 0b00000, 0b00000, 0b00000};
  static const uint8_t COLON[7] = {0b00000, 0b00110, 0b00110, 0b00000, 0b00110, 0b00110, 0b00000};

  char c = (char)toupper((unsigned char)ch);

  switch (c) {
    case 'A': bmp = A; break;
    case 'B': bmp = B; break;
    case 'C': bmp = C; break;
    case 'D': bmp = D; break;
    case 'E': bmp = E; break;
    case 'F': bmp = F; break;
    case 'G': bmp = G; break;
    case 'H': bmp = H; break;
    case 'I': bmp = I; break;
    case 'J': bmp = J; break;
    case 'K': bmp = K; break;
    case 'L': bmp = L; break;
    case 'M': bmp = M; break;
    case 'N': bmp = N; break;
    case 'O': bmp = O; break;
    case 'P': bmp = P; break;
    case 'Q': bmp = Q; break;
    case 'R': bmp = R; break;
    case 'S': bmp = S; break;
    case 'T': bmp = T; break;
    case 'U': bmp = U; break;
    case 'V': bmp = V; break;
    case 'W': bmp = W; break;
    case 'X': bmp = X; break;
    case 'Y': bmp = Y; break;
    case 'Z': bmp = Z; break;

    case '0': bmp = D0; break;
    case '1': bmp = D1; break;
    case '2': bmp = D2; break;
    case '3': bmp = D3; break;
    case '4': bmp = D4; break;
    case '5': bmp = D5; break;
    case '6': bmp = D6; break;
    case '7': bmp = D7; break;
    case '8': bmp = D8; break;
    case '9': bmp = D9; break;

    case '.': bmp = DOT; break;
    case '/': bmp = SLASH; break;
    case '%': bmp = PCT; break;
    case '-': bmp = MINUS; break;
    case ':': bmp = COLON; break;
    case ' ': bmp = BLANK; break;
    default:  bmp = BLANK; break;
  }

  for (int row = 0; row < 7; row++) {
    for (int col = 0; col < 5; col++) {
      bool on = bmp[row] & (1 << (4 - col));
      if (on) {
        Rectf(x + col * scale, y + row * scale, scale, scale, color);
      }
    }
  }
}

void drawText5x7(const char* text, int x, int y, int scale, int color) {
  if (!text) return;
  int cursorX = x;
  for (size_t i = 0; text[i] != '\0'; i++) {
    char ch = text[i];
    if (ch == ' ') {
      cursorX += 3 * scale;
      continue;
    }
    drawGlyph5x7(ch, cursorX, y, scale, color);
    cursorX += 6 * scale;
  }
}

int textWidth5x7(const char* text, int scale) {
  if (!text) return 0;
  int w = 0;
  for (size_t i = 0; text[i] != '\0'; i++) {
    if (text[i] == ' ') w += 3 * scale;
    else w += 6 * scale;
  }
  return w;
}

void drawTextCentered5x7(const char* text, int x, int y, int w, int scale, int color) {
  if (!text) return;
  int tw = textWidth5x7(text, scale);
  int tx = x + (w - tw) / 2;
  if (tx < x) tx = x;
  drawText5x7(text, tx, y, scale, color);
}

void drawTextRight5x7(const char* text, int rightX, int y, int scale, int color) {
  if (!text) return;
  int tw = textWidth5x7(text, scale);
  drawText5x7(text, rightX - tw, y, scale, color);
}

void drawPill(int x, int y, int w, int h, const char* text, int fg, int bg) {
  Rectf(x, y, w, h, bg);
  Rect(x, y, w, h, fg);
  drawTextCentered5x7(text, x, y + 4, w, 1, fg);
}

void drawRowLine(int x, int y, int w, int c) {
  H_line(x, y, w, c);
}

// ===================== 小型数字 =====================
void drawTinyDigit(int x, int y, int num, int color, int bg) {
  int len = 7, t = 2;
  Rectf(x, y, len, 2 * len + t, bg);

  bool A = 0, B = 0, C = 0, D = 0, E = 0, F = 0, G = 0;
  switch (num) {
    case 0: A = B = C = D = E = F = 1; break;
    case 1: B = C = 1; break;
    case 2: A = B = G = E = D = 1; break;
    case 3: A = B = G = C = D = 1; break;
    case 4: F = G = B = C = 1; break;
    case 5: A = F = G = C = D = 1; break;
    case 6: A = F = G = E = C = D = 1; break;
    case 7: B = C = 1; break;
    case 8: A = B = C = D = E = F = G = 1; break;
    case 9: A = B = C = D = F = G = 1; break;
  }

  if (A) Rectf(x + t, y, len - 2 * t, t, color);
  if (B) Rectf(x + len - t, y + t, t, len - 2 * t, color);
  if (C) Rectf(x + len - t, y + len + t, t, len - 2 * t, color);
  if (D) Rectf(x + t, y + 2 * len, len - 2 * t, t, color);
  if (E) Rectf(x, y + len + t, t, len - 2 * t, color);
  if (F) Rectf(x, y + t, t, len - 2 * t, color);
  if (G) Rectf(x + t, y + len, len - 2 * t, t, color);
}

void drawTinyBlank(int x, int y, int bg) {
  Rectf(x, y, 7, 16, bg);
}

void drawTinyNumber4(int value, int x, int y, int color, int bg) {
  if (value < 0) value = 0;
  if (value > 9999) value = 9999;

  int d0 = value / 1000;
  int d1 = (value / 100) % 10;
  int d2 = (value / 10) % 10;
  int d3 = value % 10;

  bool started = false;

  if (d0 == 0) drawTinyBlank(x, y, bg);
  else { drawTinyDigit(x, y, d0, color, bg); started = true; }

  if (!started && d1 == 0) drawTinyBlank(x + 10, y, bg);
  else { drawTinyDigit(x + 10, y, d1, color, bg); started = true; }

  if (!started && d2 == 0) drawTinyBlank(x + 20, y, bg);
  else { drawTinyDigit(x + 20, y, d2, color, bg); started = true; }

  drawTinyDigit(x + 30, y, d3, color, bg);
}

// ===================== 传感器读取 =====================
float readPM() {
  uint32_t sum = 0;
  for (int i = 0; i < 5; i++) {
    digitalWrite(PM_LED_PIN, LOW);
    delayMicroseconds(280);
    int adc = analogRead(PM_ANALOG);
    sum += adc;
    delayMicroseconds(40);
    digitalWrite(PM_LED_PIN, HIGH);
    delayMicroseconds(9680);
  }

  float adcAvg = sum / 5.0f;
  float voltage = adcAvg * (3.3f / 4095.0f);
  float dust = (voltage - 0.1f) * 170.0f;
  if (dust < 0) dust = 0;
  return dust;
}

float readLux() {
  return lightMeter.readLightLevel();
}

int readMQ2() {
  return analogRead(MQ2_PIN);
}

// ===================== 状态判断 =====================
const char* fanNameFromDuty(int duty) {
  if (duty >= FAN_HIGH) return "HIGH";
  if (duty >= FAN_MID) return "MID";
  return "LOW";
}

const char* ringStateName(int state) {
  if (state == 1) return "MORE";
  if (state == 0) return "FEWER";
  return "UNKNOWN";
}

uint16_t zoneColor(int zone) {
  if (zone == 2) return RED;
  if (zone == 1) return YELLOW;
  return GREEN;
}

// ===================== 控制输出 =====================
int lastFanPm = -1;
int lastFanTemp = -1;

bool mistAutoState = false;
bool manualOverride = false;
bool manualMistState = false;

int currentRingState = -1;  // 0 = 少量LED，1 = 更多LED

int lastMQ2Value = 0;
bool gasAlarmActive = false;
bool gasAlarmBlinkState = false;
unsigned long gasLastBlinkMs = 0;

// ===================== WiFi / Firebase 上传 =====================
unsigned long lastFirebaseUploadMs = 0;
unsigned long lastWifiRetryMs = 0;

void syncDeviceTime() {
  if (WiFi.status() != WL_CONNECTED) return;

  Serial.print("Syncing device time with NTP");
  time_t now = time(nullptr);
  int attempts = 0;

  while (now < 100000 && attempts < 20) {
    delay(500);
    Serial.print(".");
    now = time(nullptr);
    attempts++;
  }

  Serial.println();
  if (now >= 100000) {
    Serial.print("Device time synced. Unix time: ");
    Serial.println((unsigned long)now);
  } else {
    Serial.println("NTP sync not ready yet. Firebase upload will still be skipped until time is ready.");
  }
}

void connectToWiFi() {
  if (WiFi.status() == WL_CONNECTED) return;

  Serial.print("Connecting to WiFi: ");
  Serial.println(WIFI_SSID);

  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

  unsigned long startedAt = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - startedAt < 15000) {
    delay(500);
    Serial.print(".");
  }

  if (WiFi.status() == WL_CONNECTED) {
    Serial.println();
    Serial.println("WiFi connected.");
    Serial.print("IP address: ");
    Serial.println(WiFi.localIP());
    syncDeviceTime();
  } else {
    Serial.println();
    Serial.println("WiFi connection failed. The ESP32 will retry automatically.");
  }
}

void maintainWiFiConnection() {
  if (WiFi.status() == WL_CONNECTED) return;

  unsigned long now = millis();
  if (now - lastWifiRetryMs >= WIFI_RETRY_INTERVAL_MS) {
    lastWifiRetryMs = now;
    Serial.println("WiFi disconnected. Reconnecting...");
    WiFi.disconnect();
    connectToWiFi();
  }
}

float calculateComfortIndex(float temperature, float humidity) {
  // Simple derived comfort index based on temperature and relative humidity.
  // It does not change any hardware control rule; it is only uploaded for the dashboard card.
  return temperature - 0.55f * (1.0f - humidity / 100.0f) * (temperature - 14.5f);
}

String buildSensorPayload(float pm, float t, float h, float lux,
                          int mq2Value, int pmDuty, int tempDuty,
                          bool mistOut, bool alarmOn) {
  time_t timestamp = time(nullptr);
  float comfortIndex = calculateComfortIndex(t, h);

  String payload = "{";
  payload += "\"temperature\":" + String(t, 1) + ",";
  payload += "\"humidity\":" + String(h, 1) + ",";
  payload += "\"pm25\":" + String(pm, 1) + ",";
  payload += "\"light\":" + String(lux, 1) + ",";
  payload += "\"smoke\":" + String(mq2Value) + ",";
  payload += "\"comfortIndex\":" + String(comfortIndex, 1) + ",";
  payload += "\"humidifierStatus\":\"" + String(mistOut ? "ON" : "OFF") + "\",";
  payload += "\"pmFanStatus\":\"" + String(fanNameFromDuty(pmDuty)) + "\",";
  payload += "\"temperatureFanStatus\":\"" + String(fanNameFromDuty(tempDuty)) + "\",";
  payload += "\"mistMode\":\"" + String(manualOverride ? "MANUAL" : "AUTO") + "\",";
  payload += "\"ringStatus\":\"" + String(ringStateName(currentRingState)) + "\",";
  payload += "\"gasAlarm\":" + String(alarmOn ? "true" : "false") + ",";
  payload += "\"deviceOnline\":true,";
  payload += "\"lastUpdated\":" + String((unsigned long)timestamp);
  payload += "}";

  return payload;
}

bool uploadCurrentSensorData(float pm, float t, float h, float lux,
                             int mq2Value, int pmDuty, int tempDuty,
                             bool mistOut, bool alarmOn) {
  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("Upload skipped: WiFi is not connected.");
    return false;
  }

  time_t timestamp = time(nullptr);
  if (timestamp < 100000) {
    Serial.println("Upload skipped: device time is not synced yet.");
    syncDeviceTime();
    return false;
  }

  String endpoint = String(FIREBASE_HOST) + "/sensor/current.json";
  String payload = buildSensorPayload(pm, t, h, lux, mq2Value, pmDuty, tempDuty, mistOut, alarmOn);

  HTTPClient http;
  http.begin(endpoint);
  http.addHeader("Content-Type", "application/json");

  Serial.print("Uploading full sensor data to Firebase: ");
  Serial.println(endpoint);
  Serial.print("Payload: ");
  Serial.println(payload);

  int httpCode = http.PUT(payload);

  if (httpCode > 0) {
    Serial.print("Firebase response code: ");
    Serial.println(httpCode);
  } else {
    Serial.print("Firebase upload failed: ");
    Serial.println(http.errorToString(httpCode));
  }

  http.end();
  return httpCode >= 200 && httpCode < 300;
}


void applyFanWithKick(int pin, int duty, int &lastDuty) {
  duty = constrain(duty, 0, 255);
  if (duty != lastDuty) {
    if (duty > 0 && duty < 255) {
      ledcWrite(pin, 255);
      delay(250);
    }
    ledcWrite(pin, duty);
    lastDuty = duty;
  } else {
    ledcWrite(pin, duty);
  }
}

void writeMistOutput(bool on) {
  if (MIST_ACTIVE_HIGH) {
    digitalWrite(MIST_PIN, on ? HIGH : LOW);
  } else {
    digitalWrite(MIST_PIN, on ? LOW : HIGH);
  }
}

void setRingCount(int count) {
  count = constrain(count, 0, LED_COUNT);
  ring.clear();
  for (int i = 0; i < count; i++) {
    ring.setPixelColor(i, ring.Color(255, 214, 170));
  }
  ring.show();
}

void showMoreLEDs() {
  setRingCount(RING_MORE_COUNT);
  currentRingState = 1;
  Serial.println("Lux <= 300: more LEDs ON");
}

void showFewerLEDs() {
  setRingCount(RING_FEWER_COUNT);
  currentRingState = 0;
  Serial.println("Lux >= 500: fewer LEDs ON");
}

void updateRingFromLux(float lux) {
  if (lux <= LOW_LUX) {
    if (currentRingState != 1) {
      showMoreLEDs();
    }
  } else if (lux >= HIGH_LUX) {
    if (currentRingState != 0) {
      showFewerLEDs();
    }
  } else {
    Serial.println("300 < lux < 500, keep current LED status unchanged");
  }
}

void setGasAlarmOutput(bool on) {
  if (on) {
    for (int i = 0; i < GAS_LED_COUNT; i++) {
      gasRing.setPixelColor(i, gasRing.Color(255, 0, 0));
    }
    gasRing.show();
    digitalWrite(BUZZER_PIN, HIGH);
  } else {
    gasRing.clear();
    gasRing.show();
    digitalWrite(BUZZER_PIN, LOW);
  }
}

void updateGasAlarm(int mq2Value) {
  gasAlarmActive = (mq2Value >= MQ2_THRESHOLD);

  if (!gasAlarmActive) {
    gasAlarmBlinkState = false;
    setGasAlarmOutput(false);
    return;
  }

  unsigned long now = millis();

  if (gasLastBlinkMs == 0 || now - gasLastBlinkMs >= GAS_BLINK_INTERVAL_MS) {
    gasLastBlinkMs = now;
    gasAlarmBlinkState = !gasAlarmBlinkState;
    setGasAlarmOutput(gasAlarmBlinkState);
  }
}

void updateGasSystem() {
  lastMQ2Value = readMQ2();
  updateGasAlarm(lastMQ2Value);
}

// ===================== 按键（手动/自动切换） =====================
bool buttonStableState = HIGH;
bool buttonLastReading = HIGH;
unsigned long buttonLastDebounceMs = 0;

void handleButton() {
  bool reading = digitalRead(BUTTON_PIN);

  if (reading != buttonLastReading) {
    buttonLastDebounceMs = millis();
    buttonLastReading = reading;
  }

  if ((millis() - buttonLastDebounceMs) > BUTTON_DEBOUNCE_MS) {
    if (reading != buttonStableState) {
      buttonStableState = reading;
      if (buttonStableState == LOW) {
        manualOverride = !manualOverride;
        if (manualOverride) {
          manualMistState = mistAutoState;
          Serial.println("BUTTON: switch to MANUAL mode");
        } else {
          Serial.println("BUTTON: switch to AUTO mode");
        }
      }
    }
  }
}

// ===================== 串口命令 =====================
void printStatus(float pm, float t, float h, float lux, int mq2Value, int pmDuty, int tempDuty, bool mistOut) {
  Serial.println("========== ENV STATUS ==========");
  Serial.print("PM2.5 : ");
  Serial.print(pm, 1);
  Serial.println(" ug/m3");

  Serial.print("TEMP  : ");
  Serial.print(t, 1);
  Serial.println(" C");

  Serial.print("HUM   : ");
  Serial.print(h, 1);
  Serial.println(" %");

  Serial.print("LUX   : ");
  Serial.print(lux, 1);
  Serial.println(" lx");

  Serial.print("MQ2   : ");
  Serial.print(mq2Value);
  Serial.print("   ALARM: ");
  Serial.println(gasAlarmActive ? "ON" : "OFF");

  Serial.print("FAN_PM : ");
  Serial.println(fanNameFromDuty(pmDuty));

  Serial.print("FAN_TMP: ");
  Serial.println(fanNameFromDuty(tempDuty));

  Serial.print("MIST   : ");
  Serial.print(mistOut ? "ON" : "OFF");
  Serial.print("   MODE: ");
  Serial.println(manualOverride ? "MANUAL" : "AUTO");

  Serial.print("RING   : ");
  Serial.println(ringStateName(currentRingState));

  Serial.println("================================");
}

void handleSerialCommand() {
  if (!Serial.available()) return;

  String cmd = Serial.readStringUntil('\n');
  cmd.trim();
  cmd.toLowerCase();

  if (cmd == "auto") {
    manualOverride = false;
    Serial.println("CMD: AUTO mode");
  } else if (cmd == "on") {
    manualOverride = true;
    manualMistState = true;
    Serial.println("CMD: MIST ON");
  } else if (cmd == "off") {
    manualOverride = true;
    manualMistState = false;
    Serial.println("CMD: MIST OFF");
  } else if (cmd == "status") {
    Serial.println("CMD: STATUS requested");
  } else {
    Serial.println("CMD: unknown. Use auto / on / off / status");
  }
}

// ===================== UI 绘制 =====================
void drawTopBar(bool alarmOn) {
  Rectf(0, 0, TFT_WIDTH, 28, DARKGRAY);
  Rectf(0, 27, TFT_WIDTH, 1, WHITE);

  drawText5x7("SMART ENV", 8, 8, 1, WHITE);

  char modeText[16];
  char alarmText[16];
  snprintf(modeText, sizeof(modeText), "MODE %s", manualOverride ? "MAN" : "AUTO");
  snprintf(alarmText, sizeof(alarmText), "ALM %s", alarmOn ? "ON" : "OFF");

  Rectf(110, 6, 64, 16, BLACK);
  Rect(110, 6, 64, 16, manualOverride ? YELLOW : CYAN);
  drawTextCentered5x7(modeText, 110, 10, 64, 1, manualOverride ? YELLOW : CYAN);

  Rectf(178, 6, 56, 16, BLACK);
  Rect(178, 6, 56, 16, alarmOn ? RED : GREEN);
  drawTextCentered5x7(alarmText, 178, 10, 56, 1, alarmOn ? RED : GREEN);
}

void drawCardFrame(int x, int y, int w, int h, const char* title, uint16_t accent) {
  Rectf(x, y, w, h, BLACK);
  Rect(x, y, w, h, WHITE);
  Rectf(x + 1, y + 1, w - 2, 14, accent);
  drawText5x7(title, x + 6, y + 4, 1, BLACK);
  H_line(x + 1, y + 16, w - 2, DARKGRAY);
}

void drawMetricCard(int x, int y, int w, int h,
                    const char* title,
                    int value,
                    const char* unit,
                    uint16_t accent,
                    uint16_t valueColor,
                    const char* chipText,
                    uint16_t chipColor) {
  drawCardFrame(x, y, w, h, title, accent);

  // 数值区：居中偏左，让数字更稳
  int valueX = x + 12;
  int valueY = y + 22;
  drawTinyNumber4(value, valueX, valueY, valueColor, BLACK);

  // 单位区：右上对齐，避免和数字挤在一起
  drawTextRight5x7(unit, x + w - 8, y + 28, 1, accent);

  // 下方状态条：完整铺开，视觉更整齐
  if (chipText && chipText[0] != '\0') {
    drawPill(x + 6, y + h - 18, w - 12, 14, chipText, chipColor, BLACK);
  }
}

void drawSystemCard(int x, int y, int w, int h,
                    int pmZone,
                    int tempZone,
                    bool mistOut,
                    int ringState,
                    bool manualMode) {
  drawCardFrame(x, y, w, h, "SYS", CYAN);

  const int rowX = x + 6;
  const int rowW = w - 12;
  const int rowH = 11;

  char row1[18];
  char row2[18];
  char row3[18];
  char row4[18];
  char modeText[18];

  snprintf(row1, sizeof(row1), "PMF %s", fanNameFromDuty(pmZone == 2 ? FAN_HIGH : (pmZone == 1 ? FAN_MID : FAN_LOW)));
  snprintf(row2, sizeof(row2), "TMP %s", fanNameFromDuty(tempZone == 2 ? FAN_HIGH : (tempZone == 1 ? FAN_MID : FAN_LOW)));
  snprintf(row3, sizeof(row3), "MIST %s", mistOut ? "ON" : "OFF");
  snprintf(row4, sizeof(row4), "RING %s", ringStateName(ringState));
  snprintf(modeText, sizeof(modeText), "MODE %s", manualMode ? "MAN" : "AUTO");

  Rectf(rowX, y + 20, rowW, rowH, DARKGRAY);
  Rect(rowX, y + 20, rowW, rowH, zoneColor(pmZone));
  drawText5x7("PMF", rowX + 4, y + 22, 1, WHITE);
  drawTextRight5x7(fanNameFromDuty(pmZone == 2 ? FAN_HIGH : (pmZone == 1 ? FAN_MID : FAN_LOW)), rowX + rowW - 4, y + 22, 1, zoneColor(pmZone));

  Rectf(rowX, y + 32, rowW, rowH, DARKGRAY);
  Rect(rowX, y + 32, rowW, rowH, zoneColor(tempZone));
  drawText5x7("TMP", rowX + 4, y + 34, 1, WHITE);
  drawTextRight5x7(fanNameFromDuty(tempZone == 2 ? FAN_HIGH : (tempZone == 1 ? FAN_MID : FAN_LOW)), rowX + rowW - 4, y + 34, 1, zoneColor(tempZone));

  Rectf(rowX, y + 44, rowW, rowH, DARKGRAY);
Rect(rowX, y + 44, rowW, rowH, mistOut ? GREEN : GRAY);
drawText5x7("MIST", rowX + 4, y + 46, 1, WHITE);
drawTextRight5x7(mistOut ? "ON" : "OFF", rowX + rowW - 4, y + 46, 1, mistOut ? GREEN : GRAY);

  Rectf(rowX, y + 56, rowW, rowH, DARKGRAY);
  Rect(rowX, y + 56, rowW, rowH, ringState == 1 ? GREEN : YELLOW);
  drawText5x7("RING", rowX + 4, y + 58, 1, WHITE);
  drawTextRight5x7(ringStateName(ringState), rowX + rowW - 4, y + 58, 1, ringState == 1 ? GREEN : YELLOW);

  drawPill(x + 8, y + 68, w - 16, 12, modeText, manualMode ? YELLOW : CYAN, BLACK);
}

void drawUI(float pm, float t, float h, float lux,
            int pmZone, int tempZone,
            bool mistOut, bool manualMode,
            int ringState, int mq2Value,
            bool alarmOn) {
  (void)mq2Value;

  drawTopBar(alarmOn);

  const int cardW = 108;
  const int cardH = 84;
  const int leftX = 8;
  const int rightX = 124;
  const int row1Y = 34;
  const int row2Y = 122;
  const int row3Y = 210;

  char fanPmText[16];
  char fanTempText[16];
  char mistText[16];
  char ringText[16];
  char gasText[16];

  snprintf(fanPmText, sizeof(fanPmText), "FAN %s", fanNameFromDuty(pmZone == 2 ? FAN_HIGH : (pmZone == 1 ? FAN_MID : FAN_LOW)));
  snprintf(fanTempText, sizeof(fanTempText), "FAN %s", fanNameFromDuty(tempZone == 2 ? FAN_HIGH : (tempZone == 1 ? FAN_MID : FAN_LOW)));
  snprintf(mistText, sizeof(mistText), "MIST %s", mistOut ? "ON" : "OFF");
  snprintf(ringText, sizeof(ringText), "RING %s", ringStateName(ringState));
  snprintf(gasText, sizeof(gasText), "ALM %s", alarmOn ? "ON" : "OFF");

  drawMetricCard(leftX, row1Y, cardW, cardH,
                 "PM2.5",
                 (int)(pm + 0.5f),
                 "UG/M3",
                 zoneColor(pmZone),
                 WHITE,
                 fanPmText,
                 zoneColor(pmZone));

  drawMetricCard(rightX, row1Y, cardW, cardH,
                 "TEMP",
                 (int)(t + 0.5f),
                 "C",
                 zoneColor(tempZone),
                 WHITE,
                 fanTempText,
                 zoneColor(tempZone));

  drawMetricCard(leftX, row2Y, cardW, cardH,
                 "HUM",
                 (int)(h + 0.5f),
                 "%",
                 CYAN,
                 WHITE,
                 mistText,
                 mistOut ? GREEN : GRAY);

  drawMetricCard(rightX, row2Y, cardW, cardH,
                 "LUX",
                 (int)(lux + 0.5f),
                 "LX",
                 YELLOW,
                 WHITE,
                 ringText,
                 ringState == 1 ? GREEN : YELLOW);

  drawMetricCard(leftX, row3Y, cardW, cardH,
                 "MQ2",
                 mq2Value,
                 "ADC",
                 alarmOn ? RED : GREEN,
                 alarmOn ? RED : WHITE,
                 gasText,
                 alarmOn ? RED : GREEN);

  drawSystemCard(rightX, row3Y, cardW, cardH,
                 pmZone,
                 tempZone,
                 mistOut,
                 ringState,
                 manualMode);
}

// ===================== 主数据更新 =====================
float lastTemp = 0.0f;
float lastHum = 0.0f;
float lastLux = 0.0f;
unsigned long lastUpdateMs = 0;

void updateAll() {
  float pm = readPM();
  float luxRead = readLux();
  if (!isnan(luxRead) && luxRead >= 0) lastLux = luxRead;

  float tRead = dht.readTemperature();
  float hRead = dht.readHumidity();

  if (!isnan(tRead)) lastTemp = tRead;
  if (!isnan(hRead)) lastHum = hRead;

  if (isnan(tRead)) Serial.println("WARN: DHT temperature read failed, keep last value");
  if (isnan(hRead)) Serial.println("WARN: DHT humidity read failed, keep last value");

  float t = lastTemp;
  float h = lastHum;
  float lux = lastLux;

  int pmDuty;
  int pmZone;
  if (pm >= PM_HIGH) {
    pmDuty = FAN_HIGH;
    pmZone = 2;
  } else if (pm >= PM_MID) {
    pmDuty = FAN_MID;
    pmZone = 1;
  } else {
    pmDuty = FAN_LOW;
    pmZone = 0;
  }

  int tempDuty;
  int tempZone;
  if (t >= TEMP_HIGH) {
    tempDuty = FAN_HIGH;
    tempZone = 2;
  } else if (t >= TEMP_MID) {
    tempDuty = FAN_MID;
    tempZone = 1;
  } else {
    tempDuty = FAN_LOW;
    tempZone = 0;
  }

  applyFanWithKick(FAN_PM_PIN, pmDuty, lastFanPm);
  applyFanWithKick(FAN_TEMP_PIN, tempDuty, lastFanTemp);

  if (!manualOverride) {
    if (!mistAutoState && h < HUM_ON) {
      mistAutoState = true;
    } else if (mistAutoState && h > HUM_OFF) {
      mistAutoState = false;
    }
  }

  bool mistOut = manualOverride ? manualMistState : mistAutoState;
  writeMistOutput(mistOut);

  updateRingFromLux(lux);

  drawUI(pm, t, h, lux, pmZone, tempZone, mistOut, manualOverride, currentRingState, lastMQ2Value, gasAlarmActive);
  printStatus(pm, t, h, lux, lastMQ2Value, pmDuty, tempDuty, mistOut);

  if (millis() - lastFirebaseUploadMs >= FIREBASE_UPLOAD_INTERVAL_MS) {
    lastFirebaseUploadMs = millis();
    uploadCurrentSensorData(pm, t, h, lux, lastMQ2Value, pmDuty, tempDuty, mistOut, gasAlarmActive);
  }
}

// ===================== SETUP / LOOP =====================
void setup() {
  Serial.begin(115200);
  Serial.setTimeout(20);

  pinMode(TFT_CS, OUTPUT);
  pinMode(TFT_DC, OUTPUT);
  pinMode(TFT_RST, OUTPUT);
  pinMode(TFT_LED, OUTPUT);

  pinMode(PM_LED_PIN, OUTPUT);
  pinMode(MIST_PIN, OUTPUT);
  pinMode(BUTTON_PIN, INPUT_PULLUP);
  pinMode(BUZZER_PIN, OUTPUT);
  pinMode(MQ2_PIN, INPUT);

  digitalWrite(TFT_CS, HIGH);
  digitalWrite(TFT_DC, HIGH);
  digitalWrite(TFT_LED, HIGH);
  digitalWrite(PM_LED_PIN, HIGH);
  digitalWrite(BUZZER_PIN, LOW);
  writeMistOutput(false);

  SPI_Init();
  Lcd_Init();

  Wire.begin(21, 22);
  if (lightMeter.begin(BH1750::CONTINUOUS_HIGH_RES_MODE)) {
    Serial.println("BH1750 initialized successfully.");
  } else {
    Serial.println("BH1750 initialization failed.");
  }

  ring.begin();
  ring.setBrightness(40);   // 已从 60 降到 20，先降低灯环电流，减少重启风险
  ring.clear();
  ring.show();

  gasRing.begin();
  gasRing.setBrightness(40); // 已从 60 降到 20，先降低报警灯环电流，减少重启风险
  gasRing.clear();
  gasRing.show();

  dht.begin();
  analogReadResolution(12);
  analogSetAttenuation(ADC_11db);

  // 这里保留新 API，不使用 ledcSetup
  ledcAttach(FAN_PM_PIN, PWM_FREQ, PWM_RES);
  ledcAttach(FAN_TEMP_PIN, PWM_FREQ, PWM_RES);

  mistAutoState = false;
  manualOverride = false;
  manualMistState = false;

  currentRingState = -1;
  showMoreLEDs();

  // 启动阶段调试：用于确认程序是否死在 LCD_Clear 或 drawUI
  Serial.println("STEP 1: before LCD_Clear");
  LCD_Clear(BLACK);

  Serial.println("STEP 2: after LCD_Clear, before drawUI");
  drawUI(0, 0, 0, 0, 0, 0, false, false, currentRingState, 0, false);

  Serial.println("STEP 3: after drawUI");
  Serial.println("SYSTEM READY");
  Serial.println("Serial commands: auto / on / off / status");
  Serial.println("Button GPIO0 toggles AUTO/MANUAL for mist only");
  Serial.println("MQ-2 alarm threshold active");

  configTime(0, 0, "pool.ntp.org", "time.nist.gov");
  connectToWiFi();
}

void loop() {
  handleButton();
  handleSerialCommand();
  maintainWiFiConnection();
  updateGasSystem();

  if (millis() - lastUpdateMs >= UPDATE_INTERVAL_MS) {
    lastUpdateMs = millis();
    updateAll();
  }
}