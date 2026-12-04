#include "encoder_input.h"

#ifdef DISPLAY_TJC_480X272

#include "config.h"
#include <Arduino.h>
#include <soc/gpio_struct.h>

namespace {

constexpr uint32_t BTN_DEBOUNCE_MS     = 25;
constexpr uint32_t BTN_DOUBLE_CLICK_MS = 270;
constexpr uint32_t BTN_LONG_PRESS_MS   = 650;
constexpr uint32_t BOOT_PORTAL_MS      = 1500;

// Gray-code quadrature state transition table
constexpr int8_t ENC_TRANSITIONS[16] = {
     0, -1,  1,  0,
     1,  0,  0, -1,
    -1,  0,  0,  1,
     0,  1, -1,  0
};

portMUX_TYPE g_encMux = portMUX_INITIALIZER_UNLOCKED;
volatile uint8_t g_prevState = 0;
volatile int8_t  g_subSteps  = 0;
volatile int16_t g_detents   = 0;

bool     g_btnStableDown       = false;
bool     g_btnLastRaw          = false;
bool     g_longFired           = false;
bool     g_btnComboUsed        = false;
bool     g_clickPending        = false;
uint32_t g_btnRawChangeMs      = 0;
uint32_t g_btnDownAtMs         = 0;
uint32_t g_firstClickReleaseMs = 0;

uint8_t  g_lastLogState        = 0xFF;
uint32_t g_bootDownAtMs        = 0;
bool     g_bootFired           = false;
bool     g_pttMode             = false;

static inline uint8_t IRAM_ATTR fastReadPin(int pin) {
    return (pin < 32) ? static_cast<uint8_t>((GPIO.in >> pin) & 1U)
                      : static_cast<uint8_t>((GPIO.in1.val >> (pin - 32)) & 1U);
}

void IRAM_ATTR onEncoderIsr() {
    const uint8_t a = fastReadPin(TJC_ENC_A_PIN);
    const uint8_t b = fastReadPin(TJC_ENC_B_PIN);
    const uint8_t curr = (a << 1) | b;

    portENTER_CRITICAL_ISR(&g_encMux);
    const uint8_t idx = ((g_prevState & 0x03) << 2) | curr;
    g_prevState = curr;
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

} // namespace

void encoderInit() {
    pinMode(TJC_ENC_A_PIN, INPUT_PULLUP);
    pinMode(TJC_ENC_B_PIN, INPUT_PULLUP);
    pinMode(TJC_ENC_BTN_PIN, INPUT_PULLUP);
    pinMode(0, INPUT_PULLUP);

    if (TJC_BEEP_PIN > 0) {
        pinMode(TJC_BEEP_PIN, OUTPUT);
        digitalWrite(TJC_BEEP_PIN, LOW);
    }

    const uint8_t a = fastReadPin(TJC_ENC_A_PIN);
    const uint8_t b = fastReadPin(TJC_ENC_B_PIN);
    const uint8_t ent = fastReadPin(TJC_ENC_BTN_PIN);
    g_prevState = (a << 1) | b;
    g_subSteps = 0;
    g_detents = 0;

    g_btnStableDown = (ent == 0);
    g_btnLastRaw = g_btnStableDown;
    g_longFired = false;
    g_btnComboUsed = false;
    g_clickPending = false;
    g_btnRawChangeMs = millis();
    g_btnDownAtMs = millis();
    g_firstClickReleaseMs = 0;
    g_lastLogState = (a << 2) | (b << 1) | ent;

    Serial.printf("[ENC] init A(%d)=%u B(%d)=%u ENT(%d)=%u\n",
                  TJC_ENC_A_PIN, a, TJC_ENC_B_PIN, b, TJC_ENC_BTN_PIN, ent);

    attachInterrupt(digitalPinToInterrupt(TJC_ENC_A_PIN), onEncoderIsr, CHANGE);
    attachInterrupt(digitalPinToInterrupt(TJC_ENC_B_PIN), onEncoderIsr, CHANGE);
}

bool encoderIsButtonPressedNow() {
    if (digitalRead(TJC_ENC_BTN_PIN) != LOW) {
        return false;
    }
    delay(15);
    return (digitalRead(TJC_ENC_BTN_PIN) == LOW);
}

bool encoderIsButtonStableDown() {
    return g_btnStableDown;
}

void encoderSetPttMode(bool enabled) {
    g_pttMode = enabled;
}

void encoderSuppressNextClick() {
    g_longFired = true;
    g_clickPending = false;
}

void encoderClearPending() {
    portENTER_CRITICAL(&g_encMux);
    g_detents = 0;
    portEXIT_CRITICAL(&g_encMux);
}

bool encoderHasPendingInput() {
    portENTER_CRITICAL(&g_encMux);
    const bool hasRot = (g_detents != 0);
    portEXIT_CRITICAL(&g_encMux);
    return hasRot || (fastReadPin(TJC_ENC_BTN_PIN) == 0);
}

bool encoderPollBootPortal(uint32_t nowMs) {
    if (digitalRead(0) == LOW) {
        if (g_bootDownAtMs == 0) {
            g_bootDownAtMs = nowMs;
            g_bootFired = false;
        } else if (!g_bootFired && (nowMs - g_bootDownAtMs) >= BOOT_PORTAL_MS) {
            g_bootFired = true;
            Serial.println("[ENC] BOOT(GPIO0) long press -> portal");
            return true;
        }
    } else {
        g_bootDownAtMs = 0;
        g_bootFired = false;
    }
    return false;
}

EncoderEvent encoderPoll() {
    const uint32_t now = millis();

    const uint8_t rawState = (fastReadPin(TJC_ENC_A_PIN) << 2) |
                             (fastReadPin(TJC_ENC_B_PIN) << 1) |
                             fastReadPin(TJC_ENC_BTN_PIN);
    if (rawState != g_lastLogState) {
        g_lastLogState = rawState;
        Serial.printf("[ENC] raw A=%u B=%u ENT=%u\n",
                      (rawState >> 2) & 1U, (rawState >> 1) & 1U, rawState & 1U);
    }

    // 1. Check press+rotate combo before button click/long-press triggers
    const bool rawDown = ((rawState & 1U) == 0);
    if (!rawDown && !g_btnStableDown) {
        g_btnComboUsed = false;
    }

    if (g_btnStableDown || rawDown) {
        int16_t comboDet = 0;
        portENTER_CRITICAL(&g_encMux);
        comboDet = g_detents;
        if (comboDet != 0) {
            g_detents = 0;
        }
        portEXIT_CRITICAL(&g_encMux);

        if (comboDet != 0) {
            g_btnComboUsed = true;
            g_longFired = true;
            g_clickPending = false;
            if (comboDet < 0) {
                const int8_t clamped = static_cast<int8_t>(min<int16_t>(-comboDet, 12));
                Serial.printf("[ENC] ev=PRESS_CCW steps=%d\n", clamped);
                return {EncoderEventType::PRESS_CCW, clamped};
            }
            const int8_t clamped = static_cast<int8_t>(min<int16_t>(comboDet, 12));
            Serial.printf("[ENC] ev=PRESS_CW steps=%d\n", clamped);
            return {EncoderEventType::PRESS_CW, clamped};
        }
    }

    // 2. Check button state with debounce + click / double-click / long-press detection
    if (rawDown != g_btnLastRaw) {
        g_btnLastRaw = rawDown;
        g_btnRawChangeMs = now;
    }

    if ((now - g_btnRawChangeMs) >= BTN_DEBOUNCE_MS) {
        if (rawDown != g_btnStableDown) {
            g_btnStableDown = rawDown;
            if (g_btnStableDown) {
                g_btnDownAtMs = now;
                g_longFired = false;
            } else {
                const bool skipClick = g_longFired || g_btnComboUsed;
                g_btnComboUsed = false;
                if (!skipClick) {
                    if (g_clickPending) {
                        g_clickPending = false;
                        Serial.println("[ENC] ev=DOUBLE_CLICK");
                        return {EncoderEventType::DOUBLE_CLICK, 0};
                    }
                    g_clickPending = true;
                    g_firstClickReleaseMs = now;
                }
            }
        } else if (!g_pttMode && g_btnStableDown && !g_longFired && !g_btnComboUsed && (now - g_btnDownAtMs) >= BTN_LONG_PRESS_MS) {
            g_longFired = true;
            g_clickPending = false;
            Serial.println("[ENC] ev=LONG_PRESS");
            return {EncoderEventType::LONG_PRESS, 0};
        }
    }

    if (g_clickPending && !g_btnStableDown && (now - g_firstClickReleaseMs) >= BTN_DOUBLE_CLICK_MS) {
        g_clickPending = false;
        Serial.println("[ENC] ev=CLICK");
        return {EncoderEventType::CLICK, 0};
    }

    // 2. Drain accumulated rotary detents
    int16_t det = 0;
    portENTER_CRITICAL(&g_encMux);
    det = g_detents;
    g_detents = 0;
    portEXIT_CRITICAL(&g_encMux);

    if (det > 0) {
        const int8_t clamped = static_cast<int8_t>(min<int16_t>(det, 12));
        Serial.printf("[ENC] ev=CW steps=%d\n", clamped);
        return {EncoderEventType::CW, clamped};
    }
    if (det < 0) {
        const int8_t clamped = static_cast<int8_t>(min<int16_t>(-det, 12));
        Serial.printf("[ENC] ev=CCW steps=%d\n", clamped);
        return {EncoderEventType::CCW, clamped};
    }

    return {EncoderEventType::NONE, 0};
}

void encoderFeedbackBeep(uint8_t buzzerPin, EncoderEventType evType) {
    if (buzzerPin == 0) return;
    switch (evType) {
        case EncoderEventType::CLICK:
            tone(buzzerPin, 3100, 12);
            break;
        case EncoderEventType::DOUBLE_CLICK:
            tone(buzzerPin, 2700, 12);
            delay(24);
            tone(buzzerPin, 3600, 16);
            break;
        case EncoderEventType::LONG_PRESS:
            tone(buzzerPin, 2200, 45);
            break;
        case EncoderEventType::PRESS_CCW:
            tone(buzzerPin, 1900, 22);
            break;
        case EncoderEventType::PRESS_CW:
            tone(buzzerPin, 2600, 14);
            break;
        case EncoderEventType::CW:
        case EncoderEventType::CCW:
            tone(buzzerPin, 3400, 8);
            break;
        default:
            break;
    }
}

#endif // DISPLAY_TJC_480X272
