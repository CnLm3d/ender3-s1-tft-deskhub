#pragma once
#include "types.h"
#include <stdint.h>

void aiInit(const DeviceConfig& cfg);
void aiUpdateConfig(const DeviceConfig& cfg);
void aiStartTask();

void aiStartRecording();
void aiStopRecording(bool sendToApi);
void aiCancel();

bool aiCopyState(AiState& out);
AiStatus aiGetStatus();
uint8_t aiGetAudioLevel();
bool aiRunSelfTest(String& reportJsonOut,
                   const char* overrideModel = nullptr,
                   uint32_t timeoutMs = 25000,
                   const char* thinkingLevel = "none",
                   bool testTts = false);
