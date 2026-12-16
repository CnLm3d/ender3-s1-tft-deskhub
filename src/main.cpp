#include "ai_assistant.h"
#include "audio_radio.h"
#include "battery.h"
#include "config.h"
#include "ext_buttons.h"
#include "led_strip.h"
#include "light_sensor.h"
#include "net_services.h"
#include "storage_portal.h"
#include "types.h"
#include "ui_pomodoro.h"
#include "web_ui.h"
#include <Arduino.h>
#include <WiFi.h>
#include <time.h>

#ifdef DISPLAY_TJC_480X272
#include "encoder_input.h"
#include "tjc_display.h"
#include "ui_tjc.h"
#else
#include "fonts/SegoeUI14TR.h"
#include "fonts/SegoeUIBold18TR.h"
#include "touch_input.h"
#include "ui_alarm.h"
#include "ui_clock.h"
#include "ui_common.h"
#include "ui_market.h"
#include "ui_music.h"
#include "ui_news.h"
#include "ui_splash.h"
#include "ui_weather.h"
#include "ui_world.h"
#include <TFT_eSPI.h>
#endif

namespace {
#ifndef DISPLAY_TJC_480X272
TFT_eSPI tft;
#endif
DeviceConfig g_cfg{};
WeatherData g_wx{};
NewsData g_news{};
MarketData g_mk{};
PomodoroState g_pomo{};
RadioState g_radio{};
FirmwareUpdateInfo g_upd{};

PageId g_page = PageId::CLOCK;
int8_t g_alarmEditIdx = -1;
int8_t g_wxDetailDay = -1;
uint8_t g_newsIdx = 0;
uint32_t g_newsCycleMs = 0;
uint32_t g_lastUiPollMs = 0;
uint32_t g_lastWxMs = 0;
uint32_t g_lastNewsMs = 0;
uint32_t g_lastMkMs = 0;
uint32_t g_lastRadioUpdatedMs = 0;
uint32_t g_lastUpdMs = 0;
uint32_t g_lastChimeMs = 0;
int g_lastWorldMin = -1;
int g_lastNightMin = -1;
int g_lastTopBarMin = -1;
bool g_lastFetching = false;
bool g_dirty = true;
bool g_webStarted = false;
bool g_draggingSlider = false;
bool g_updatePromptOpen = false;
bool g_updatePromptAutoShown = false;
uint8_t g_sliderPreviewIdx = 0;
uint32_t g_autoCycleLastMs = 0;
uint8_t g_marketFocusRow = 0;
uint32_t g_marketFocusMs = 0;

// Alarm ringing & snooze state
int8_t g_ringingIdx = -1;
int g_lastAlarmCheckMin = -1;
int8_t g_snoozeIdx = -1;
uint32_t g_snoozeUntilMs = 0;
uint32_t g_lastRingFlashMs = 0;
bool g_ringInvert = false;
uint32_t g_alarmStartMs = 0;
uint8_t g_alarmSavedVol = 70;
uint8_t g_alarmLastRampVol = 0;

// Hourly chime & deferred volume save state
int g_lastHourlyKey = -1;
bool g_hourlyResumeRadio = false;
uint8_t g_hourlyRadioIdx = 0;
uint32_t g_lastSeenAiJobMs = 0;
uint32_t g_volSaveAtMs = 0;
bool g_volSavePending = false;

// Night mode wake override (touch wakes for 2 minutes)
uint32_t g_nightWakeUntilMs = 0;

#ifdef DISPLAY_TJC_480X272
uint8_t g_tjcMenuIdx = 0;
uint8_t g_tjcSettingsIdx = 0;
bool g_tjcBriEditMode = false;
uint8_t g_tjcAlarmSelIdx = 0;
uint8_t g_tjcAlarmEditField = 0;
uint8_t g_tjcRadioSelIdx = 0;
bool g_tjcRadioVolMode = false;
bool g_tjcPageControlActive = false;
uint8_t g_tjcUpdFocusBtn = 1;
uint32_t g_volBannerClearAtMs = 0;
AiState g_ai{};
uint32_t g_lastAiUpdatedMs = 0;
int16_t g_aiScrollLine = 0;
uint32_t g_aiPttPressStartMs = 0;
bool g_aiPttRecording = false;
bool g_extPttRecording = false;
uint32_t g_ringPttDownMs = 0;
bool g_ringPttConsumed = false;
bool g_globalPttActive = false;
PageId g_globalPttReturnPage = PageId::CLOCK;
bool g_globalPttResumeRadio = false;
uint8_t g_globalPttRadioIdx = 0;
bool g_globalPttActionChangedPage = false;
bool g_globalPttActionChangedRadio = false;
uint32_t g_globalPttReturnAtMs = 0;
#endif

void showSplash(const char* subText) {
#ifdef DISPLAY_TJC_480X272
    uiTjcSplashStatus(subText);
#else
    uiBootSplashStatus(tft, subText);
#endif
}

void connectWifiWithUi() {
    WiFi.mode(WIFI_STA);
    WiFi.setAutoReconnect(true);

    struct WifiCand {
        uint8_t idx;
        bool visible;
        int32_t rssi;
    };
    const uint8_t wCnt = min<uint8_t>(g_cfg.wifiCount, static_cast<uint8_t>(MAX_SAVED_WIFIS));
    WifiCand cands[MAX_SAVED_WIFIS]{};
    uint8_t candN = 0;

    if (wCnt > 0) {
        showSplash("Kayıtlı Wi-Fi ağları taranıyor...");
        const int scanN = WiFi.scanNetworks(false, false);
        for (uint8_t i = 0; i < wCnt; ++i) {
            int32_t bestRssi = -999;
            bool vis = false;
            for (int k = 0; k < scanN; ++k) {
                if (WiFi.SSID(k) == g_cfg.savedWifis[i].ssid) {
                    const int32_t r = WiFi.RSSI(k);
                    if (!vis || r > bestRssi) bestRssi = r;
                    vis = true;
                }
            }
            cands[candN++] = {i, vis, bestRssi};
        }
        WiFi.scanDelete();

        // Sort visible networks first, strongest RSSI first
        for (uint8_t i = 0; i < candN; ++i) {
            for (uint8_t j = i + 1; j < candN; ++j) {
                const bool swapIt = (cands[j].visible && !cands[i].visible) ||
                                    (cands[j].visible == cands[i].visible && cands[j].rssi > cands[i].rssi);
                if (swapIt) {
                    const WifiCand tmp = cands[i];
                    cands[i] = cands[j];
                    cands[j] = tmp;
                }
            }
        }
    }

    auto checkBootPortal = [&]() {
#ifdef DISPLAY_TJC_480X272
        if (encoderIsButtonPressedNow() || (!extButtonsUsesPin(0) && digitalRead(0) == LOW)) {
            delay(350);
            if (encoderIsButtonPressedNow() || (!extButtonsUsesPin(0) && digitalRead(0) == LOW)) {
                runSetupPortal(g_cfg);
            }
        }
#else
        if (touchIsPressedNow(tft)) {
            delay(350);
            if (touchIsPressedNow(tft)) {
                runSetupPortal(tft, g_cfg);
            }
        }
#endif
    };

    int8_t connectedCandIdx = -1;
    const uint8_t attempts = (candN > 0) ? candN : 1;
    for (uint8_t a = 0; a < attempts && WiFi.status() != WL_CONNECTED; ++a) {
        const char* trySsid = (candN > 0) ? g_cfg.savedWifis[cands[a].idx].ssid : g_cfg.ssid;
        const char* tryPass = (candN > 0) ? g_cfg.savedWifis[cands[a].idx].pass : g_cfg.pass;
        if (!trySsid[0]) continue;

        showSplash((String("Wi-Fi bağlanıyor: ") + trySsid).c_str());
        WiFi.disconnect(false);
        delay(40);
        WiFi.begin(trySsid, tryPass);

        const uint32_t waitMs = (candN > 0 && !cands[a].visible) ? 4500UL : 8000UL;
        const uint32_t startMs = millis();
        while (WiFi.status() != WL_CONNECTED && (millis() - startMs) < waitMs) {
            checkBootPortal();
            delay(120);
        }
        if (WiFi.status() == WL_CONNECTED && candN > 0) {
            connectedCandIdx = static_cast<int8_t>(cands[a].idx);
        }
    }

    if (WiFi.status() == WL_CONNECTED) {
        if (connectedCandIdx >= 0 && connectedCandIdx < wCnt) {
            strlcpy(g_cfg.ssid, g_cfg.savedWifis[connectedCandIdx].ssid, sizeof(g_cfg.ssid));
            strlcpy(g_cfg.pass, g_cfg.savedWifis[connectedCandIdx].pass, sizeof(g_cfg.pass));
        }
        showSplash((String("deskhub.local • ") + WiFi.localIP().toString()).c_str());
        delay(800);
    } else {
#ifdef DISPLAY_TJC_480X272
        char detail[64];
        if (wCnt > 1) {
            snprintf(detail, sizeof(detail), "%u kayıtlı ağ denendi, bağlantı yok", static_cast<unsigned>(wCnt));
        } else if (g_cfg.ssid[0] != '\0') {
            snprintf(detail, sizeof(detail), "Ağ: %.24s erişilemedi", g_cfg.ssid);
        } else {
            strlcpy(detail, "Kayıtlı Wi-Fi ağı bulunamadı", sizeof(detail));
        }

        // Wait briefly for any held boot press release so warning isn't skipped by mistake
        const uint32_t relWaitStart = millis();
        while ((millis() - relWaitStart) < 400UL) {
            bool anyDown = encoderIsButtonPressedNow();
#ifdef ESP_MUSE_PROTO
            anyDown = anyDown || extButtonsPoll(millis()).pttDown;
#endif
            if (!anyDown) break;
            delay(20);
        }

        constexpr uint8_t WARN_SECS = 15;
        uint8_t prevSecs = WARN_SECS;
        uiTjcDrawWifiWarnScreen(detail, WARN_SECS, WARN_SECS, true);
        const uint32_t warnStartMs = millis();
        while ((millis() - warnStartMs) < (static_cast<uint32_t>(WARN_SECS) * 1000UL)) {
            if (WiFi.status() == WL_CONNECTED) {
                showSplash((String("deskhub.local • ") + WiFi.localIP().toString()).c_str());
                delay(700);
                return;
            }
            const uint32_t elapsed = millis() - warnStartMs;
            const uint8_t remSecs = static_cast<uint8_t>(
                constrain(static_cast<int32_t>(WARN_SECS) - static_cast<int32_t>(elapsed / 1000UL), 0, static_cast<int32_t>(WARN_SECS)));
            if (remSecs != prevSecs) {
                prevSecs = remSecs;
                uiTjcDrawWifiWarnScreen(detail, remSecs, WARN_SECS, false);
            }
            bool openWifi = encoderIsButtonPressedNow();
#ifdef ESP_MUSE_PROTO
            if (extButtonsPoll(millis()).pttPressedEdge) openWifi = true;
#endif
            if (openWifi) {
                delay(180);
                runSetupPortal(g_cfg);
                return;
            }
            delay(40);
        }
        uiTjcDrawWifiWarnScreen(detail, 0, WARN_SECS, false);
        delay(120);
#else
        showSplash("Wi-Fi bekleniyor (arka planda denenecek)");
        delay(900);
#endif
    }
}

void onOtaProgress(uint8_t pct, const char* msg) {
    radioStop();
#ifdef DISPLAY_TJC_480X272
    uiTjcDrawOtaScreen(pct, msg);
#else
    uiDrawOtaScreen(tft, pct, msg);
#endif
    ledShowOtaProgress(pct);
}

void enterPage(PageId nextPage) {
#ifndef DISPLAY_TJC_480X272
    if (g_page == PageId::WEATHER && nextPage != PageId::WEATHER) {
        uiWeatherLeave();
    }
#endif
#ifdef DISPLAY_TJC_480X272
    if (g_page == PageId::AI_CHAT && nextPage != PageId::AI_CHAT) {
        encoderSetPttMode(false);
        if (g_aiPttRecording || g_extPttRecording || aiGetStatus() == AiStatus::RECORDING) {
            aiStopRecording(false);
        }
        g_aiPttRecording = false;
        g_extPttRecording = false;
        g_aiPttPressStartMs = 0;
    }
    g_tjcBriEditMode = false;
    g_volBannerClearAtMs = 0;
#endif
    g_page = nextPage;
    g_alarmEditIdx = -1;
    g_wxDetailDay = -1;
    g_draggingSlider = false;
    g_autoCycleLastMs = millis();
    g_dirty = true;
    webUiSetActivePage(g_page);
    ldrTick(millis(), g_cfg, g_page == PageId::NIGHT);
    if (g_page == PageId::CLOCK) {
#ifdef DISPLAY_TJC_480X272
        uiTjcClockEnter(g_cfg, g_wx);
#else
        uiClockEnter(tft, g_cfg, g_wx);
#endif
        g_dirty = false;
    } else if (g_page == PageId::NEWS) {
        g_newsCycleMs = millis();
    } else if (g_page == PageId::WORLD) {
        g_lastWorldMin = -1;
    } else if (g_page == PageId::NIGHT) {
        g_lastNightMin = -1;
    } else if (g_page == PageId::MARKET) {
        g_lastTopBarMin = -1;
        g_marketFocusRow = 0;
        g_marketFocusMs = millis();
    } else if (g_page == PageId::WEATHER) {
        g_lastTopBarMin = -1;
    } else if (g_page == PageId::MUSIC) {
        radioCopyState(g_radio);
#ifdef DISPLAY_TJC_480X272
        g_tjcRadioSelIdx = g_cfg.radioActiveIdx;
#endif
    } else if (g_page == PageId::AI_CHAT) {
        radioStop();
#ifdef DISPLAY_TJC_480X272
        g_aiScrollLine = 0;
        g_aiPttPressStartMs = 0;
        g_aiPttRecording = false;
        aiCopyState(g_ai);
        encoderSetPttMode(true);
#endif
    }
#ifdef DISPLAY_TJC_480X272
    g_tjcRadioVolMode = false;
    g_tjcPageControlActive = false;
    encoderClearPending();
#endif
}

void stepNews(int delta, uint32_t now) {
    if (!g_news.valid || g_news.count == 0) return;
    int next = (static_cast<int>(g_newsIdx) + delta) % static_cast<int>(g_news.count);
    if (next < 0) next += g_news.count;
    g_newsIdx = static_cast<uint8_t>(next);
    g_newsCycleMs = now;
    g_dirty = true;
}

bool alarmMatchesDay(uint8_t repeatMode, int wday) {
    if (repeatMode == 1) return wday >= 1 && wday <= 5;
    if (repeatMode == 2) return wday == 0 || wday == 6;
    return true;
}

void stopBuzzer() {
    if (g_cfg.buzzerPin > 0) {
        noTone(g_cfg.buzzerPin);
    }
}

void adjustVolumeBySteps(int8_t steps, uint32_t now) {
    if (steps == 0) return;
    const int vol = constrain(static_cast<int>(g_cfg.volume) + static_cast<int>(steps) * 5, 0, 100);
    g_cfg.volume = static_cast<uint8_t>(vol);
    g_radio.volume = g_cfg.volume;
    radioSetVolume(g_cfg.volume);
    g_volSavePending = true;
    g_volSaveAtMs = now + 2000UL;
#ifdef DISPLAY_TJC_480X272
    if (g_page == PageId::MUSIC) {
        uiTjcMusicDrawVolume(g_cfg.volume, g_tjcRadioVolMode);
    } else if (g_ringingIdx < 0 && !g_updatePromptOpen) {
        uiTjcDrawVolumeBanner(g_cfg.volume);
        g_volBannerClearAtMs = now + 1500UL;
    }
#else
    if (g_page == PageId::MUSIC) g_dirty = true;
#endif
}

void triggerMorningBriefing(bool switchToAiPage) {
#ifdef ESP_MUSE_PROTO
    struct tm ti{};
    const bool hasTime = getLocalTime(&ti, 2);

    String prompt = "Kullanici az once alarmi kapatti (veya gunluk brifing istedi). Canli cihaz verilerini kullanarak samimi ve enerjik bir Turkce karsilama + gunluk brifing hazirla:\n";
    String fallback;

    if (hasTime) {
        char tline[64];
        const char* greet = (ti.tm_hour < 11) ? "Günaydın!" : ((ti.tm_hour < 18) ? "İyi günler!" : "İyi akşamlar!");
        snprintf(tline, sizeof(tline), "%s Saat %02d:%02d, %s.", greet, ti.tm_hour, ti.tm_min, g_cfg.city);
        prompt += String("Saat/Sehir: ") + tline + "\n";
        fallback += String(tline) + " ";
    } else {
        fallback += String("Merhaba! ") + g_cfg.city + " için günlük brifing: ";
    }

    if (g_wx.valid) {
        char wline[96];
        snprintf(wline, sizeof(wline), "Hava %.0f derece (en yüksek %.0f, en düşük %.0f derece, nem %%%d).",
                 g_wx.tempC, g_wx.daily[0].tempMax, g_wx.daily[0].tempMin, g_wx.humidity);
        prompt += String("Hava: ") + wline + "\n";
        fallback += String(wline) + " ";
    }

    if (g_mk.valid) {
        char mline[96];
        snprintf(mline, sizeof(mline), "Dolar %.2f, Euro %.2f lira, Gram Altın %.0f lira.",
                 g_mk.usdTry, g_mk.eurTry, g_mk.gramAltinTry);
        prompt += String("Piyasa: ") + mline + "\n";
        fallback += String(mline) + " ";
    }

    if (g_news.valid && g_news.count > 0) {
        prompt += "Haber basliklari: ";
        const uint8_t lim = min<uint8_t>(3, g_news.count);
        for (uint8_t i = 0; i < lim; ++i) {
            if (i > 0) prompt += " | ";
            prompt += g_news.items[i].title;
        }
        prompt += "\n";
        fallback += "Gündemden başlıklar: ";
        fallback += g_news.items[0].title;
        fallback += ".";
    }

#ifdef DISPLAY_TJC_480X272
    if (switchToAiPage && g_page != PageId::AI_CHAT) {
        enterPage(PageId::AI_CHAT);
    }
#endif
    aiTriggerBriefing(prompt.c_str(), fallback.c_str(), 70);
#else
    (void)switchToAiPage;
#endif
}

void buildAlarmSoundSub(const AlarmItem& a, uint8_t volPct, char* out, size_t outSz) {
    if (a.soundMode == 1 && g_cfg.radioStationCount > 0) {
        const char* nm = g_cfg.radioStations[a.radioStationIdx % g_cfg.radioStationCount].name;
        snprintf(out, outSz, "Radyo: %.18s (%%%u)", nm, static_cast<unsigned>(volPct));
    } else {
        snprintf(out, outSz, "Ses: Zil (%%%u)", static_cast<unsigned>(volPct));
    }
}

void startRingingAlarm(int8_t idx, uint32_t now) {
    if (idx < 0 || idx >= 3) return;
    g_ringingIdx = idx;
    webUiSetRinging(idx);
    g_alarmStartMs = now;
    g_alarmSavedVol = g_cfg.volume;
    g_ringInvert = false;
    g_lastRingFlashMs = now;
    g_lastChimeMs = 0;
#ifdef DISPLAY_TJC_480X272
    g_ringPttDownMs = 0;
    g_ringPttConsumed = false;
#endif

    const AlarmItem& a = g_cfg.alarms[idx];
    const uint8_t startVol = a.fadeIn ? 20 : g_cfg.volume;
    g_alarmLastRampVol = startVol;
    radioSetVolume(startVol);

    if (a.soundMode == 1 && g_cfg.radioStationCount > 0) {
        const uint8_t stIdx = a.radioStationIdx % g_cfg.radioStationCount;
        radioPlay(stIdx);
    } else {
        radioStop();
    }

#ifdef DISPLAY_TJC_480X272
    char sub[48];
    buildAlarmSoundSub(a, startVol, sub, sizeof(sub));
    uiTjcAlarmRingingDraw(a, false, true, sub);
#else
    uiAlarmRingingDraw(tft, a, false);
#endif
}

void stopRingingAlarm(bool snooze, uint32_t now) {
    if (g_ringingIdx < 0) return;
    const int8_t idx = g_ringingIdx;
    const AlarmItem a = g_cfg.alarms[idx];
    stopBuzzer();
    radioStop();
    radioSetVolume(g_alarmSavedVol);
    g_ringingIdx = -1;
    webUiSetRinging(-1);

    if (snooze) {
        g_snoozeIdx = idx;
        g_snoozeUntilMs = now + 5UL * 60UL * 1000UL;
        enterPage(g_page);
    } else {
#ifdef ESP_MUSE_PROTO
        if (a.briefingOnStop) {
            triggerMorningBriefing(true);
            return;
        }
#endif
        enterPage(g_page);
    }
}

bool hourInWindow(uint8_t h, uint8_t s, uint8_t e) {
    h %= 24;
    s %= 24;
    e %= 24;
    if (s == e) return true;
    return (s < e) ? (h >= s && h <= e) : (h >= s || h <= e);
}

void checkAlarmsAndNight(uint32_t now) {
    if (g_snoozeIdx >= 0 && now >= g_snoozeUntilMs) {
        const int8_t idx = g_snoozeIdx;
        g_snoozeIdx = -1;
        startRingingAlarm(idx, now);
        return;
    }

    struct tm ti{};
    if (!getLocalTime(&ti, 2)) return;

    const int curMinKey = ti.tm_hour * 60 + ti.tm_min;
    if (curMinKey != g_lastAlarmCheckMin) {
        g_lastAlarmCheckMin = curMinKey;
        for (int8_t i = 0; i < 3; ++i) {
            const AlarmItem& a = g_cfg.alarms[i];
            if (a.enabled && a.hour == ti.tm_hour && a.minute == ti.tm_min &&
                alarmMatchesDay(a.repeatMode, ti.tm_wday)) {
                startRingingAlarm(i, now);
                return;
            }
        }
    }

#ifdef ESP_MUSE_PROTO
    const int curHourKey = ti.tm_yday * 24 + ti.tm_hour;
    if (g_lastHourlyKey < 0) {
        g_lastHourlyKey = curHourKey;
    } else if (curHourKey != g_lastHourlyKey) {
        g_lastHourlyKey = curHourKey;
        if (g_cfg.hourlyChimeEnabled && ti.tm_min == 0 && ti.tm_sec <= 20 &&
            hourInWindow(static_cast<uint8_t>(ti.tm_hour), g_cfg.hourlyStartHour, g_cfg.hourlyEndHour) &&
            g_ringingIdx < 0 && aiGetStatus() == AiStatus::IDLE) {
            g_hourlyResumeRadio = radioIsPlaying();
            g_hourlyRadioIdx = g_cfg.radioActiveIdx;
            aiTriggerHourly(static_cast<uint8_t>(ti.tm_hour), static_cast<uint8_t>(ti.tm_min));
        }
    }
#endif

    // Auto Night Mode check (scheduled hours and/or sustained LDR darkness)
    if (g_ringingIdx < 0 && now >= g_nightWakeUntilMs) {
        bool wantNight = false;
        bool hasSchedule = false;
        bool inSchedule = false;
        if (g_cfg.nightEnabled) {
            hasSchedule = true;
            const uint8_t h = static_cast<uint8_t>(ti.tm_hour);
            const uint8_t s = g_cfg.nightStartHour;
            const uint8_t e = g_cfg.nightEndHour;
            inSchedule = (s < e) ? (h >= s && h < e) : (h >= s || h < e);
            if (inSchedule) wantNight = true;
        }
        const bool ldrNightEn = (g_cfg.ldrAutoNight && ldrIsSupported());
        if (ldrNightEn && ldrIsDarkSustained()) {
            wantNight = true;
        }

        const bool canEnterNight = (g_page == PageId::CLOCK || (ldrNightEn && (g_page == PageId::WEATHER || g_page == PageId::MARKET)));
        if (wantNight && canEnterNight) {
            enterPage(PageId::NIGHT);
        } else if (g_page == PageId::NIGHT) {
            const bool scheduleDone = (!hasSchedule || !inSchedule);
            const bool ldrBrightDone = (!ldrNightEn || ldrIsBrightSustained());
            if ((hasSchedule || ldrNightEn) && scheduleDone && ldrBrightDone) {
                enterPage(PageId::CLOCK);
            }
        }
    }
}

#ifdef DISPLAY_TJC_480X272
constexpr PageId TJC_NAV_PAGES[7] = {
    PageId::CLOCK, PageId::WEATHER, PageId::MARKET, PageId::WORLD,
    PageId::ALARM, PageId::NEWS, PageId::MUSIC
};

constexpr uint8_t TJC_CLOCK_THEMES[5] = { 0, 1, 2, 5, 6 };

uint8_t normalizeTjcTheme(uint8_t t) {
    for (uint8_t i = 0; i < 5; ++i) {
        if (TJC_CLOCK_THEMES[i] == t) return t;
    }
    return 0;
}

uint8_t nextTjcClockTheme(uint8_t t) {
    for (uint8_t i = 0; i < 5; ++i) {
        if (TJC_CLOCK_THEMES[i] == t) {
            return TJC_CLOCK_THEMES[(i + 1) % 5];
        }
    }
    return TJC_CLOCK_THEMES[0];
}

int8_t tjcPageIndex(PageId p) {
    for (int8_t i = 0; i < 7; ++i) {
        if (TJC_NAV_PAGES[i] == p) return i;
    }
    return 0;
}

void handleEncoderEvent(const EncoderEvent& ev, uint32_t now) {
    if (ev.type == EncoderEventType::NONE) return;
    g_autoCycleLastMs = now;
    encoderFeedbackBeep(g_cfg.buzzerPin, ev.type);

    const int8_t delta = (ev.type == EncoderEventType::CW) ? ev.steps
                       : ((ev.type == EncoderEventType::CCW) ? -ev.steps : 0);

    // 1) Ringing alarm has highest priority (consistent with AI PTT button: short=snooze, long=stop)
    if (g_ringingIdx >= 0) {
        if (ev.type == EncoderEventType::CLICK) {
            stopRingingAlarm(true, now);
        } else if (ev.type == EncoderEventType::LONG_PRESS || ev.type == EncoderEventType::DOUBLE_CLICK) {
            stopRingingAlarm(false, now);
        }
        return;
    }

    // 2) Night Mode wakes up for 2 minutes on any input
    if (g_page == PageId::NIGHT) {
        g_nightWakeUntilMs = now + 120000UL;
        enterPage(PageId::CLOCK);
        return;
    }

    // 3) GitHub OTA Update Prompt
    if (g_updatePromptOpen) {
        if (delta != 0) {
            g_tjcUpdFocusBtn = (g_tjcUpdFocusBtn == 0) ? 1 : 0;
            uiTjcDrawUpdatePrompt(g_upd, g_tjcUpdFocusBtn);
        } else if (ev.type == EncoderEventType::CLICK) {
            if (g_tjcUpdFocusBtn == 0) {
                strlcpy(g_cfg.skippedUpdateVer, g_upd.latestVer, sizeof(g_cfg.skippedUpdateVer));
                saveConfig(g_cfg);
                g_updatePromptOpen = false;
                enterPage(g_page);
            } else {
                g_updatePromptOpen = false;
                if (!netPerformGithubOta(g_upd.downloadUrl, onOtaProgress)) {
                    delay(2000);
                    enterPage(PageId::SETTINGS);
                }
            }
        } else if (ev.type == EncoderEventType::LONG_PRESS) {
            g_updatePromptOpen = false;
            enterPage(g_page);
        }
        return;
    }

    // 4) Settings page
    if (g_page == PageId::SETTINGS) {
        if (g_tjcBriEditMode) {
            if (delta != 0) {
                const int b = constrain(static_cast<int>(g_cfg.screenBrightness) + delta * 10, 10, 100);
                g_cfg.screenBrightness = static_cast<uint8_t>(b);
                ldrTick(now, g_cfg, false);
                g_dirty = true;
            } else if (ev.type == EncoderEventType::CLICK || ev.type == EncoderEventType::PRESS_CCW || ev.type == EncoderEventType::DOUBLE_CLICK) {
                g_tjcBriEditMode = false;
                saveConfig(g_cfg);
                g_dirty = true;
            }
            return;
        }
        if (delta != 0) {
            int next = (static_cast<int>(g_tjcSettingsIdx) + delta) % 8;
            if (next < 0) next += 8;
            g_tjcSettingsIdx = static_cast<uint8_t>(next);
            g_dirty = true;
        } else if (ev.type == EncoderEventType::CLICK) {
            switch (g_tjcSettingsIdx) {
                case 0:
                    radioStop();
                    runSetupPortal(g_cfg);
                    break;
                case 1:
                    g_tjcBriEditMode = true;
                    g_dirty = true;
                    break;
                case 2:
                    g_cfg.hourlyChimeEnabled = !g_cfg.hourlyChimeEnabled;
                    saveConfig(g_cfg);
                    g_dirty = true;
                    break;
                case 3:
                    g_cfg.lightTheme = !g_cfg.lightTheme;
                    uiSetLightTheme(g_cfg.lightTheme);
                    saveConfig(g_cfg);
                    g_dirty = true;
                    break;
                case 4:
                    g_cfg.autoCycle = !g_cfg.autoCycle;
                    saveConfig(g_cfg);
                    g_dirty = true;
                    break;
                case 5:
                    enterPage(PageId::NIGHT);
                    break;
                case 6:
                    if (g_upd.available) {
                        g_tjcUpdFocusBtn = 1;
                        g_updatePromptOpen = true;
                        uiTjcDrawUpdatePrompt(g_upd, g_tjcUpdFocusBtn);
                    } else if (!g_upd.checking) {
                        g_upd.checking = true;
                        g_dirty = true;
                        netRequestUpdateCheck(true);
                    }
                    break;
                default:
                    enterPage(PageId::CLOCK);
                    break;
            }
        } else if (ev.type == EncoderEventType::DOUBLE_CLICK) {
            enterPage(PageId::CLOCK);
        } else if (ev.type == EncoderEventType::LONG_PRESS) {
            enterPage(PageId::MENU);
        }
        return;
    }

    // 5) Menu page
    if (g_page == PageId::MENU) {
#ifdef ESP_MUSE_PROTO
        constexpr uint8_t MENU_N = 9;
#else
        constexpr uint8_t MENU_N = 8;
#endif
        if (delta != 0) {
            const uint8_t prev = g_tjcMenuIdx;
            int next = (static_cast<int>(g_tjcMenuIdx) + delta) % MENU_N;
            if (next < 0) next += MENU_N;
            g_tjcMenuIdx = static_cast<uint8_t>(next);
            uiTjcMenuUpdateFocus(g_cfg, prev, g_tjcMenuIdx, g_upd.available);
        } else if (ev.type == EncoderEventType::CLICK) {
            if (g_tjcMenuIdx < 7) {
                enterPage(TJC_NAV_PAGES[g_tjcMenuIdx]);
            }
#ifdef ESP_MUSE_PROTO
            else if (g_tjcMenuIdx == 7) {
                enterPage(PageId::AI_CHAT);
            }
#endif
            else {
                g_tjcSettingsIdx = 0;
                enterPage(PageId::SETTINGS);
            }
        } else if (ev.type == EncoderEventType::DOUBLE_CLICK) {
            g_cfg.lightTheme = !g_cfg.lightTheme;
            uiSetLightTheme(g_cfg.lightTheme);
            saveConfig(g_cfg);
            g_dirty = true;
        } else if (ev.type == EncoderEventType::LONG_PRESS) {
            enterPage(PageId::CLOCK);
        }
        return;
    }

    // 5b) AI Assistant Push-to-Talk page
    if (g_page == PageId::AI_CHAT) {
        if (delta != 0) {
            g_aiScrollLine = max<int16_t>(0, g_aiScrollLine + delta);
            g_dirty = true;
        } else if (ev.type == EncoderEventType::PRESS_CCW) {
            aiCancel();
            g_aiPttRecording = false;
            g_aiPttPressStartMs = 0;
            enterPage(PageId::MENU);
        }
        return;
    }

    // 6) Weather 24-hour detail sub-page
    if (g_page == PageId::WEATHER && g_wxDetailDay >= 0) {
        if (delta != 0) {
            int next = constrain(static_cast<int>(g_wxDetailDay) + delta, 0, 3);
            if (next != g_wxDetailDay) {
                g_wxDetailDay = static_cast<int8_t>(next);
                g_dirty = true;
            }
        } else if (ev.type == EncoderEventType::CLICK || ev.type == EncoderEventType::LONG_PRESS) {
            g_wxDetailDay = -1;
            g_dirty = true;
        }
        return;
    }

    // 7) Alarm edit sub-mode
    if (g_page == PageId::ALARM && g_alarmEditIdx >= 0 && g_alarmEditIdx < 3) {
        AlarmItem& a = g_cfg.alarms[g_alarmEditIdx];
        if (ev.type == EncoderEventType::PRESS_CCW) {
            loadConfig(g_cfg); // Discard unsaved edits and exit control mode
            g_alarmEditIdx = -1;
            g_tjcPageControlActive = false;
            g_dirty = true;
            return;
        }
        if (ev.type == EncoderEventType::LONG_PRESS) {
            loadConfig(g_cfg); // Discard unsaved edits if long-pressed
            g_alarmEditIdx = -1;
            g_dirty = true;
            return;
        }
        if (delta != 0) {
            if (g_tjcAlarmEditField == 0) {
                int h = (static_cast<int>(a.hour) + delta) % 24;
                if (h < 0) h += 24;
                a.hour = static_cast<uint8_t>(h);
            } else if (g_tjcAlarmEditField == 1) {
                int m = (static_cast<int>(a.minute) + delta) % 60;
                if (m < 0) m += 60;
                a.minute = static_cast<uint8_t>(m);
            } else if (g_tjcAlarmEditField == 2) {
                int r = (static_cast<int>(a.repeatMode) + delta) % 3;
                if (r < 0) r += 3;
                a.repeatMode = static_cast<uint8_t>(r);
            } else if (g_tjcAlarmEditField == 3) {
                const int optCount = 1 + static_cast<int>(g_cfg.radioStationCount);
                int curOpt = (a.soundMode == 1 && g_cfg.radioStationCount > 0)
                                 ? (1 + (a.radioStationIdx % g_cfg.radioStationCount))
                                 : 0;
                int nextOpt = (curOpt + delta) % optCount;
                if (nextOpt < 0) nextOpt += optCount;
                if (nextOpt == 0) {
                    a.soundMode = 0;
                } else {
                    a.soundMode = 1;
                    a.radioStationIdx = static_cast<uint8_t>(nextOpt - 1);
                }
            } else {
                g_tjcAlarmEditField = (delta > 0) ? 0 : 3;
            }
            g_dirty = true;
        } else if (ev.type == EncoderEventType::CLICK) {
            if (g_tjcAlarmEditField < 4) {
                ++g_tjcAlarmEditField;
                g_dirty = true;
            } else {
                saveConfig(g_cfg);
                g_alarmEditIdx = -1;
                g_dirty = true;
            }
        }
        return;
    }

    // 8) Global Long Press on top-level pages -> open Menu
    if (ev.type == EncoderEventType::LONG_PRESS) {
        const int8_t curIdx = tjcPageIndex(g_page);
        g_tjcMenuIdx = static_cast<uint8_t>(curIdx);
        enterPage(PageId::MENU);
        return;
    }

    // 9) Page-specific Rotate / Click behavior (News, Radio, Alarm require single-click activation)
    if (g_page == PageId::NEWS || g_page == PageId::MUSIC || g_page == PageId::ALARM) {
        if (!g_tjcPageControlActive) {
            if (ev.type == EncoderEventType::CLICK) {
                g_tjcPageControlActive = true;
                g_dirty = true;
                return;
            }
            // Otherwise fall through so rotating switches pages directly
        } else {
            if (ev.type == EncoderEventType::PRESS_CCW) {
                g_tjcPageControlActive = false;
                g_tjcRadioVolMode = false;
                g_dirty = true;
                return;
            }
            if (g_page == PageId::NEWS) {
                if (delta != 0 && g_news.valid && g_news.count > 1) {
                    stepNews(delta, now);
                } else if (ev.type == EncoderEventType::CLICK) {
                    g_cfg.newsTopic = (g_cfg.newsTopic + 1) % static_cast<uint8_t>(NewsTopic::COUNT);
                    saveConfig(g_cfg);
                    g_newsIdx = 0;
                    g_newsCycleMs = now;
                    netRequestNewsRefresh(g_cfg.newsTopic);
                    g_dirty = true;
                } else if (ev.type == EncoderEventType::DOUBLE_CLICK) {
                    netRequestNewsRefresh(g_cfg.newsTopic);
                    g_dirty = true;
                }
                return;
            }
            if (g_page == PageId::MUSIC) {
                if (g_tjcRadioVolMode) {
                    if (delta != 0) {
                        int vol = static_cast<int>(g_cfg.volume) + static_cast<int>(delta) * 5;
                        if (vol < 0) vol = 0;
                        if (vol > 100) vol = 100;
                        g_cfg.volume = static_cast<uint8_t>(vol);
                        g_radio.volume = g_cfg.volume;
                        radioSetVolume(g_cfg.volume);
                        saveConfig(g_cfg);
                        uiTjcMusicDrawVolume(g_cfg.volume, true);
                    } else if (ev.type == EncoderEventType::CLICK || ev.type == EncoderEventType::DOUBLE_CLICK) {
                        g_tjcRadioVolMode = false;
                        g_dirty = true;
                    }
                    return;
                }
                if (delta != 0 && g_cfg.radioStationCount > 0) {
                    int next = (static_cast<int>(g_tjcRadioSelIdx) + delta) % static_cast<int>(g_cfg.radioStationCount);
                    if (next < 0) next += g_cfg.radioStationCount;
                    g_tjcRadioSelIdx = static_cast<uint8_t>(next);
                    g_cfg.radioActiveIdx = g_tjcRadioSelIdx;
                    saveRadioStations(g_cfg);
                    if (g_radio.isPlaying || g_radio.connecting) {
                        radioPlay(g_tjcRadioSelIdx);
                    }
                    g_dirty = true;
                } else if (ev.type == EncoderEventType::CLICK) {
                    if (g_radio.isPlaying || g_radio.connecting) {
                        if (g_tjcRadioSelIdx != g_radio.stationIdx) {
                            radioPlay(g_tjcRadioSelIdx);
                        } else {
                            radioStop();
                        }
                    } else if (g_cfg.radioStationCount > 0) {
                        radioPlay(g_tjcRadioSelIdx);
                    }
                    g_dirty = true;
                } else if (ev.type == EncoderEventType::DOUBLE_CLICK) {
                    g_tjcRadioVolMode = true;
                    uiTjcMusicDrawVolume(g_cfg.volume, true);
                }
                return;
            }
            // PageId::ALARM
            if (delta != 0) {
                int next = (static_cast<int>(g_tjcAlarmSelIdx) + delta) % 3;
                if (next < 0) next += 3;
                g_tjcAlarmSelIdx = static_cast<uint8_t>(next);
                g_dirty = true;
            } else if (ev.type == EncoderEventType::CLICK) {
                const uint8_t row = g_tjcAlarmSelIdx % 3;
                g_cfg.alarms[row].enabled = !g_cfg.alarms[row].enabled;
                saveConfig(g_cfg);
                g_dirty = true;
            } else if (ev.type == EncoderEventType::DOUBLE_CLICK) {
                const uint8_t row = g_tjcAlarmSelIdx % 3;
                g_alarmEditIdx = static_cast<int8_t>(row);
                g_tjcAlarmEditField = 0;
                g_dirty = true;
            }
            return;
        }
    }

    // Remaining top-level pages (CLOCK, WEATHER, MARKET, WORLD): rotate switches pages!
    if (delta != 0) {
        const int8_t cur = tjcPageIndex(g_page);
        int next = (cur + (delta > 0 ? 1 : -1)) % 7;
        if (next < 0) next += 7;
        enterPage(TJC_NAV_PAGES[next]);
        return;
    }

    if (ev.type == EncoderEventType::CLICK) {
        if (g_page == PageId::CLOCK) {
            g_cfg.clockTheme = nextTjcClockTheme(g_cfg.clockTheme);
            saveConfig(g_cfg);
            enterPage(PageId::CLOCK);
        } else if (g_page == PageId::WEATHER) {
            if (g_wx.valid) {
                g_wxDetailDay = 0;
            } else {
                netRequestWeatherRefresh();
            }
            g_dirty = true;
        } else if (g_page == PageId::MARKET) {
            netRequestMarketRefresh();
            g_dirty = true;
        } else if (g_page == PageId::WORLD) {
            netRequestTimeSync();
            g_dirty = true;
        }
    } else if (ev.type == EncoderEventType::DOUBLE_CLICK) {
        if (g_page == PageId::CLOCK) {
            enterPage(PageId::NIGHT);
        } else if (g_page == PageId::WEATHER) {
            netRequestWeatherRefresh();
            g_dirty = true;
        } else if (g_page == PageId::MARKET) {
            const uint8_t prev = g_marketFocusRow;
            g_marketFocusRow = (g_marketFocusRow + 1) % 5;
            g_marketFocusMs = now;
            if (g_mk.valid) {
                uiTjcMarketUpdateHighlight(g_mk, prev, g_marketFocusRow);
            } else {
                g_dirty = true;
            }
        } else if (g_page == PageId::WORLD) {
            netRequestTimeSync();
            g_dirty = true;
        }
    }
}
#else
void handleTouchEvent(const TouchEvent& ev, uint32_t now) {
    if (ev.type == TouchEventType::NONE) return;
    g_autoCycleLastMs = now;

    // 1) Ringing alarm has highest priority
    if (g_ringingIdx >= 0) {
        if (ev.type == TouchEventType::TAP || ev.type == TouchEventType::DRAG_END) {
            if (RECT_RING_STOP.contains(ev.x, ev.y)) {
                stopRingingAlarm(false, now);
            } else if (RECT_RING_SNOOZE.contains(ev.x, ev.y)) {
                stopRingingAlarm(true, now);
            }
        }
        return;
    }

    // 2) Night Mode wakes up on any tap for 2 minutes
    if (g_page == PageId::NIGHT) {
        g_nightWakeUntilMs = now + 120000UL;
        enterPage(PageId::CLOCK);
        return;
    }

    // 2b) GitHub firmware update confirmation modal
    if (g_updatePromptOpen) {
        if (ev.type != TouchEventType::TAP && ev.type != TouchEventType::DRAG_END) return;
        if (RECT_UPD_SKIP.contains(ev.x, ev.y)) {
            strlcpy(g_cfg.skippedUpdateVer, g_upd.latestVer, sizeof(g_cfg.skippedUpdateVer));
            saveConfig(g_cfg);
            g_updatePromptOpen = false;
            enterPage(g_page);
        } else if (RECT_UPD_INSTALL.contains(ev.x, ev.y)) {
            g_updatePromptOpen = false;
            if (!netPerformGithubOta(g_upd.downloadUrl, onOtaProgress)) {
                delay(2000);
                enterPage(PageId::SETTINGS);
            }
        }
        return;
    }

    // 3) Settings sub-page (does not use bottom slider)
    if (g_page == PageId::SETTINGS) {
        if (ev.type != TouchEventType::TAP && ev.type != TouchEventType::DRAG_END) return;
        if (RECT_SET_WIFI.contains(ev.x, ev.y)) {
            radioStop();
            runSetupPortal(tft, g_cfg);
        } else if (RECT_SET_CAL.contains(ev.x, ev.y)) {
            runTouchCalibration(tft);
            uiSettingsDraw(tft, g_cfg, g_upd);
        } else if (RECT_SET_THEME.contains(ev.x, ev.y)) {
            g_cfg.lightTheme = !g_cfg.lightTheme;
            uiSetLightTheme(g_cfg.lightTheme);
            saveConfig(g_cfg);
            uiSettingsDraw(tft, g_cfg, g_upd);
        } else if (RECT_SET_LDR.contains(ev.x, ev.y) && ldrIsSupported()) {
            g_cfg.ldrEnabled = !g_cfg.ldrEnabled;
            saveConfig(g_cfg);
            ldrTick(now, g_cfg, false);
            uiSettingsDraw(tft, g_cfg, g_upd);
        } else if (RECT_SET_UPDATE.contains(ev.x, ev.y)) {
            if (g_upd.available) {
                g_updatePromptOpen = true;
                uiDrawUpdatePrompt(tft, g_upd);
            } else if (!g_upd.checking) {
                g_upd.checking = true;
                uiSettingsDraw(tft, g_cfg, g_upd);
                netRequestUpdateCheck(true);
            }
        } else if (RECT_SET_BACK.contains(ev.x, ev.y)) {
            enterPage(PageId::MENU);
        }
        return;
    }

    // 3b) Weather 24-hour detail sub-page
    if (g_page == PageId::WEATHER && g_wxDetailDay >= 0) {
        if (ev.type == TouchEventType::SWIPE_RIGHT) {
            if (g_wxDetailDay > 0) { --g_wxDetailDay; g_dirty = true; }
            return;
        }
        if (ev.type == TouchEventType::SWIPE_LEFT) {
            if (g_wxDetailDay < 3) { ++g_wxDetailDay; g_dirty = true; }
            return;
        }
        if (ev.type != TouchEventType::TAP && ev.type != TouchEventType::DRAG_END) return;
        if (uiGetTopPillRect().contains(ev.x, ev.y) || RECT_WX24_BACK.contains(ev.x, ev.y)) {
            g_wxDetailDay = -1;
            g_dirty = true;
        } else if (RECT_WX24_PREV.contains(ev.x, ev.y) && g_wxDetailDay > 0) {
            --g_wxDetailDay;
            g_dirty = true;
        } else if (RECT_WX24_NEXT.contains(ev.x, ev.y) && g_wxDetailDay < 3) {
            ++g_wxDetailDay;
            g_dirty = true;
        }
        return;
    }

    // 4) Interactive Bottom 9-Page Slider (Drag & Snap Release)
    if (ev.type == TouchEventType::DRAG) {
        const uint8_t idx = uiSliderIndexFromX(ev.x);
        if (!g_draggingSlider || idx != g_sliderPreviewIdx) {
            g_draggingSlider = true;
            g_sliderPreviewIdx = idx;
            drawBottomNav(tft, idx, true);
        }
        return;
    }
    if (ev.type == TouchEventType::DRAG_END) {
        g_draggingSlider = false;
        const uint8_t idx = uiSliderIndexFromX(ev.x);
        enterPage(uiSliderPageAt(idx));
        return;
    }

    // 5) Horizontal swipes across all 9 pages (News cycles headlines first)
    if (ev.type == TouchEventType::SWIPE_LEFT) {
        if (g_page == PageId::NEWS && g_news.valid && g_news.count > 1) stepNews(1, now);
        else {
            uint8_t cur = static_cast<uint8_t>(g_page);
            if (cur >= SLIDER_PAGE_COUNT) cur = 0;
            enterPage(uiSliderPageAt((cur + 1) % SLIDER_PAGE_COUNT));
        }
        return;
    }
    if (ev.type == TouchEventType::SWIPE_RIGHT) {
        if (g_page == PageId::NEWS && g_news.valid && g_news.count > 1) stepNews(-1, now);
        else {
            uint8_t cur = static_cast<uint8_t>(g_page);
            if (cur >= SLIDER_PAGE_COUNT) cur = 0;
            enterPage(uiSliderPageAt((cur + SLIDER_PAGE_COUNT - 1) % SLIDER_PAGE_COUNT));
        }
        return;
    }

    // 6) Top bar contextual right pill
    if (uiGetTopPillRect().contains(ev.x, ev.y)) {
        if (g_page == PageId::CLOCK) {
            g_cfg.clockTheme = (g_cfg.clockTheme + 1) % static_cast<uint8_t>(ClockTheme::COUNT);
            saveConfig(g_cfg);
            enterPage(PageId::CLOCK);
        } else if (g_page == PageId::WEATHER) {
            g_cfg.weatherStyle = (g_cfg.weatherStyle + 1) % 3;
            saveConfig(g_cfg);
            uiWeatherLeave();
            g_dirty = true;
        } else if (g_page == PageId::MARKET) {
            netRequestMarketRefresh();
            g_dirty = true;
        } else if (g_page == PageId::NEWS) {
            netRequestNewsRefresh(g_cfg.newsTopic);
            g_dirty = true;
        } else if (g_page == PageId::POMODORO) {
            g_pomo.longPreset = !g_pomo.longPreset;
            g_pomo.running = false;
            g_pomo.onBreak = false;
            g_pomo.totalSec = g_pomo.longPreset ? (50 * 60) : (25 * 60);
            g_pomo.remainingSec = g_pomo.totalSec;
            g_dirty = true;
        } else if (g_page == PageId::MUSIC) {
            radioPlay(g_cfg.radioActiveIdx);
            g_dirty = true;
        } else {
            enterPage(PageId::SETTINGS);
        }
        return;
    }

    // 7) Page-specific touch actions
    if (g_page == PageId::MENU) {
        const PageId targets[8] = {
            PageId::CLOCK, PageId::WEATHER, PageId::MARKET, PageId::WORLD,
            PageId::ALARM, PageId::NEWS, PageId::POMODORO, PageId::MUSIC
        };
        for (int i = 0; i < 8; ++i) {
            if (RECT_MENU_TILES[i].contains(ev.x, ev.y)) {
                enterPage(targets[i]);
                return;
            }
        }
        if (RECT_MENU_CYCLE.contains(ev.x, ev.y)) {
            g_cfg.autoCycle = !g_cfg.autoCycle;
            saveConfig(g_cfg);
            g_autoCycleLastMs = now;
            g_dirty = true;
            return;
        }
        if (RECT_MENU_THEME.contains(ev.x, ev.y)) {
            g_cfg.lightTheme = !g_cfg.lightTheme;
            uiSetLightTheme(g_cfg.lightTheme);
            saveConfig(g_cfg);
            g_dirty = true;
            return;
        }
    } else if (g_page == PageId::CLOCK) {
        if (ev.y >= SY(170) && ev.y < NAV_BAR_Y) {
            enterPage(PageId::WEATHER);
        } else if (ev.x >= SX(160)) {
            uiClockTriggerDemo(tft, g_cfg, g_wx);
        } else {
            netRequestTimeSync();
            netRequestWeatherRefresh();
            netRequestMarketRefresh();
        }
    } else if (g_page == PageId::MUSIC) {
        if (RECT_MUS_STATION.contains(ev.x, ev.y) || RECT_MUS_NEXT.contains(ev.x, ev.y)) {
            if (g_cfg.radioStationCount > 0) {
                g_cfg.radioActiveIdx = (g_cfg.radioActiveIdx + 1) % g_cfg.radioStationCount;
                saveRadioStations(g_cfg);
            }
            radioNext();
            g_dirty = true;
        } else if (RECT_MUS_PREV.contains(ev.x, ev.y)) {
            if (g_cfg.radioStationCount > 0) {
                g_cfg.radioActiveIdx = (g_cfg.radioActiveIdx + g_cfg.radioStationCount - 1) % g_cfg.radioStationCount;
                saveRadioStations(g_cfg);
            }
            radioPrev();
            g_dirty = true;
        } else if (RECT_MUS_PLAY.contains(ev.x, ev.y)) {
            radioToggle();
            g_dirty = true;
        } else if (RECT_MUS_VOLDN.contains(ev.x, ev.y)) {
            g_cfg.volume = (g_cfg.volume >= 10) ? static_cast<uint8_t>(g_cfg.volume - 10) : 0;
            saveConfig(g_cfg);
            radioSetVolume(g_cfg.volume);
            g_dirty = true;
        } else if (RECT_MUS_VOLUP.contains(ev.x, ev.y)) {
            g_cfg.volume = (g_cfg.volume <= 90) ? static_cast<uint8_t>(g_cfg.volume + 10) : 100;
            saveConfig(g_cfg);
            radioSetVolume(g_cfg.volume);
            g_dirty = true;
        }
    } else if (g_page == PageId::WEATHER) {
        if (RECT_WEATHER_HERO.contains(ev.x, ev.y)) {
            if (g_wx.valid) {
                uiWeatherLeave();
                g_wxDetailDay = 0;
            } else {
                netRequestWeatherRefresh();
            }
            g_dirty = true;
        } else {
            for (int i = 0; i < 3; ++i) {
                if (RECT_WEATHER_DAY[i].contains(ev.x, ev.y) && g_wx.valid) {
                    uiWeatherLeave();
                    g_wxDetailDay = static_cast<int8_t>(i + 1);
                    g_dirty = true;
                    break;
                }
            }
        }
    } else if (g_page == PageId::MARKET && g_mk.valid) {
        if (ev.y >= SY(27) && ev.y < SY(207)) {
            const uint8_t tappedRow = static_cast<uint8_t>(constrain((ev.y - SY(27)) / SY(36), 0, 4));
            const uint8_t prevRow = g_marketFocusRow;
            g_marketFocusRow = tappedRow;
            g_marketFocusMs = now;
            uiMarketUpdateHighlight(tft, g_mk, prevRow, g_marketFocusRow);
        }
    } else if (g_page == PageId::NEWS) {
        if (RECT_NEWS_PREV.contains(ev.x, ev.y)) {
            stepNews(-1, now);
        } else if (RECT_NEWS_NEXT.contains(ev.x, ev.y)) {
            stepNews(1, now);
        } else if (RECT_NEWS_TOPIC.contains(ev.x, ev.y)) {
            g_cfg.newsTopic = (g_cfg.newsTopic + 1) % static_cast<uint8_t>(NewsTopic::COUNT);
            saveConfig(g_cfg);
            g_newsIdx = 0;
            g_newsCycleMs = now;
            netRequestNewsRefresh(g_cfg.newsTopic);
            g_dirty = true;
        }
    } else if (g_page == PageId::ALARM) {
        if (g_alarmEditIdx >= 0 && g_alarmEditIdx < 3) {
            AlarmItem& a = g_cfg.alarms[g_alarmEditIdx];
            if (RECT_AEDIT_H_DEC.contains(ev.x, ev.y)) a.hour = (a.hour + 23) % 24;
            else if (RECT_AEDIT_H_INC.contains(ev.x, ev.y)) a.hour = (a.hour + 1) % 24;
            else if (RECT_AEDIT_M_DEC.contains(ev.x, ev.y)) a.minute = (a.minute + 55) % 60;
            else if (RECT_AEDIT_M_INC.contains(ev.x, ev.y)) a.minute = (a.minute + 5) % 60;
            else if (RECT_AEDIT_REP.contains(ev.x, ev.y)) a.repeatMode = (a.repeatMode + 1) % 3;
            else if (RECT_AEDIT_DONE.contains(ev.x, ev.y)) {
                saveConfig(g_cfg);
                g_alarmEditIdx = -1;
            }
            g_dirty = true;
        } else {
            for (int i = 0; i < 3; ++i) {
                if (RECT_ALARM_TOGGLE[i].contains(ev.x, ev.y)) {
                    g_cfg.alarms[i].enabled = !g_cfg.alarms[i].enabled;
                    saveConfig(g_cfg);
                    g_dirty = true;
                    return;
                }
                if (RECT_ALARM_EDIT[i].contains(ev.x, ev.y)) {
                    g_alarmEditIdx = i;
                    g_dirty = true;
                    return;
                }
            }
        }
    } else if (g_page == PageId::POMODORO) {
        if (RECT_POMO_TOGGLE.contains(ev.x, ev.y)) {
            g_pomo.running = !g_pomo.running;
            g_pomo.lastTickMs = now;
            g_dirty = true;
        } else if (RECT_POMO_RESET.contains(ev.x, ev.y)) {
            g_pomo.running = false;
            g_pomo.onBreak = false;
            g_pomo.totalSec = g_pomo.longPreset ? (50 * 60) : (25 * 60);
            g_pomo.remainingSec = g_pomo.totalSec;
            g_dirty = true;
        } else if (RECT_POMO_PRESET.contains(ev.x, ev.y)) {
            g_pomo.longPreset = !g_pomo.longPreset;
            g_pomo.running = false;
            g_pomo.onBreak = false;
            g_pomo.totalSec = g_pomo.longPreset ? (50 * 60) : (25 * 60);
            g_pomo.remainingSec = g_pomo.totalSec;
            g_dirty = true;
        }
    }
}
#endif // !DISPLAY_TJC_480X272

void handleWebAction(const WebAction& act) {
    if (act.type == WebActionType::NONE) return;
    if (act.type == WebActionType::SWITCH_PAGE) {
        PageId target = static_cast<PageId>(act.value);
#ifdef DISPLAY_TJC_480X272
        if (target == PageId::POMODORO) target = PageId::CLOCK;
#endif
        enterPage(target);
    } else if (act.type == WebActionType::APPLY_THEME) {
#ifdef DISPLAY_TJC_480X272
        g_cfg.clockTheme = normalizeTjcTheme(g_cfg.clockTheme);
#endif
        if (g_page == PageId::CLOCK) enterPage(PageId::CLOCK);
    } else if (act.type == WebActionType::APPLY_UI_THEME) {
        uiSetLightTheme(g_cfg.lightTheme);
        enterPage(g_page);
    } else if (act.type == WebActionType::APPLY_ROTATION) {
#ifdef DISPLAY_TJC_480X272
        tjcSetRotation(g_cfg.rotation);
#else
        tft.setRotation(g_cfg.rotation);
        touchSetRotation(g_cfg.rotation);
#endif
        enterPage(g_page);
    } else if (act.type == WebActionType::CONFIG_UPDATED) {
        uiSetLightTheme(g_cfg.lightTheme);
        batterySetEnabled(g_cfg.batteryEnabled);
        extButtonsApplyConfig(g_cfg);
        ldrTick(millis(), g_cfg, g_page == PageId::NIGHT);
        g_dirty = true;
        if (g_page == PageId::CLOCK || g_page == PageId::MENU || g_page == PageId::SETTINGS) {
            enterPage(g_page);
        }
    } else if (act.type == WebActionType::RADIO_UPDATED) {
        aiUpdateContext(g_cfg);
        if (g_page == PageId::MUSIC) g_dirty = true;
    } else if (act.type == WebActionType::LED_UPDATED) {
        ledUpdateConfig(g_cfg);
        extButtonsApplyConfig(g_cfg);
    } else if (act.type == WebActionType::BRIGHTNESS_UPDATED) {
        ldrTick(millis(), g_cfg, g_page == PageId::NIGHT);
        if (g_page == PageId::SETTINGS) g_dirty = true;
    } else if (act.type == WebActionType::BUTTONS_UPDATED) {
        extButtonsApplyConfig(g_cfg);
    } else if (act.type == WebActionType::TRIGGER_BRIEFING) {
        if (g_ringingIdx < 0) triggerMorningBriefing(true);
    } else if (act.type == WebActionType::TRIGGER_HOURLY_TEST) {
#ifdef ESP_MUSE_PROTO
        if (g_ringingIdx < 0 && aiGetStatus() == AiStatus::IDLE) {
            struct tm ti{};
            getLocalTime(&ti, 2);
            g_hourlyResumeRadio = radioIsPlaying();
            g_hourlyRadioIdx = g_cfg.radioActiveIdx;
            aiTriggerHourly(static_cast<uint8_t>(ti.tm_hour), static_cast<uint8_t>(ti.tm_min));
        }
#endif
    } else if (act.type == WebActionType::STOP_ALARM) {
        stopRingingAlarm(false, millis());
    } else if (act.type == WebActionType::SNOOZE_ALARM) {
        stopRingingAlarm(true, millis());
    } else if (act.type == WebActionType::REFRESH_ALL) {
        netRequestTimeSync();
        netRequestWeatherRefresh();
        netRequestMarketRefresh();
        netRequestNewsRefresh(g_cfg.newsTopic);
        g_dirty = true;
    } else if (act.type == WebActionType::START_CALIBRATION) {
#ifndef DISPLAY_TJC_480X272
        runTouchCalibration(tft);
        enterPage(g_page);
#endif
    } else if (act.type == WebActionType::START_PORTAL) {
        radioStop();
#ifdef DISPLAY_TJC_480X272
        runSetupPortal(g_cfg);
#else
        runSetupPortal(tft, g_cfg);
#endif
    }
}
void handleAiDeviceAction(const AiDeviceAction& act, uint32_t now) {
#ifdef ESP_MUSE_PROTO
    if (!act.valid || !act.cmd[0]) return;
    String cmd(act.cmd);
    cmd.toLowerCase();
    String arg1(act.arg1);
    arg1.trim();
    String argLow = arg1;
    argLow.toLowerCase();

    if (cmd == "page") {
        PageId target = PageId::CLOCK;
        if (argLow == "weather" || argLow == "hava") target = PageId::WEATHER;
        else if (argLow == "market" || argLow == "piyasa" || argLow == "altin" || argLow == "doviz") target = PageId::MARKET;
        else if (argLow == "world" || argLow == "dunya") target = PageId::WORLD;
        else if (argLow == "alarm") target = PageId::ALARM;
        else if (argLow == "news" || argLow == "haber") target = PageId::NEWS;
        else if (argLow == "music" || argLow == "radio" || argLow == "radyo") target = PageId::MUSIC;
        else if (argLow == "settings" || argLow == "ayar" || argLow == "ayarlar") target = PageId::SETTINGS;
        else if (argLow == "night" || argLow == "gece") target = PageId::NIGHT;
        else if (argLow == "menu") target = PageId::MENU;
        else if (argLow == "ai") target = PageId::AI_CHAT;
        enterPage(target);
#ifdef DISPLAY_TJC_480X272
        g_globalPttActionChangedPage = true;
#endif
    } else if (cmd == "radio_play") {
        if (g_cfg.radioStationCount > 0) {
            int matchIdx = -1;
            if (argLow.length() > 0) {
                for (uint8_t i = 0; i < g_cfg.radioStationCount; ++i) {
                    String stName(g_cfg.radioStations[i].name);
                    stName.toLowerCase();
                    if (stName.indexOf(argLow) >= 0) {
                        matchIdx = i;
                        break;
                    }
                }
            }
            const uint8_t idx = (matchIdx >= 0)
                                    ? static_cast<uint8_t>(matchIdx)
                                    : static_cast<uint8_t>(constrain(act.num1, 0, static_cast<int>(g_cfg.radioStationCount) - 1));
            g_cfg.radioActiveIdx = idx;
            saveRadioStations(g_cfg);
            radioPlay(idx);
#ifdef DISPLAY_TJC_480X272
            g_tjcRadioSelIdx = idx;
            g_globalPttActionChangedRadio = true;
#endif
            if (g_page == PageId::MUSIC) g_dirty = true;
        }
    } else if (cmd == "radio_stop") {
        radioStop();
#ifdef DISPLAY_TJC_480X272
        g_globalPttActionChangedRadio = true;
#endif
        if (g_page == PageId::MUSIC) g_dirty = true;
    } else if (cmd == "radio_next" || cmd == "radio_prev") {
        if (g_cfg.radioStationCount > 0) {
            const int dir = (cmd == "radio_next") ? 1 : -1;
            int idx = (static_cast<int>(g_cfg.radioActiveIdx) + dir) % static_cast<int>(g_cfg.radioStationCount);
            if (idx < 0) idx += g_cfg.radioStationCount;
            g_cfg.radioActiveIdx = static_cast<uint8_t>(idx);
            saveRadioStations(g_cfg);
            radioPlay(g_cfg.radioActiveIdx);
#ifdef DISPLAY_TJC_480X272
            g_tjcRadioSelIdx = g_cfg.radioActiveIdx;
            g_globalPttActionChangedRadio = true;
#endif
            if (g_page == PageId::MUSIC) g_dirty = true;
        }
    } else if (cmd == "volume") {
        int newVol = g_cfg.volume;
        if (argLow == "up" || argLow == "artir") newVol += 15;
        else if (argLow == "down" || argLow == "azalt" || argLow == "kis") newVol -= 15;
        else newVol = act.num1;
        g_cfg.volume = static_cast<uint8_t>(constrain(newVol, 0, 100));
        g_radio.volume = g_cfg.volume;
        radioSetVolume(g_cfg.volume);
        saveConfig(g_cfg);
    } else if (cmd == "brightness") {
        g_cfg.screenBrightness = static_cast<uint8_t>(constrain(act.num1, 10, 100));
        saveConfig(g_cfg);
        ldrTick(now, g_cfg, g_page == PageId::NIGHT);
        if (g_page == PageId::SETTINGS) g_dirty = true;
    } else if (cmd == "led_mode") {
        if (argLow == "off" || argLow == "kapat") {
            g_cfg.ledEnabled = false;
        } else {
            g_cfg.ledEnabled = true;
            if (argLow == "auto") g_cfg.ledMode = static_cast<uint8_t>(LedMode::AUTO);
            else if (argLow == "solid" || argLow == "sabit") g_cfg.ledMode = static_cast<uint8_t>(LedMode::SOLID);
            else if (argLow == "breathe" || argLow == "nefes") g_cfg.ledMode = static_cast<uint8_t>(LedMode::BREATHE);
            else if (argLow == "rainbow" || argLow == "gokkusagi") g_cfg.ledMode = static_cast<uint8_t>(LedMode::RAINBOW);
            else if (argLow == "fire" || argLow == "ates") g_cfg.ledMode = static_cast<uint8_t>(LedMode::FIRE_2012);
            else if (argLow == "aurora" || argLow == "kuzey") g_cfg.ledMode = static_cast<uint8_t>(LedMode::AURORA);
            else if (argLow == "vu") g_cfg.ledMode = static_cast<uint8_t>(LedMode::RADIO_VU);
        }
        saveConfig(g_cfg);
        ledUpdateConfig(g_cfg);
    } else if (cmd == "led_color") {
        if (argLow.startsWith("#") && argLow.length() == 7) {
            g_cfg.ledColor = static_cast<uint32_t>(strtoul(argLow.c_str() + 1, nullptr, 16)) & 0xFFFFFFUL;
            g_cfg.ledEnabled = true;
            if (g_cfg.ledMode == static_cast<uint8_t>(LedMode::AUTO) ||
                g_cfg.ledMode == static_cast<uint8_t>(LedMode::OFF)) {
                g_cfg.ledMode = static_cast<uint8_t>(LedMode::SOLID);
            }
            saveConfig(g_cfg);
            ledUpdateConfig(g_cfg);
        }
    } else if (cmd == "led_bri") {
        g_cfg.ledBrightness = static_cast<uint8_t>(constrain(act.num1, 10, 80));
        saveConfig(g_cfg);
        ledUpdateConfig(g_cfg);
    } else if (cmd == "alarm_set") {
        const uint8_t slot = static_cast<uint8_t>(constrain(atoi(arg1.c_str()), 0, 2));
        g_cfg.alarms[slot].hour = static_cast<uint8_t>(constrain(act.num1, 0, 23));
        g_cfg.alarms[slot].minute = static_cast<uint8_t>(constrain(act.num2, 0, 59));
        g_cfg.alarms[slot].enabled = (act.flag != 0);
        saveConfig(g_cfg);
        if (g_page == PageId::ALARM) g_dirty = true;
    } else if (cmd == "theme") {
        uint8_t th = g_cfg.clockTheme;
        if (argLow == "flip" || argLow == "yaprak") th = 0;
        else if (argLow == "nixie") th = 1;
        else if (argLow == "digital" || argLow == "dijital") th = 2;
        else if (argLow == "mario") th = 5;
        else if (argLow == "tetris") th = 6;
        g_cfg.clockTheme = normalizeTjcTheme(th);
        saveConfig(g_cfg);
        if (g_page == PageId::CLOCK) enterPage(PageId::CLOCK);
    } else if (cmd == "news_topic") {
        uint8_t tp = g_cfg.newsTopic;
        if (argLow == "gundem") tp = 0;
        else if (argLow == "teknoloji") tp = 1;
        else if (argLow == "ekonomi") tp = 2;
        else if (argLow == "bilim") tp = 3;
        else if (argLow == "spor") tp = 4;
        g_cfg.newsTopic = tp;
        saveConfig(g_cfg);
        netRequestNewsRefresh(g_cfg.newsTopic);
    } else if (cmd == "briefing") {
        triggerMorningBriefing(true);
#ifdef DISPLAY_TJC_480X272
        g_globalPttActionChangedPage = true;
#endif
    } else if (cmd == "hourly") {
        g_cfg.hourlyChimeEnabled = (act.flag != 0);
        saveConfig(g_cfg);
        if (g_page == PageId::SETTINGS) g_dirty = true;
    }
#else
    (void)act;
    (void)now;
#endif
}
} // namespace

void setup() {
    Serial.begin(115200);
    loadConfig(g_cfg);
    uiSetLightTheme(g_cfg.lightTheme);
    batteryInit(g_cfg.batteryEnabled);
    ledInit(g_cfg);
    webUiSetOtaCallback(onOtaProgress);

#ifdef CYD_2432S028R
    ledcAttach(CYD_BL_PIN, 5000, 8);
#endif
    ldrInit();

#ifdef DISPLAY_TJC_480X272
    g_cfg.clockTheme = normalizeTjcTheme(g_cfg.clockTheme);
    Serial.printf("[CFG] ssid='%s' city='%s' rot=%u buzz=%u\n",
                  g_cfg.ssid, g_cfg.city,
                  static_cast<unsigned>(g_cfg.rotation),
                  static_cast<unsigned>(g_cfg.buzzerPin));
    tjcInit(g_cfg.rotation);
    encoderInit();
    extButtonsApplyConfig(g_cfg);

    if (needsSetup(g_cfg)) {
        runSetupPortal(g_cfg);
    }

    uiTjcSplashRun();
#else
    tft.init();
    tft.setRotation(g_cfg.rotation);
    touchInit(g_cfg.rotation);
    tft.fillScreen(COL_BG);

    uint16_t cal[5] = {0};
    if (loadTouchCal(cal)) {
#ifdef CYD_2432S028R
        touchSetCal(cal);
#else
        tft.setTouch(cal);
#endif
    } else {
        runTouchCalibration(tft);
    }

    if (needsSetup(g_cfg)) {
        runSetupPortal(tft, g_cfg);
    }

    uiBootSplashRun(tft);
#endif

    connectWifiWithUi();
    netInit(g_cfg);
    netStartTask();
    radioInit(g_cfg);
    radioStartTask();
    aiInit(g_cfg);
    aiStartTask();
    uiPomodoroInit(g_pomo);

    if (WiFi.status() == WL_CONNECTED) {
        webUiStart(g_cfg);
        g_webStarted = true;
    }

    enterPage(PageId::CLOCK);
}

#ifdef DISPLAY_TJC_480X272
static void tjcRedrawActivePage(bool fetching) {
    switch (g_page) {
        case PageId::WEATHER:
            if (g_wxDetailDay >= 0) uiTjcWeatherDrawHourly(g_cfg, g_wx, static_cast<uint8_t>(g_wxDetailDay), fetching);
            else uiTjcWeatherDraw(g_cfg, g_wx, fetching);
            break;
        case PageId::MARKET:   uiTjcMarketDraw(g_cfg, g_mk, g_marketFocusRow, fetching); break;
        case PageId::WORLD:    uiTjcWorldDraw(g_cfg, fetching); break;
        case PageId::ALARM:    uiTjcAlarmDraw(g_cfg, g_tjcAlarmSelIdx, g_alarmEditIdx, g_tjcAlarmEditField, g_tjcPageControlActive, fetching); break;
        case PageId::NEWS:     uiTjcNewsDraw(g_news, g_newsIdx, g_tjcPageControlActive, fetching); break;
        case PageId::MUSIC:    uiTjcMusicDraw(g_cfg, g_radio, g_tjcRadioSelIdx, g_tjcRadioVolMode, g_tjcPageControlActive, fetching); break;
        case PageId::MENU:     uiTjcMenuDraw(g_cfg, g_tjcMenuIdx, g_upd.available); break;
        case PageId::SETTINGS: uiTjcSettingsDraw(g_cfg, g_upd, g_tjcSettingsIdx, g_tjcBriEditMode); break;
        case PageId::NIGHT:    uiTjcNightDraw(g_cfg, g_wx); break;
        case PageId::AI_CHAT:  uiTjcAiDraw(g_cfg, g_ai, g_aiScrollLine); break;
        default: break;
    }
    encoderClearPending();
}
#endif

void loop() {
    const uint32_t now = millis();

    if (!g_webStarted && WiFi.status() == WL_CONNECTED) {
        webUiStart(g_cfg);
        g_webStarted = true;
    }
    webUiLoop();
    handleWebAction(webUiPollAction());

#ifdef DISPLAY_TJC_480X272
    {
        const EncoderEvent ev = encoderPoll();
        if (ev.type != EncoderEventType::NONE) {
            g_volBannerClearAtMs = 0;
        }
        handleEncoderEvent(ev, now);
    }
    if (g_page == PageId::AI_CHAT && !g_extPttRecording) {
        const bool down = encoderIsButtonStableDown();
        if (down) {
            if (g_aiPttPressStartMs == 0) {
                g_aiPttPressStartMs = now;
            } else if (!g_aiPttRecording && (now - g_aiPttPressStartMs) >= 220) {
                g_aiPttRecording = true;
                g_aiScrollLine = 0;
                aiStartRecording();
            }
        } else {
            if (g_aiPttRecording) {
                g_aiPttRecording = false;
                aiStopRecording(true);
                encoderSuppressNextClick();
            }
            g_aiPttPressStartMs = 0;
        }
    }
#ifdef ESP_MUSE_PROTO
    {
        const ExtButtonEvents eb = extButtonsPoll(now);
        if (eb.volSteps != 0) {
            adjustVolumeBySteps(eb.volSteps, now);
        }
        if (g_ringingIdx >= 0) {
            if (eb.pttPressedEdge) {
                g_ringPttDownMs = now;
                g_ringPttConsumed = false;
            }
            if (eb.pttDown && g_ringPttDownMs != 0 && !g_ringPttConsumed && (now - g_ringPttDownMs) >= 900UL) {
                g_ringPttConsumed = true;
                g_ringPttDownMs = 0;
                stopRingingAlarm(false, now);
            }
            if (eb.pttReleasedEdge) {
                if (!g_ringPttConsumed && g_ringPttDownMs != 0) {
                    g_ringPttDownMs = 0;
                    stopRingingAlarm(true, now);
                }
                g_ringPttDownMs = 0;
                g_ringPttConsumed = false;
            }
        } else {
            if (!eb.pttDown) {
                g_ringPttConsumed = false;
                g_ringPttDownMs = 0;
            }
            if (eb.pttPressedEdge && !g_ringPttConsumed && !g_updatePromptOpen) {
                if (g_page == PageId::NIGHT) {
                    g_nightWakeUntilMs = now + 120000UL;
                    g_page = PageId::CLOCK;
                }
                if (g_page != PageId::AI_CHAT) {
                    g_globalPttActive = true;
                    g_globalPttReturnPage = g_page;
                    g_globalPttResumeRadio = radioIsPlaying();
                    g_globalPttRadioIdx = g_cfg.radioActiveIdx;
                    g_globalPttActionChangedPage = false;
                    g_globalPttActionChangedRadio = false;
                    g_globalPttReturnAtMs = 0;
                    enterPage(PageId::AI_CHAT);
                }
                g_extPttRecording = true;
                g_aiScrollLine = 0;
                aiStartRecording();
            }
            if (eb.pttReleasedEdge && g_extPttRecording) {
                g_extPttRecording = false;
                aiStopRecording(true);
            }
        }
    }
#endif
    if (g_volBannerClearAtMs != 0 && now >= g_volBannerClearAtMs) {
        g_volBannerClearAtMs = 0;
        if (g_page == PageId::CLOCK) {
            uiTjcClockEnter(g_cfg, g_wx);
        } else if (g_ringingIdx < 0) {
            g_dirty = true;
        }
    }
    if (!extButtonsUsesPin(0) && encoderPollBootPortal(now)) {
        radioStop();
        runSetupPortal(g_cfg);
    }
    if (!g_draggingSlider && !g_updatePromptOpen && g_dirty) {
        g_dirty = false;
        tjcRedrawActivePage(netIsFetching());
    }
#else
    handleTouchEvent(touchPoll(tft), now);
#endif
    if (g_volSavePending && now >= g_volSaveAtMs) {
        g_volSavePending = false;
        saveConfig(g_cfg);
    }
#ifdef ESP_MUSE_PROTO
    {
        AiDeviceAction aiAct{};
        if (aiPollDeviceAction(aiAct)) {
            handleAiDeviceAction(aiAct, now);
        }
        uint32_t doneMs = 0;
        const AiJobKind doneKind = aiGetLastCompletedJob(doneMs);
        if (doneMs != 0 && doneMs != g_lastSeenAiJobMs) {
            g_lastSeenAiJobMs = doneMs;
#ifdef DISPLAY_TJC_480X272
            if (doneKind == AiJobKind::PTT_VOICE && g_globalPttActive) {
                g_globalPttReturnAtMs = now + 1500UL;
            }
#endif
            if (doneKind == AiJobKind::HOURLY && g_hourlyResumeRadio) {
                g_hourlyResumeRadio = false;
                if (g_ringingIdx < 0) {
                    radioPlay(g_hourlyRadioIdx);
                }
            }
        }
#ifdef DISPLAY_TJC_480X272
        if (g_globalPttReturnAtMs != 0 && now >= g_globalPttReturnAtMs &&
            aiGetStatus() == AiStatus::IDLE && !g_extPttRecording) {
            g_globalPttReturnAtMs = 0;
            const bool retPage = !g_globalPttActionChangedPage;
            const bool resumeRad = !g_globalPttActionChangedRadio && g_globalPttResumeRadio;
            const PageId targetPg = g_globalPttReturnPage;
            const uint8_t targetSt = g_globalPttRadioIdx;
            g_globalPttActive = false;
            if (retPage && g_page == PageId::AI_CHAT) {
                enterPage(targetPg);
            }
            if (resumeRad && g_ringingIdx < 0) {
                radioPlay(targetSt);
            }
        }
#endif
    }
#endif
    batteryTick(now);
    ldrTick(now, g_cfg, g_page == PageId::NIGHT);
#ifndef DISPLAY_TJC_480X272
    if (g_page == PageId::WEATHER && g_wxDetailDay < 0 && !g_draggingSlider && !g_dirty && !g_updatePromptOpen && g_wx.valid && g_ringingIdx < 0) {
        uiWeatherTick(tft, g_cfg, g_wx, now);
    }
#endif

    // 5x WS2812B LED status & visualizer update
    ledTick(now, g_cfg, g_page, g_ringingIdx >= 0, g_pomo, g_radio, g_wx, g_mk, g_marketFocusRow, netIsWifiConnected());

    // Alarm ringing flash & PCM5102A chime / optional buzzer + 120s fade-in
    if (g_ringingIdx >= 0) {
        const AlarmItem& ra = g_cfg.alarms[g_ringingIdx];
        if (ra.fadeIn) {
            const uint8_t targetVol = static_cast<uint8_t>(20U + min<uint32_t>(80U, ((now - g_alarmStartMs) * 80UL) / 120000UL));
            if (targetVol != g_alarmLastRampVol) {
                g_alarmLastRampVol = targetVol;
                radioSetVolume(targetVol);
            }
        }
        if ((now - g_lastRingFlashMs) >= 550) {
            g_ringInvert = !g_ringInvert;
#ifdef DISPLAY_TJC_480X272
            char sub[48];
            buildAlarmSoundSub(ra, ra.fadeIn ? g_alarmLastRampVol : g_cfg.volume, sub, sizeof(sub));
            uiTjcAlarmRingingDraw(ra, g_ringInvert, false, sub);
#else
            uiAlarmRingingDraw(tft, ra, g_ringInvert);
#endif
            g_lastRingFlashMs = millis();
            const bool needChimeFallback = (ra.soundMode == 0) ||
                                           ((now - g_alarmStartMs) >= 10000UL && !radioIsPlaying());
            if (needChimeFallback) {
                if (g_cfg.buzzerPin > 0 && g_ringInvert) {
                    tone(g_cfg.buzzerPin, 2200, 180);
                }
                if (g_cfg.buzzerPin == 0 && (now - g_lastChimeMs) >= 1800) {
                    g_lastChimeMs = now;
                    audioPlayChime();
                }
            }
        }
        delay(5);
        return;
    }

#ifndef DISPLAY_TJC_480X272
    if (uiPomodoroTick(g_pomo, now) && g_page == PageId::POMODORO) {
        g_dirty = true;
    }
#endif

    if ((now - g_lastUiPollMs) >= 100) {
        g_lastUiPollMs = now;
        netCopyWeather(g_wx);
        netCopyNews(g_news);
        netCopyMarket(g_mk);
        netCopyUpdateInfo(g_upd);
        radioCopyState(g_radio);
        const bool fetching = netIsFetching();

        checkAlarmsAndNight(now);

        if (g_upd.updatedAtMs != g_lastUpdMs) {
            g_lastUpdMs = g_upd.updatedAtMs;
            if (g_page == PageId::SETTINGS || g_page == PageId::MENU) {
                g_dirty = true;
            }
            if (g_upd.available && !g_updatePromptOpen && g_ringingIdx < 0 &&
                g_page != PageId::NIGHT && !g_draggingSlider) {
                const bool notSkipped = (strcmp(g_upd.latestVer, g_cfg.skippedUpdateVer) != 0);
                if (g_upd.manualTrigger || (!g_updatePromptAutoShown && notSkipped)) {
                    g_updatePromptAutoShown = true;
                    g_updatePromptOpen = true;
#ifdef DISPLAY_TJC_480X272
                    g_tjcUpdFocusBtn = 1;
                    uiTjcDrawUpdatePrompt(g_upd, g_tjcUpdFocusBtn);
#else
                    uiDrawUpdatePrompt(tft, g_upd);
#endif
                }
            }
        }

        if (g_wx.updatedAtMs != g_lastWxMs) {
            g_lastWxMs = g_wx.updatedAtMs;
            if (g_page == PageId::WEATHER) g_dirty = true;
        }
        if (g_news.updatedAtMs != g_lastNewsMs) {
            g_lastNewsMs = g_news.updatedAtMs;
            if (g_page == PageId::NEWS) g_dirty = true;
        }
        if (g_mk.updatedAtMs != g_lastMkMs) {
            g_lastMkMs = g_mk.updatedAtMs;
            if (g_page == PageId::MARKET) g_dirty = true;
        }
        if (g_radio.updatedAtMs != g_lastRadioUpdatedMs) {
            g_lastRadioUpdatedMs = g_radio.updatedAtMs;
            if (g_page == PageId::MUSIC) g_dirty = true;
        }
#ifdef DISPLAY_TJC_480X272
        aiCopyState(g_ai);
        if (g_ai.updatedAtMs != g_lastAiUpdatedMs) {
            g_lastAiUpdatedMs = g_ai.updatedAtMs;
            if (g_page == PageId::AI_CHAT) {
                if (g_ai.status == AiStatus::THINKING || g_ai.status == AiStatus::SPEAKING) {
                    g_aiScrollLine = 0;
                }
                g_dirty = true;
            }
        }
#endif
        if (fetching != g_lastFetching) {
            g_lastFetching = fetching;
            if (g_page != PageId::CLOCK && g_page != PageId::NIGHT && g_page != PageId::SETTINGS) {
                g_dirty = true;
            }
        }

        if (!g_draggingSlider && !g_updatePromptOpen && g_cfg.autoCycle && g_ringingIdx < 0 &&
            (g_page == PageId::CLOCK || (g_page == PageId::WEATHER && g_wxDetailDay < 0) || g_page == PageId::MARKET)) {
            const uint32_t holdMs = (g_page == PageId::CLOCK) ? AUTO_CYCLE_CLOCK_HOLD_MS : AUTO_CYCLE_MS;
            if ((now - g_autoCycleLastMs) >= holdMs) {
                g_autoCycleLastMs = now;
                if (g_page == PageId::CLOCK) enterPage(PageId::WEATHER);
                else if (g_page == PageId::WEATHER) enterPage(PageId::MARKET);
                else enterPage(PageId::CLOCK);
            }
        }

        if (g_cfg.autoCycle && (g_page == PageId::WEATHER || g_page == PageId::MARKET)) {
            struct tm ti{};
            if (getLocalTime(&ti, 2)) {
                if (g_lastTopBarMin >= 0 && ti.tm_min != g_lastTopBarMin) {
                    g_dirty = true;
                }
                g_lastTopBarMin = ti.tm_min;
            }
        }

        if (g_draggingSlider || g_updatePromptOpen) {
            // Keep interactive slider or update confirmation modal undisturbed
        } else if (g_page == PageId::CLOCK) {
#ifdef DISPLAY_TJC_480X272
            uiTjcClockTick(g_cfg, g_wx, fetching);
#else
            uiClockTick(tft, g_cfg, g_wx, fetching);
#endif
        } else if (g_page == PageId::WORLD) {
            struct tm ti{};
            if (getLocalTime(&ti, 2) && ti.tm_min != g_lastWorldMin) {
                g_lastWorldMin = ti.tm_min;
                g_dirty = true;
            }
        } else if (g_page == PageId::NIGHT) {
            struct tm ti{};
            if (getLocalTime(&ti, 2) && ti.tm_min != g_lastNightMin) {
                g_lastNightMin = ti.tm_min;
                g_dirty = true;
            }
        } else if (g_page == PageId::NEWS && g_news.valid && g_news.count > 1) {
            if ((now - g_newsCycleMs) >= NEWS_AUTO_CYCLE_MS) {
                g_newsCycleMs = now;
                g_newsIdx = (g_newsIdx + 1) % g_news.count;
                g_dirty = true;
            }
        } else if (g_page == PageId::MARKET && g_mk.valid && !g_dirty) {
            if ((now - g_marketFocusMs) >= 2500UL) {
                const uint8_t prev = g_marketFocusRow;
                g_marketFocusRow = (g_marketFocusRow + 1) % 5;
                g_marketFocusMs = now;
#ifdef DISPLAY_TJC_480X272
                uiTjcMarketUpdateHighlight(g_mk, prev, g_marketFocusRow);
#else
                uiMarketUpdateHighlight(tft, g_mk, prev, g_marketFocusRow);
#endif
            }
        } else if (g_page == PageId::MUSIC && g_radio.isPlaying && !g_dirty) {
#ifdef DISPLAY_TJC_480X272
            uiTjcMusicDrawMeter(g_radio);
#else
            uiMusicDrawMeter(tft, g_radio);
#endif
        }
#ifdef DISPLAY_TJC_480X272
        else if (g_page == PageId::AI_CHAT && !g_dirty &&
                 (g_ai.status == AiStatus::RECORDING || g_ai.status == AiStatus::SPEAKING)) {
            uiTjcAiDrawMeter(g_ai);
        }
#endif

#ifdef DISPLAY_TJC_480X272
        if (!g_draggingSlider && !g_updatePromptOpen && g_dirty) {
            g_dirty = false;
            tjcRedrawActivePage(fetching);
        }
#else
        if (!g_draggingSlider && !g_updatePromptOpen && g_dirty) {
            g_dirty = false;
            switch (g_page) {
                case PageId::WEATHER:
                    if (g_wxDetailDay >= 0) uiWeatherDrawHourly(tft, g_cfg, g_wx, static_cast<uint8_t>(g_wxDetailDay), fetching);
                    else uiWeatherDraw(tft, g_cfg, g_wx, fetching);
                    break;
                case PageId::MARKET:   uiMarketDraw(tft, g_cfg, g_mk, g_marketFocusRow, fetching); break;
                case PageId::WORLD:    uiWorldDraw(tft, g_cfg, fetching); break;
                case PageId::ALARM:    uiAlarmDraw(tft, g_cfg, g_alarmEditIdx, fetching); break;
                case PageId::NEWS:     uiNewsDraw(tft, g_news, g_newsIdx, fetching); break;
                case PageId::POMODORO: uiPomodoroDraw(tft, g_pomo, fetching); break;
                case PageId::MUSIC:    uiMusicDraw(tft, g_radio, fetching); break;
                case PageId::MENU:     uiMenuDraw(tft, g_cfg, g_upd.available); break;
                case PageId::SETTINGS: uiSettingsDraw(tft, g_cfg, g_upd); break;
                case PageId::NIGHT:    uiNightDraw(tft, g_cfg, g_wx); break;
                default: break;
            }
        }
#endif
    }

    delay(5);
}
