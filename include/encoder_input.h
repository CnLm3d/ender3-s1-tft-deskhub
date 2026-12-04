#pragma once
#include <stdint.h>

enum class EncoderEventType : uint8_t {
    NONE = 0,
    CW,
    CCW,
    CLICK,
    DOUBLE_CLICK,
    LONG_PRESS,
    PRESS_CW,
    PRESS_CCW
};

struct EncoderEvent {
    EncoderEventType type;
    int8_t steps;
};

void encoderInit();
EncoderEvent encoderPoll();
void encoderClearPending();
bool encoderHasPendingInput();
bool encoderIsButtonPressedNow();
bool encoderIsButtonStableDown();
void encoderSetPttMode(bool enabled);
void encoderSuppressNextClick();
bool encoderPollBootPortal(uint32_t nowMs);
void encoderFeedbackBeep(uint8_t buzzerPin, EncoderEventType evType);
