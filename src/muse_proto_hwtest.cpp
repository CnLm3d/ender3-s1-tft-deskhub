#include <Arduino.h>
#include <ESP_I2S.h>
#include <esp32-hal-rmt.h>
#include <esp_system.h>
#include <math.h>
#include <soc/gpio_struct.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

// ============================================================================
// RaspiAudio ESP MUSE Proto + Ender 3 S1 (TJC4827X243_011N) 1-Minute HW Test
// ============================================================================

#ifndef MUSE_I2S_BCK_PIN
#define MUSE_I2S_BCK_PIN 5
#endif
#ifndef MUSE_I2S_LRCK_PIN
#define MUSE_I2S_LRCK_PIN 25
#endif
#ifndef MUSE_I2S_DOUT_PIN
#define MUSE_I2S_DOUT_PIN 26
#endif
#ifndef MUSE_AMP_EN_PIN
#define MUSE_AMP_EN_PIN 21
#endif
#ifndef MUSE_AMP_GAIN_PIN
#define MUSE_AMP_GAIN_PIN 23
#endif
#ifndef MUSE_MIC_DIN_PIN
#define MUSE_MIC_DIN_PIN 35
#endif
#ifndef MUSE_NEOPIXEL_PIN
#define MUSE_NEOPIXEL_PIN 22
#endif
#ifndef MUSE_BAT_ADC_PIN
#define MUSE_BAT_ADC_PIN 33
#endif

#ifndef TJC_UART_RX_PIN
#define TJC_UART_RX_PIN 36
#endif
#ifndef TJC_UART_TX_PIN
#define TJC_UART_TX_PIN 4
#endif
#ifndef TJC_ENC_A_PIN
#define TJC_ENC_A_PIN 18
#endif
#ifndef TJC_ENC_B_PIN
#define TJC_ENC_B_PIN 19
#endif
#ifndef TJC_ENC_BTN_PIN
#define TJC_ENC_BTN_PIN 32
#endif
#ifndef TJC_ENCODER_REVERSE
#define TJC_ENCODER_REVERSE 1
#endif

namespace {

constexpr uint8_t TJC_END[3] = {0xFF, 0xFF, 0xFF};
constexpr uint16_t COL_BG      = 0x0841; // Dark slate
constexpr uint16_t COL_PANEL   = 0x10A3; // Card bg
constexpr uint16_t COL_ACCENT  = 0x3C9F; // Sky blue
constexpr uint16_t COL_OK      = 0x2E8C; // Green
constexpr uint16_t COL_WARN    = 0xFD20; // Amber
constexpr uint16_t COL_ERR     = 0xF8A2; // Red
constexpr uint16_t COL_TEXT    = 0xFFFF; // White
constexpr uint16_t COL_MUTED   = 0x9CF3; // Gray

// Gray-code quadrature state transition table
constexpr int8_t ENC_TRANSITIONS[16] = {
     0, -1,  1,  0,
     1,  0,  0, -1,
    -1,  0,  0,  1,
     0,  1, -1,  0
};

enum class GainMode : uint8_t {
    MID_9DB = 0, // Floating / INPUT
    LOW_3DB = 1, // HIGH
    HIGH_15DB = 2 // LOW
};

portMUX_TYPE g_encMux = portMUX_INITIALIZER_UNLOCKED;
volatile uint8_t g_prevEncState = 0;
volatile int8_t g_subSteps = 0;
volatile int16_t g_detents = 0;

int32_t g_encCount = 0;
const char* g_lastEncEvent = "READY";
bool g_btnStableDown = false;
bool g_btnLastRaw = false;
uint32_t g_btnChangeMs = 0;
uint32_t g_btnDownAtMs = 0;
bool g_longFired = false;

bool g_bootStableDown = false;
bool g_bootLastRaw = false;
uint32_t g_bootChangeMs = 0;

bool g_rmtReady = false;
uint8_t g_ledPhase = 0;
GainMode g_gainMode = GainMode::MID_9DB;

I2SClass g_i2s;
bool g_tjcOk = false;
uint32_t g_tjcBaud = 0;
char g_tjcModel[48] = "NONE";
float g_batVoltage = 0.0f;
uint32_t g_lastBatMs = 0;
uint32_t g_lastHeartbeatMs = 0;

static inline uint8_t IRAM_ATTR fastReadPin(int pin) {
    return (pin < 32) ? static_cast<uint8_t>((GPIO.in >> pin) & 1U)
                      : static_cast<uint8_t>((GPIO.in1.val >> (pin - 32)) & 1U);
}

void IRAM_ATTR onEncoderIsr() {
    const uint8_t a = fastReadPin(TJC_ENC_A_PIN);
    const uint8_t b = fastReadPin(TJC_ENC_B_PIN);
    const uint8_t curr = (a << 1) | b;

    portENTER_CRITICAL_ISR(&g_encMux);
    const uint8_t idx = ((g_prevEncState & 0x03) << 2) | curr;
    g_prevEncState = curr;
    const int8_t delta = ENC_TRANSITIONS[idx];
    if (delta != 0) {
        g_subSteps += delta;
        if (g_subSteps >= 4) {
            g_subSteps = 0;
            g_detents += (TJC_ENCODER_REVERSE ? -1 : 1);
        } else if (g_subSteps <= -4) {
            g_subSteps = 0;
            g_detents += (TJC_ENCODER_REVERSE ? 1 : -1);
        }
    }
    portEXIT_CRITICAL_ISR(&g_encMux);
}

void setNeopixel(uint8_t r, uint8_t g, uint8_t b) {
    if (!g_rmtReady) return;
    rmt_data_t sym[24]{};
    const uint8_t grb[3] = {g, r, b}; // WS2812B GRB order at 10 MHz (100 ns tick)
    size_t s = 0;
    for (uint8_t c = 0; c < 3; ++c) {
        const uint8_t v = grb[c];
        for (int8_t bit = 7; bit >= 0; --bit) {
            if ((v >> bit) & 0x01U) {
                sym[s].duration0 = 8;
                sym[s].level0 = 1;
                sym[s].duration1 = 4;
                sym[s].level1 = 0;
            } else {
                sym[s].duration0 = 4;
                sym[s].level0 = 1;
                sym[s].duration1 = 8;
                sym[s].level1 = 0;
            }
            ++s;
        }
    }
    rmtWrite(MUSE_NEOPIXEL_PIN, sym, 24, 40);
}

void cycleNeopixel() {
    g_ledPhase = (g_ledPhase + 1) % 4;
    switch (g_ledPhase) {
        case 0:
            setNeopixel(0, 28, 28);
            Serial.println("[LED] NeoPixel -> CYAN");
            break;
        case 1:
            setNeopixel(32, 0, 0);
            Serial.println("[LED] NeoPixel -> RED");
            break;
        case 2:
            setNeopixel(0, 32, 0);
            Serial.println("[LED] NeoPixel -> GREEN");
            break;
        default:
            setNeopixel(0, 0, 32);
            Serial.println("[LED] NeoPixel -> BLUE");
            break;
    }
}

void applyAmpGain(GainMode mode) {
    g_gainMode = mode;
    switch (mode) {
        case GainMode::MID_9DB:
            pinMode(MUSE_AMP_GAIN_PIN, INPUT);
            Serial.println("[AMP] GAIN=INPUT (~9 dB mid)");
            break;
        case GainMode::LOW_3DB:
            pinMode(MUSE_AMP_GAIN_PIN, OUTPUT);
            digitalWrite(MUSE_AMP_GAIN_PIN, HIGH);
            Serial.println("[AMP] GAIN=HIGH (~3 dB low)");
            break;
        case GainMode::HIGH_15DB:
            pinMode(MUSE_AMP_GAIN_PIN, OUTPUT);
            digitalWrite(MUSE_AMP_GAIN_PIN, LOW);
            Serial.println("[AMP] GAIN=LOW (~15 dB high)");
            break;
    }
}

const char* gainLabel() {
    switch (g_gainMode) {
        case GainMode::MID_9DB:   return "9dB(IN)";
        case GainMode::LOW_3DB:   return "3dB(HI)";
        case GainMode::HIGH_15DB: return "15dB(LO)";
        default:                  return "?";
    }
}

const char* resetReasonStr(esp_reset_reason_t r) {
    switch (r) {
        case ESP_RST_POWERON:  return "POWERON";
        case ESP_RST_EXT:      return "EXT_RST";
        case ESP_RST_SW:       return "SW";
        case ESP_RST_PANIC:    return "PANIC";
        case ESP_RST_INT_WDT:  return "INT_WDT";
        case ESP_RST_TASK_WDT: return "TASK_WDT";
        case ESP_RST_WDT:      return "WDT";
        case ESP_RST_DEEPSLEEP:return "DEEPSLEEP";
        case ESP_RST_BROWNOUT: return "BROWNOUT";
        case ESP_RST_SDIO:     return "SDIO";
        default:               return "OTHER";
    }
}

float readBatteryVoltage() {
    uint32_t sumMv = 0;
    for (int i = 0; i < 16; ++i) {
        sumMv += analogReadMilliVolts(MUSE_BAT_ADC_PIN);
    }
    // RaspiAudio MUSE Proto uses ~1/2 resistor divider on GPIO 33
    const float v = (static_cast<float>(sumMv) / 16.0f) * 2.0f / 1000.0f;
    return v;
}

void playSpeakerChime(bool shortConfirm = false) {
    digitalWrite(MUSE_AMP_EN_PIN, HIGH);
    delay(8);

    g_i2s.setPins(MUSE_I2S_BCK_PIN, MUSE_I2S_LRCK_PIN, MUSE_I2S_DOUT_PIN);
    if (!g_i2s.begin(I2S_MODE_STD, 44100, I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_STEREO)) {
        Serial.println("[I2S] FAIL: TX begin failed");
        digitalWrite(MUSE_AMP_EN_PIN, LOW);
        return;
    }

    const float fullNotes[3] = {523.25f, 659.25f, 783.99f}; // C5, E5, G5
    const float shortNotes[2] = {783.99f, 1046.50f};        // G5, C6
    const float* notes = shortConfirm ? shortNotes : fullNotes;
    const int noteCount = shortConfirm ? 2 : 3;
    const int noteMs = shortConfirm ? 80 : 180;
    const int totalFrames = (44100 * noteMs) / 1000;

    int16_t buf[256];
    for (int n = 0; n < noteCount; ++n) {
        const float f = notes[n];
        int idx = 0;
        while (idx < totalFrames) {
            const int chunk = min(128, totalFrames - idx);
            for (int i = 0; i < chunk; ++i) {
                const float t = static_cast<float>(idx + i) / 44100.0f;
                const float env = 1.0f - (static_cast<float>(idx + i) / static_cast<float>(totalFrames));
                const int16_t s = static_cast<int16_t>(sinf(2.0f * 3.1415926f * f * t) * env * 3800.0f);
                buf[i * 2] = s;
                buf[i * 2 + 1] = s;
            }
            g_i2s.write(reinterpret_cast<const uint8_t*>(buf), static_cast<size_t>(chunk) * 4U);
            idx += chunk;
        }
    }

    g_i2s.end();
    digitalWrite(MUSE_AMP_EN_PIN, LOW);
    Serial.printf("[I2S] Speaker chime OK (%s, gain=%s)\n",
                  shortConfirm ? "confirm" : "3-note", gainLabel());
}

void testMemsMic() {
    g_i2s.setPins(MUSE_I2S_BCK_PIN, MUSE_I2S_LRCK_PIN, -1, MUSE_MIC_DIN_PIN);
    if (!g_i2s.begin(I2S_MODE_STD, 16000, I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_STEREO)) {
        Serial.println("[MIC] FAIL: RX begin failed");
        return;
    }

    int16_t buf[256]{};
    // Discard initial warm-up buffer
    g_i2s.readBytes(reinterpret_cast<char*>(buf), sizeof(buf));
    const size_t got = g_i2s.readBytes(reinterpret_cast<char*>(buf), sizeof(buf));
    g_i2s.end();

    const size_t samples = got / sizeof(int16_t);
    int32_t peak = 0;
    double sumSq = 0.0;
    for (size_t i = 0; i < samples; ++i) {
        const int32_t v = buf[i];
        const int32_t a = (v < 0) ? -v : v;
        if (a > peak) peak = a;
        sumSq += static_cast<double>(v) * static_cast<double>(v);
    }
    const double rms = (samples > 0) ? sqrt(sumSq / static_cast<double>(samples)) : 0.0;
    Serial.printf("[MIC] bytes=%u peak=%ld rms=%.1f\n",
                  static_cast<unsigned>(got), static_cast<long>(peak), rms);
}

void sendTjcCmd(const char* cmd) {
    if (!cmd || !*cmd) return;
    Serial2.print(cmd);
    Serial2.write(TJC_END, 3);
}

void sendTjcCmdf(const char* fmt, ...) {
    char buf[256];
    va_list args;
    va_start(args, fmt);
    const int n = vsnprintf(buf, sizeof(buf), fmt, args);
    va_end(args);
    if (n > 0) {
        sendTjcCmd(buf);
    }
}

bool tryTjcConnect(uint32_t baud, char* modelOut, size_t modelMax) {
    Serial2.updateBaudRate(baud);
    delay(30);
    while (Serial2.available() > 0) Serial2.read();

    Serial2.write(TJC_END, 3);
    Serial2.flush();
    delay(20);
    while (Serial2.available() > 0) Serial2.read();

    Serial2.print("connect");
    Serial2.write(TJC_END, 3);
    Serial2.flush();

    char rx[128]{};
    size_t len = 0;
    const uint32_t deadline = millis() + 260;
    while (millis() < deadline && len < sizeof(rx) - 1) {
        if (Serial2.available() > 0) {
            const uint8_t b = static_cast<uint8_t>(Serial2.read());
            if (b != 0xFF) {
                rx[len++] = (b >= 0x20 && b <= 0x7E) ? static_cast<char>(b) : ' ';
            }
        } else {
            delay(2);
        }
    }
    rx[len] = '\0';

    if (strstr(rx, "comok") != nullptr) {
        if (modelOut && modelMax > 0) {
            modelOut[0] = '\0';
            const char* p = strstr(rx, "TJC");
            if (!p) p = strstr(rx, "NX");
            if (p) {
                size_t k = 0;
                while (p[k] && p[k] != ',' && k + 1 < modelMax) {
                    modelOut[k] = p[k];
                    ++k;
                }
                modelOut[k] = '\0';
            }
            if (modelOut[0] == '\0') {
                strlcpy(modelOut, "USART-HMI", modelMax);
            }
        }
        return true;
    }
    return false;
}

void drawTjcStaticFrame() {
    if (!g_tjcOk) return;
    sendTjcCmd("bkcmd=0");
    sendTjcCmd("page 0");
    Serial2.flush();
    delay(180);

    sendTjcCmd("dim=100");
    sendTjcCmdf("cls %u", COL_BG);
    Serial2.flush();
    delay(40);

    // Header bar
    sendTjcCmdf("fill 0,0,480,44,%u", COL_PANEL);
    sendTjcCmdf("fill 0,44,480,2,%u", COL_ACCENT);
    sendTjcCmdf("xstr 14,8,452,28,2,%u,%u,0,1,3,\"MUSE PROTO HW TEST\"",
                COL_TEXT, COL_PANEL);

    // Status card
    sendTjcCmdf("fill 14,56,452,150,%u", COL_PANEL);
    sendTjcCmdf("draw 14,56,465,205,%u", COL_ACCENT);

    sendTjcCmdf("xstr 26,66,428,22,1,%u,%u,0,1,1,\"EKRAN : %s @ %lu baud\"",
                COL_OK, COL_PANEL, g_tjcModel, static_cast<unsigned long>(g_tjcBaud));
    sendTjcCmdf("xstr 26,94,428,22,1,%u,%u,0,1,1,\"UART2 : RX=GPIO%d  TX=GPIO%d\"",
                COL_TEXT, COL_PANEL, TJC_UART_RX_PIN, TJC_UART_TX_PIN);
    sendTjcCmdf("xstr 26,122,428,22,1,%u,%u,0,1,1,\"I2S   : BCK=%d LRCK=%d DOUT=%d EN=%d\"",
                COL_TEXT, COL_PANEL,
                MUSE_I2S_BCK_PIN, MUSE_I2S_LRCK_PIN, MUSE_I2S_DOUT_PIN, MUSE_AMP_EN_PIN);

    // Footer hint
    sendTjcCmdf("fill 14,218,452,40,%u", COL_PANEL);
    sendTjcCmdf("xstr 24,228,432,20,0,%u,%u,0,1,3,\"Cevir: Sayac | Bas: MAX98357A Bip | Serial: a/g/m/t/l/b\"",
                COL_MUTED, COL_PANEL);
    Serial2.flush();
}

void updateTjcLiveFields() {
    if (!g_tjcOk) return;
    sendTjcCmdf("xstr 26,150,428,22,1,%u,%u,0,1,1,\"ENC   : %ld (%s)  BTN=%s\"",
                COL_WARN, COL_PANEL,
                static_cast<long>(g_encCount),
                g_lastEncEvent,
                g_btnStableDown ? "DOWN" : "UP");
    sendTjcCmdf("xstr 26,178,428,22,1,%u,%u,0,1,1,\"BAT   : %.2fV  GAIN=%s  PSRAM=%luKB\"",
                COL_ACCENT, COL_PANEL,
                g_batVoltage,
                gainLabel(),
                static_cast<unsigned long>(ESP.getPsramSize() / 1024U));
    Serial2.flush();
}

bool probeTjcDisplay() {
    Serial2.setTxBufferSize(2048);
    Serial2.begin(921600, SERIAL_8N1, TJC_UART_RX_PIN, TJC_UART_TX_PIN);
    delay(300);

    const uint32_t probeBauds[] = {921600, 256000, 115200, 9600, 57600, 38400};
    char model[48]{};
    uint32_t foundBaud = 0;

    for (uint32_t b : probeBauds) {
        if (tryTjcConnect(b, model, sizeof(model))) {
            foundBaud = b;
            break;
        }
    }

    if (foundBaud == 0) {
        g_tjcOk = false;
        g_tjcBaud = 0;
        strlcpy(g_tjcModel, "NO_RESPONSE", sizeof(g_tjcModel));
        Serial.println("[TJC] FAIL: no 'comok' response on any baud (921600..9600)");
        Serial.println("[TJC] Check: VCC->5V, GND->GND, Display TX->GPIO36, Display RX->GPIO4, and deskhub.tft flashed");
        return false;
    }

    g_tjcBaud = foundBaud;
    if (foundBaud != 921600) {
        Serial2.print("baud=921600");
        Serial2.write(TJC_END, 3);
        Serial2.flush();
        delay(80);
        if (tryTjcConnect(921600, model, sizeof(model))) {
            g_tjcBaud = 921600;
        } else {
            Serial2.updateBaudRate(foundBaud);
            delay(30);
            Serial2.print("baud=256000");
            Serial2.write(TJC_END, 3);
            Serial2.flush();
            delay(80);
            if (tryTjcConnect(256000, model, sizeof(model))) {
                g_tjcBaud = 256000;
            } else {
                g_tjcBaud = foundBaud;
            }
        }
    }
    Serial2.updateBaudRate(g_tjcBaud);
    delay(20);

    g_tjcOk = true;
    strlcpy(g_tjcModel, model, sizeof(g_tjcModel));
    Serial.printf("[TJC] OK: model='%s' baud=%lu (initial=%lu)\n",
                  g_tjcModel,
                  static_cast<unsigned long>(g_tjcBaud),
                  static_cast<unsigned long>(foundBaud));
    drawTjcStaticFrame();
    updateTjcLiveFields();
    return true;
}

void dumpTjcIncomingBytes() {
    if (!g_tjcOk) {
        while (Serial2.available() > 0) Serial2.read();
        return;
    }
    while (Serial2.available() > 0) {
        Serial.print("[TJC RX]");
        uint8_t count = 0;
        while (Serial2.available() > 0 && count < 24) {
            const uint8_t b = static_cast<uint8_t>(Serial2.read());
            Serial.printf(" %02X", b);
            ++count;
        }
        Serial.println();
    }
}

void printPinSnapshot() {
    Serial.printf("[PINS] A(%d)=%u B(%d)=%u ENT(%d)=%u RX(%d)=%u BOOT(0)=%u\n",
                  TJC_ENC_A_PIN, fastReadPin(TJC_ENC_A_PIN),
                  TJC_ENC_B_PIN, fastReadPin(TJC_ENC_B_PIN),
                  TJC_ENC_BTN_PIN, fastReadPin(TJC_ENC_BTN_PIN),
                  TJC_UART_RX_PIN, fastReadPin(TJC_UART_RX_PIN),
                  fastReadPin(0));
}

void printHelp() {
    Serial.println();
    Serial.println("=== ESP MUSE PROTO + TJC4827X243_011N HW TEST ===");
    Serial.printf("Chip=%s Rev=%d Reset=%s Flash=%luMB PSRAM=%s (%lu bytes)\n",
                  ESP.getChipModel(),
                  ESP.getChipRevision(),
                  resetReasonStr(esp_reset_reason()),
                  static_cast<unsigned long>(ESP.getFlashChipSize() / (1024UL * 1024UL)),
                  psramFound() ? "OK" : "NONE",
                  static_cast<unsigned long>(ESP.getPsramSize()));
    Serial.printf("Pins: TJC_RX=%d TJC_TX=%d | ENC_A=%d ENC_B=%d ENC_ENT=%d | BOOT=0\n",
                  TJC_UART_RX_PIN, TJC_UART_TX_PIN,
                  TJC_ENC_A_PIN, TJC_ENC_B_PIN, TJC_ENC_BTN_PIN);
    Serial.printf("Pins: I2S_BCK=%d LRCK=%d DOUT=%d AMP_EN=%d GAIN=%d | MIC_DIN=%d NEOPIXEL=%d BAT_ADC=%d\n",
                  MUSE_I2S_BCK_PIN, MUSE_I2S_LRCK_PIN, MUSE_I2S_DOUT_PIN,
                  MUSE_AMP_EN_PIN, MUSE_AMP_GAIN_PIN,
                  MUSE_MIC_DIN_PIN, MUSE_NEOPIXEL_PIN, MUSE_BAT_ADC_PIN);
    Serial.println("Commands (115200): [a] speaker chime | [g] cycle gain | [m] MEMS mic | [t] re-probe TJC | [l] NeoPixel | [b] BAT ADC | [p] pins | [h] help");
    Serial.println();
}

void handleSerialCmds() {
    while (Serial.available() > 0) {
        const char ch = static_cast<char>(Serial.read());
        switch (ch) {
            case 'a':
            case 'A':
                playSpeakerChime(false);
                break;
            case 'g':
            case 'G': {
                const uint8_t next = (static_cast<uint8_t>(g_gainMode) + 1) % 3;
                applyAmpGain(static_cast<GainMode>(next));
                playSpeakerChime(true);
                updateTjcLiveFields();
                break;
            }
            case 'm':
            case 'M':
                testMemsMic();
                break;
            case 't':
            case 'T':
                probeTjcDisplay();
                break;
            case 'l':
            case 'L':
                cycleNeopixel();
                break;
            case 'b':
            case 'B':
                g_batVoltage = readBatteryVoltage();
                Serial.printf("[BAT] GPIO%d = %.3f V\n", MUSE_BAT_ADC_PIN, g_batVoltage);
                updateTjcLiveFields();
                break;
            case 'p':
            case 'P':
                printPinSnapshot();
                break;
            case 'h':
            case 'H':
            case '?':
                printHelp();
                break;
            default:
                break;
        }
    }
}

void pollInputs() {
    const uint32_t now = millis();
    bool uiChanged = false;

    // 1. Rotary quadrature detents
    int16_t det = 0;
    portENTER_CRITICAL(&g_encMux);
    det = g_detents;
    g_detents = 0;
    portEXIT_CRITICAL(&g_encMux);

    if (det != 0) {
        g_encCount += det;
        g_lastEncEvent = (det > 0) ? "CW" : "CCW";
        Serial.printf("[ENC] %s (%+d) -> count=%ld\n",
                      g_lastEncEvent, static_cast<int>(det), static_cast<long>(g_encCount));
        uiChanged = true;
    }

    // 2. Encoder ENT button (active LOW)
    const bool rawEntDown = (fastReadPin(TJC_ENC_BTN_PIN) == 0);
    if (rawEntDown != g_btnLastRaw) {
        g_btnLastRaw = rawEntDown;
        g_btnChangeMs = now;
    }
    if ((now - g_btnChangeMs) >= 25 && rawEntDown != g_btnStableDown) {
        g_btnStableDown = rawEntDown;
        if (g_btnStableDown) {
            g_btnDownAtMs = now;
            g_longFired = false;
            g_lastEncEvent = "ENT_DOWN";
            Serial.println("[ENC] ENT_DOWN (GPIO32=0) -> 2-note confirm");
            Serial.flush();
            playSpeakerChime(true);
        } else {
            g_lastEncEvent = g_longFired ? "ENT_LONG_UP" : "ENT_UP";
            Serial.printf("[ENC] %s\n", g_lastEncEvent);
        }
        uiChanged = true;
    } else if (g_btnStableDown && !g_longFired && (now - g_btnDownAtMs) >= 700) {
        g_longFired = true;
        g_lastEncEvent = "ENT_LONG";
        Serial.println("[ENC] ENT LONG PRESS");
        uiChanged = true;
    }

    // 3. Onboard BOOT / User button (GPIO 0)
    const bool rawBootDown = (fastReadPin(0) == 0);
    if (rawBootDown != g_bootLastRaw) {
        g_bootLastRaw = rawBootDown;
        g_bootChangeMs = now;
    }
    if ((now - g_bootChangeMs) >= 25 && rawBootDown != g_bootStableDown) {
        g_bootStableDown = rawBootDown;
        if (g_bootStableDown) {
            Serial.println("[BTN] Onboard GPIO0 pressed -> cycling NeoPixel + chime");
            cycleNeopixel();
            playSpeakerChime(true);
        }
    }

    if (uiChanged) {
        updateTjcLiveFields();
    }
}

} // namespace

void setup() {
    Serial.begin(115200);
    delay(250);

    // Amplifier shutdown & gain
    pinMode(MUSE_AMP_EN_PIN, OUTPUT);
    digitalWrite(MUSE_AMP_EN_PIN, LOW);
    applyAmpGain(GainMode::MID_9DB);

    // NeoPixel (WS2812B on GPIO 22)
    g_rmtReady = rmtInit(MUSE_NEOPIXEL_PIN, RMT_TX_MODE, RMT_MEM_NUM_BLOCKS_1, 10000000UL);
    if (g_rmtReady) {
        rmtSetEOT(MUSE_NEOPIXEL_PIN, 0);
        setNeopixel(32, 0, 0); delay(160);
        setNeopixel(0, 32, 0); delay(160);
        setNeopixel(0, 0, 32); delay(160);
        setNeopixel(0, 28, 28);
        Serial.printf("[LED] NeoPixel GPIO%d RMT OK\n", MUSE_NEOPIXEL_PIN);
    } else {
        Serial.printf("[LED] FAIL: NeoPixel GPIO%d RMT init\n", MUSE_NEOPIXEL_PIN);
    }

    // Battery ADC (GPIO 33)
    pinMode(MUSE_BAT_ADC_PIN, INPUT);
    analogSetPinAttenuation(MUSE_BAT_ADC_PIN, ADC_11db);
    g_batVoltage = readBatteryVoltage();

    // Encoder + Boot button
    pinMode(TJC_ENC_A_PIN, INPUT_PULLUP);
    pinMode(TJC_ENC_B_PIN, INPUT_PULLUP);
    pinMode(TJC_ENC_BTN_PIN, INPUT_PULLUP);
    pinMode(0, INPUT_PULLUP);

    const uint8_t a = fastReadPin(TJC_ENC_A_PIN);
    const uint8_t b = fastReadPin(TJC_ENC_B_PIN);
    const uint8_t ent = fastReadPin(TJC_ENC_BTN_PIN);
    g_prevEncState = (a << 1) | b;
    attachInterrupt(digitalPinToInterrupt(TJC_ENC_A_PIN), onEncoderIsr, CHANGE);
    attachInterrupt(digitalPinToInterrupt(TJC_ENC_B_PIN), onEncoderIsr, CHANGE);

    printHelp();
    Serial.printf("[BAT] Initial GPIO%d = %.3f V\n", MUSE_BAT_ADC_PIN, g_batVoltage);
    Serial.printf("[ENC] Initial state A(%d)=%u B(%d)=%u ENT(%d)=%u\n",
                  TJC_ENC_A_PIN, a, TJC_ENC_B_PIN, b, TJC_ENC_BTN_PIN, ent);

    // 1. Test MAX98357A speaker
    playSpeakerChime(false);

    // 2. Test TJC4827X243_011N display + 921600 baud handshake
    probeTjcDisplay();

    g_lastBatMs = millis();
    g_lastHeartbeatMs = millis();
}

void loop() {
    handleSerialCmds();
    pollInputs();
    dumpTjcIncomingBytes();

    const uint32_t now = millis();
    if ((now - g_lastBatMs) >= 3000UL) {
        g_lastBatMs = now;
        g_batVoltage = readBatteryVoltage();
        updateTjcLiveFields();
    }
    if ((now - g_lastHeartbeatMs) >= 5000UL) {
        g_lastHeartbeatMs = now;
        Serial.printf("[ALIVE] tjc=%s(%lu) enc=%ld bat=%.2fV A=%u B=%u ENT=%u RX36=%u heap=%lu psramFree=%lu\n",
                      g_tjcOk ? "OK" : "FAIL",
                      static_cast<unsigned long>(g_tjcBaud),
                      static_cast<long>(g_encCount),
                      g_batVoltage,
                      fastReadPin(TJC_ENC_A_PIN),
                      fastReadPin(TJC_ENC_B_PIN),
                      fastReadPin(TJC_ENC_BTN_PIN),
                      fastReadPin(TJC_UART_RX_PIN),
                      static_cast<unsigned long>(ESP.getFreeHeap()),
                      static_cast<unsigned long>(ESP.getFreePsram()));
    }
    delay(5);
}
