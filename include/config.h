#pragma once
#include "ui_theme.h"
#include <stdint.h>

// Responsive scaling macros: 320x240 (ILI9341 2.4"), 480x320 (Waveshare 4" ILI9486), 480x272 (Ender 3 S1 TJC)
#ifdef SCREEN_480X320
constexpr int16_t SCREEN_W = 480;
constexpr int16_t SCREEN_H = 320;
#define SX(x) (static_cast<int16_t>(((x) * 3) / 2))
#define SY(y) (static_cast<int16_t>(((y) * 4) / 3))
#define SR(r) (static_cast<int16_t>(((r) * 4) / 3))
#elif defined(DISPLAY_TJC_480X272)
constexpr int16_t SCREEN_W = 480;
constexpr int16_t SCREEN_H = 272;
#define SX(x) (static_cast<int16_t>(((x) * 3) / 2))
#define SY(y) (static_cast<int16_t>(((y) * 17) / 15))
#define SR(r) (static_cast<int16_t>(r))
#else
constexpr int16_t SCREEN_W = 320;
constexpr int16_t SCREEN_H = 240;
#define SX(x) (static_cast<int16_t>(x))
#define SY(y) (static_cast<int16_t>(y))
#define SR(r) (static_cast<int16_t>(r))
#endif

// Resistive Touch (XPT2046 on shared SPI)
constexpr uint16_t TOUCH_THRESHOLD   = 350;
constexpr uint32_t TOUCH_COOLDOWN_MS = 180;
constexpr int16_t  SWIPE_MIN_PX      = SX(48);

#ifdef CYD_2432S028R
// Cheap Yellow Display (ESP32-2432S028R) hardware pins
constexpr int8_t CYD_TOUCH_CLK  = 25;
constexpr int8_t CYD_TOUCH_MISO = 39;
constexpr int8_t CYD_TOUCH_MOSI = 32;
constexpr int8_t CYD_TOUCH_CS   = 33;
constexpr int8_t CYD_TOUCH_IRQ  = 36;
constexpr int8_t CYD_BL_PIN     = 21;
constexpr int8_t CYD_LED_R      = 4;   // Active LOW
constexpr int8_t CYD_LED_G      = 16;  // Active LOW
constexpr int8_t CYD_LED_B      = 17;  // Active LOW
constexpr int8_t CYD_LDR_PIN    = 34;
constexpr int8_t CYD_BAT_ADC_PIN = 35; // Optional external 100k/100k LiPo divider on P3
constexpr uint8_t DEFAULT_CYD_LED_PIN = 0; // 0 = CYD onboard RGB LED
#endif

// Layout bars
constexpr int16_t TOP_BAR_H = SY(24);
constexpr int16_t NAV_BAR_Y = SY(210);
constexpr int16_t NAV_BAR_H = SY(26);

// PCM5102A / MAX98357A I2S DAC pins
#ifdef CONFIG_IDF_TARGET_ESP32C3
constexpr int8_t PIN_I2S_BCK  = 8;
constexpr int8_t PIN_I2S_WS   = 9;
constexpr int8_t PIN_I2S_DOUT = 20;
#elif defined(ESP_MUSE_PROTO)
constexpr int8_t PIN_I2S_BCK      = 5;
constexpr int8_t PIN_I2S_WS       = 25;
constexpr int8_t PIN_I2S_DOUT     = 26;
constexpr int8_t PIN_AMP_EN       = 21;
constexpr int8_t PIN_AMP_GAIN     = 23;
constexpr int8_t PIN_MIC_DIN      = 35;
constexpr int8_t MUSE_BAT_ADC_PIN = 33;
#else
constexpr int8_t PIN_I2S_BCK  = 26;
constexpr int8_t PIN_I2S_WS   = 25;
constexpr int8_t PIN_I2S_DOUT = 22;
#endif

// WS2812B Addressable LED Strip / Onboard NeoPixel (RMT)
#ifndef LED_STRIP_PIN
#define LED_STRIP_PIN 4
#endif
constexpr uint8_t DEFAULT_LED_PIN        = LED_STRIP_PIN;
#ifdef ESP_MUSE_PROTO
constexpr uint8_t DEFAULT_LED_COUNT      = 1;
#else
constexpr uint8_t DEFAULT_LED_COUNT      = 5;
#endif
constexpr uint8_t MAX_LED_COUNT          = 60;
constexpr uint8_t DEFAULT_LED_BRIGHTNESS = 40;
constexpr uint8_t DEFAULT_LED_SPEED      = 60;

#ifdef DISPLAY_TJC_480X272
// Creality Ender 3 S1 (TJC4827X243_011_P04) 4.3" 480x272 UART + Rotary Encoder + Beeper
#ifndef TJC_UART_RX_PIN
#define TJC_UART_RX_PIN 16
#endif
#ifndef TJC_UART_TX_PIN
#define TJC_UART_TX_PIN 17
#endif
#ifndef TJC_ENC_A_PIN
#define TJC_ENC_A_PIN 18
#endif
#ifndef TJC_ENC_B_PIN
#define TJC_ENC_B_PIN 19
#endif
#ifndef TJC_ENC_BTN_PIN
#define TJC_ENC_BTN_PIN 23
#endif
#ifndef TJC_BEEP_PIN
#define TJC_BEEP_PIN 27
#endif
#ifndef TJC_ENCODER_REVERSE
#define TJC_ENCODER_REVERSE 1
#endif
#ifndef TJC_BAUD_RATE
#define TJC_BAUD_RATE 115200
#endif
#endif

// Optional passive buzzer GPIO (0 = disabled, I2S chime used on PCM5102A/MAX98357A by default)
#if defined(ESP_MUSE_PROTO)
constexpr uint8_t DEFAULT_BUZZER_PIN = 0;
#elif defined(DISPLAY_TJC_480X272)
constexpr uint8_t DEFAULT_BUZZER_PIN = TJC_BEEP_PIN;
#else
constexpr uint8_t DEFAULT_BUZZER_PIN = 0;
#endif

// Optional external physical buttons (GPIO 0, 2, 13, 14, 15, 27 -> active LOW with INPUT_PULLUP)
constexpr uint8_t BTN_PIN_DISABLED = 255;
#ifdef ESP_MUSE_PROTO
constexpr uint8_t DEFAULT_BTN_VOL_UP_PIN   = 14;
constexpr uint8_t DEFAULT_BTN_VOL_DOWN_PIN = 13;
constexpr uint8_t DEFAULT_BTN_PTT_PIN      = 0;
#else
constexpr uint8_t DEFAULT_BTN_VOL_UP_PIN   = BTN_PIN_DISABLED;
constexpr uint8_t DEFAULT_BTN_VOL_DOWN_PIN = BTN_PIN_DISABLED;
constexpr uint8_t DEFAULT_BTN_PTT_PIN      = BTN_PIN_DISABLED;
#endif

// Default Wi-Fi & Location
constexpr char DEFAULT_WIFI_SSID[] = "WIFI_ADINIZ";
constexpr char DEFAULT_WIFI_PASS[] = "WIFI_SIFRENIZ";
constexpr char DEFAULT_CITY_NAME[] = "İstanbul";
constexpr float DEFAULT_CITY_LAT   = 41.0082f;
constexpr float DEFAULT_CITY_LON   = 28.9784f;
constexpr char DEFAULT_TZ[]        = "TRT-3";
constexpr char NTP_SERVER_1[]      = "pool.ntp.org";
constexpr char NTP_SERVER_2[]      = "tr.pool.ntp.org";
constexpr char MDNS_HOSTNAME[]     = "deskhub";
constexpr char DESKHUB_VERSION[]   = "v2.0.0";
constexpr char GITHUB_REPO[]       = "CnLm3d/ender3-s1-tft-deskhub";
constexpr uint32_t UPDATE_CHECK_INTERVAL_MS = 6UL * 60UL * 60UL * 1000UL;
#if defined(CYD_2432S028R)
constexpr char DESKHUB_TARGET_SLUG[] = "cyd_2432s028r_2.8inch";
#elif defined(ESP_MUSE_PROTO)
constexpr char DESKHUB_TARGET_SLUG[] = "muse_proto_ender3s1_tjc";
#elif defined(DISPLAY_TJC_480X272)
constexpr char DESKHUB_TARGET_SLUG[] = "esp32dev_ender3s1_tjc";
#elif defined(SCREEN_480X320)
constexpr char DESKHUB_TARGET_SLUG[] = "esp32dev_4inch";
#elif defined(CONFIG_IDF_TARGET_ESP32C3)
constexpr char DESKHUB_TARGET_SLUG[] = "esp32c3_2.4inch";
#else
constexpr char DESKHUB_TARGET_SLUG[] = "esp32dev_2.4inch";
#endif

// Refresh & UI timings
constexpr uint32_t WEATHER_REFRESH_MS      = 15UL * 60UL * 1000UL;
constexpr uint32_t NEWS_REFRESH_MS         = 10UL * 60UL * 1000UL;
constexpr uint32_t MARKET_REFRESH_MS       = 10UL * 60UL * 1000UL;
constexpr uint32_t AUTO_CYCLE_MS           = 45000UL;
constexpr uint32_t AUTO_CYCLE_CLOCK_HOLD_MS = 15UL * 60UL * 1000UL;
constexpr uint32_t NEWS_AUTO_CYCLE_MS      = 12000UL;
constexpr uint32_t WIFI_CONNECT_TIMEOUT_MS = 12000UL;

// Dynamic Dark / Light RGB565 theme palette macros
#define COL_BG        (uiPalette().bg)
#define COL_SURFACE   (uiPalette().surface)
#define COL_CARD_TOP  (uiPalette().cardTop)
#define COL_CARD_BOT  (uiPalette().cardBot)
#define COL_BORDER    (uiPalette().border)
#define COL_HINGE     (uiPalette().hinge)
#define COL_ACCENT    (uiPalette().accent)
#define COL_ACCENT_2  (uiPalette().accent2)
#define COL_TEXT      (uiPalette().text)
#define COL_MUTED     (uiPalette().muted)
#define COL_ON_ACCENT (uiPalette().onAccent)
#define COL_OK        (uiPalette().ok)
#define COL_WARN      (uiPalette().warn)
#define COL_ERR       (uiPalette().err)
#define COL_GOLD      (uiPalette().gold)
#define COL_CYAN      (uiPalette().cyan)
#define COL_PURPLE    (uiPalette().purple)
#define COL_NIGHT_RED (uiPalette().nightRed)
#define COL_RADIO     (uiPalette().radio)
