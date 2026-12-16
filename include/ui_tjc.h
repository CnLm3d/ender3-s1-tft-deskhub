#pragma once
#include "types.h"
#include <stdint.h>

void uiTjcSplashRun();
void uiTjcSplashStatus(const char* subText);
void uiTjcDrawPortalScreen(const char* apName, const char* ipStr);
void uiTjcDrawWifiWarnScreen(const char* detailText, uint8_t secsLeft, uint8_t totalSecs, bool fullRedraw = true);
void uiTjcDrawOtaScreen(uint8_t pct, const char* msg);
void uiTjcDrawUpdatePrompt(const FirmwareUpdateInfo& upd, uint8_t focusBtn);

void uiTjcClockEnter(const DeviceConfig& cfg, const WeatherData& wx);
void uiTjcClockTick(const DeviceConfig& cfg, const WeatherData& wx, bool fetching);

void uiTjcWeatherDraw(const DeviceConfig& cfg, const WeatherData& wx, bool fetching);
void uiTjcWeatherDrawHourly(const DeviceConfig& cfg, const WeatherData& wx, uint8_t dayIdx, bool fetching);

void uiTjcMarketDraw(const DeviceConfig& cfg, const MarketData& mk, uint8_t focusRow, bool fetching);
void uiTjcMarketUpdateHighlight(const MarketData& mk, uint8_t prevRow, uint8_t newRow);

void uiTjcWorldDraw(const DeviceConfig& cfg, bool fetching);

void uiTjcAlarmDraw(const DeviceConfig& cfg, uint8_t selectedIdx, int8_t editIdx, uint8_t editField, bool controlActive, bool fetching);
void uiTjcAlarmRingingDraw(const AlarmItem& alarm, bool invertPhase, bool fullRedraw = true, const char* soundSub = nullptr);

void uiTjcNewsDraw(const NewsData& news, uint8_t itemIdx, bool controlActive, bool fetching);

void uiTjcMusicDraw(const DeviceConfig& cfg, const RadioState& radio, uint8_t selectedStationIdx, bool volMode, bool controlActive, bool fetching);
void uiTjcMusicDrawMeter(const RadioState& radio);
void uiTjcMusicDrawVolume(uint8_t volume, bool volMode);
void uiTjcDrawVolumeBanner(uint8_t volume);

void uiTjcMenuDraw(const DeviceConfig& cfg, uint8_t selectedIdx, bool hasUpdate);
void uiTjcMenuUpdateFocus(const DeviceConfig& cfg, uint8_t prevIdx, uint8_t newIdx, bool hasUpdate);

void uiTjcSettingsDraw(const DeviceConfig& cfg, const FirmwareUpdateInfo& upd, uint8_t selectedIdx, bool briEditMode = false);
void uiTjcNightDraw(const DeviceConfig& cfg, const WeatherData& wx);

void uiTjcAiDraw(const DeviceConfig& cfg, const AiState& ai, int16_t scrollLine);
void uiTjcAiDrawMeter(const AiState& ai);
