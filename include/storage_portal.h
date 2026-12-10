#pragma once
#include "types.h"
#ifndef DISPLAY_TJC_480X272
#include <TFT_eSPI.h>
#endif

void loadDefaultRadioStations(DeviceConfig& cfg);
void saveRadioStations(const DeviceConfig& cfg);

void loadConfig(DeviceConfig& cfg);
void saveConfig(const DeviceConfig& cfg);
bool needsSetup(const DeviceConfig& cfg);
bool upsertSavedWifi(DeviceConfig& cfg, const char* ssid, const char* pass, bool makePrimary = true);
bool removeSavedWifi(DeviceConfig& cfg, uint8_t idx);

#ifdef DISPLAY_TJC_480X272
void runSetupPortal(DeviceConfig& cfg);
#else
void runSetupPortal(TFT_eSPI& tft, DeviceConfig& cfg);

bool loadTouchCal(uint16_t cal[5]);
void saveTouchCal(const uint16_t cal[5]);
void runTouchCalibration(TFT_eSPI& tft);
#endif
