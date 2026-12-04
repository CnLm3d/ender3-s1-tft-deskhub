#pragma once
#include "types.h"
#include <stdint.h>

void radioInit(const DeviceConfig& cfg);
void radioUpdateStations(const DeviceConfig& cfg);
void radioStartTask();

void radioPlay(uint8_t idx);
void radioStop();
void radioToggle();
void radioNext();
void radioPrev();
void radioSetVolume(uint8_t vol);

bool radioIsPlaying();
bool radioCopyState(RadioState& out);
void audioPlayChime();

#ifdef ESP_MUSE_PROTO
struct MicTestResult {
    bool ok;
    char chan[8];
    int32_t peakL;
    int32_t peakR;
    float rmsL;
    float rmsR;
    uint32_t frames;
};
bool audioRunMicEchoTest(MicTestResult& out);
#endif
