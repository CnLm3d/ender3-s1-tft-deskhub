#include "ui_tjc.h"

#ifdef DISPLAY_TJC_480X272

#include "config.h"
#include "encoder_input.h"
#include "net_services.h"
#include "tjc_display.h"
#include <Arduino.h>
#include <WiFi.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

namespace {

// Bottom navigation bar tab indices (8 items, 0..7)
const char* const TAB_LABELS[8] = {
    "Saat", "Hava", "Piyasa", "Dunya", "Alarm", "Haber", "Radyo", "Menu"
};

int8_t g_clkLastH = -1;
int8_t g_clkLastM = -1;
int8_t g_clkLastS = -1;
int8_t g_clkLastDay = -1;
int8_t g_clkPrevDigits[4] = {-1, -1, -1, -1};
bool   g_clkLastWxValid = false;
int16_t g_clkLastTemp = -999;
uint8_t g_clkLastTheme = 255;
uint8_t g_tetrisNextIdx = 255;
uint32_t g_clkEnterMs = 0;
bool g_clkPreviewDone = false;

void drawTopBar(const char* title, const char* rightPill, bool fetching, bool showClock = false, bool highlightPill = false) {
    const auto& p = uiPalette();
    tjcFillRect(0, 0, SCREEN_W, 28, p.surface);
    tjcDrawHLine(0, 28, SCREEN_W, p.border);

    // Wi-Fi status dot + optional fetching indicator
    const bool wifiOk = netIsWifiConnected();
    const uint16_t wifiCol = wifiOk ? p.ok : p.err;
    tjcFillCircle(14, 14, 4, wifiCol);
    if (fetching) {
        tjcFillCircle(26, 14, 3, p.accent2);
    }

    tjcDrawText(fetching ? 36 : 26, 6, title ? title : "", TjcFont::F8X16, p.text, p.surface, false, TjcAlign::LEFT);

    char rightBuf[24]{};
    if (showClock) {
        struct tm ti{};
        if (getLocalTime(&ti, 2)) {
            snprintf(rightBuf, sizeof(rightBuf), "%02d:%02d", ti.tm_hour, ti.tm_min);
        } else {
            strlcpy(rightBuf, "--:--", sizeof(rightBuf));
        }
    } else if (rightPill && rightPill[0]) {
        strlcpy(rightBuf, rightPill, sizeof(rightBuf));
    }

    if (rightBuf[0]) {
        const int16_t pw = max<int16_t>(68, static_cast<int16_t>(tjcTextWidth(rightBuf, TjcFont::F8X16)) + 16);
        const int16_t px = SCREEN_W - pw - 8;
        const uint16_t pillBg = highlightPill ? p.ok : p.cardTop;
        const uint16_t pillBorder = highlightPill ? p.ok : p.border;
        const uint16_t pillFg = highlightPill ? p.onAccent : p.accent;
        tjcFillRoundRect(px, 4, pw, 20, 5, pillBg);
        tjcDrawRoundRect(px, 4, pw, 20, 5, pillBorder);
        tjcDrawText(px + pw / 2, 6, rightBuf, TjcFont::F8X16, pillFg, pillBg, false, TjcAlign::CENTER);
    }
}

void drawBottomNav(uint8_t activeTabIdx, const char* hint = nullptr) {
    (void)hint;
    const auto& p = uiPalette();
    tjcFillRect(0, 242, SCREEN_W, 30, p.surface);
    tjcDrawHLine(0, 241, SCREEN_W, p.border);

    if (activeTabIdx < 7) {
        const uint8_t prevIdx = (activeTabIdx + 6) % 7;
        const uint8_t nextIdx = (activeTabIdx + 1) % 7;

        char leftBuf[20];
        snprintf(leftBuf, sizeof(leftBuf), "< %s", TAB_LABELS[prevIdx]);
        tjcDrawText(10, 248, leftBuf, TjcFont::F8X16, p.muted, p.surface, true, TjcAlign::LEFT);

        const int16_t pillW = 116;
        const int16_t pillX = (SCREEN_W - pillW) / 2;
        const uint16_t pillFg = uiIsLightTheme() ? p.onAccent : p.bg;
        tjcFillRoundRect(pillX, 244, pillW, 20, 4, p.accent);
        tjcDrawText(SCREEN_W / 2, 246, TAB_LABELS[activeTabIdx], TjcFont::F8X16,
                    pillFg, p.accent, true, TjcAlign::CENTER);

        // 7 compact page indicator dots underneath center pill
        const int16_t dotsX0 = (SCREEN_W - (7 * 10 - 4)) / 2;
        for (uint8_t i = 0; i < 7; ++i) {
            tjcFillRect(dotsX0 + i * 10, 267, 6, 3, (i == activeTabIdx) ? p.accent2 : p.border);
        }

        char rightBuf[20];
        snprintf(rightBuf, sizeof(rightBuf), "%s >", TAB_LABELS[nextIdx]);
        tjcDrawText(470, 248, rightBuf, TjcFont::F8X16, p.muted, p.surface, true, TjcAlign::RIGHT);
    } else {
        tjcDrawText(10, 248, "Uzun: Saat", TjcFont::F8X16, p.muted, p.surface, true, TjcAlign::LEFT);

        const int16_t pillW = 116;
        const int16_t pillX = (SCREEN_W - pillW) / 2;
        const uint16_t pillFg = uiIsLightTheme() ? p.onAccent : p.bg;
        tjcFillRoundRect(pillX, 245, pillW, 22, 4, p.accent);
        tjcDrawText(SCREEN_W / 2, 248, TAB_LABELS[7], TjcFont::F8X16,
                    pillFg, p.accent, true, TjcAlign::CENTER);

        tjcDrawText(470, 248, "Bas: Aç", TjcFont::F8X16, p.accent2, p.surface, true, TjcAlign::RIGHT);
    }
}

const char* repeatLabel(uint8_t mode) {
    if (mode == 1) return "Hafta İçi";
    if (mode == 2) return "Hafta Sonu";
    return "Her Gün";
}

const char* dayLabelFromIso(const char* iso, int offsetIdx) {
    if (offsetIdx == 0) return "Bugün";
    if (offsetIdx == 1) return "Yarın";
    int y = 0, m = 0, d = 0;
    if (iso && sscanf(iso, "%d-%d-%d", &y, &m, &d) == 3) {
        struct tm t{};
        t.tm_year = y - 1900;
        t.tm_mon = m - 1;
        t.tm_mday = d;
        t.tm_hour = 12;
        mktime(&t);
        if (t.tm_wday >= 0 && t.tm_wday < 7) {
            return TR_DAYS_SHORT[t.tm_wday];
        }
    }
    return "---";
}

void drawClockFooterBar(const tm& ti, bool hasTime, const DeviceConfig& cfg, const WeatherData& wx,
                        uint16_t boxBg, uint16_t boxBorder, uint16_t fg, uint16_t wxCol) {
    tjcFillRect(16, 192, 448, 42, boxBg);
    tjcDrawRect(16, 192, 448, 42, boxBorder);

    char dateBuf[48];
    if (hasTime) {
        snprintf(dateBuf, sizeof(dateBuf), "%02d %s %04d • %s",
                 ti.tm_mday, TR_MONTHS_SHORT[ti.tm_mon % 12],
                 ti.tm_year + 1900, TR_DAYS_LONG[ti.tm_wday % 7]);
    } else {
        strlcpy(dateBuf, "NTP Zaman Senkronu Bekleniyor", sizeof(dateBuf));
    }
    tjcDrawText(28, 203, dateBuf, TjcFont::F10X20, fg, boxBg, false, TjcAlign::LEFT);

    if (wx.valid) {
        char wxBuf[20];
        snprintf(wxBuf, sizeof(wxBuf), "%d°C", static_cast<int>(lroundf(wx.tempC)));
        tjcDrawText(452, 203, wxBuf, TjcFont::F10X20, wxCol, boxBg, false, TjcAlign::RIGHT);
    } else {
        tjcDrawText(452, 205, cfg.city, TjcFont::F8X16, wxCol, boxBg, false, TjcAlign::RIGHT);
    }
}

void drawFlipHinge(int16_t cx, int16_t cy, int16_t cw) {
    const auto& p = uiPalette();
    tjcFillRect(cx + 2, cy + 73, cw - 4, 2, 0x0000);
    tjcFillRect(cx + 4, cy + 70, 5, 7, p.border);
    tjcFillRect(cx + cw - 9, cy + 70, 5, 7, p.border);
}

void animateFlipCardTjc(int16_t cx, int16_t cy, int16_t cw, int16_t ch, int8_t val, uint16_t cardBg) {
    const auto& p = uiPalette();
    const int16_t midY = cy + ch / 2;
    const int16_t halfH = ch / 2 - 2;
    const char d0 = (val >= 0) ? ('0' + val / 10) : '-';
    const char d1 = (val >= 0) ? ('0' + val % 10) : '-';

    // Phase A: Top leaf folds downward toward center hinge
    for (int k = 1; k <= 4; ++k) {
        if (encoderHasPendingInput()) break;
        const int16_t drop = static_cast<int16_t>((halfH * k) / 4);
        tjcFillRect(cx + 2, cy + 2, cw - 4, drop, p.surface);
        const int16_t rem = halfH - drop;
        if (rem > 0) {
            tjcFillRect(cx + 2, cy + 2 + drop, cw - 4, rem, p.hinge);
            tjcFillRect(cx + 2, cy + 2 + drop, cw - 4, min<int16_t>(2, rem), p.muted);
            tjcFillRect(cx + 2, cy + drop, cw - 4, 2, 0x0000);
        }
        drawFlipHinge(cx, cy, cw);
        tjcUpdate();
        delay(45);
    }

    // Midpoint hinge flash: reveal new top half while bottom leaf flips down
    if (!encoderHasPendingInput()) {
        tjcFillRect(cx + 2, cy + 2, cw - 4, ch - 4, cardBg);
        tjcDrawBigDigit(cx + 20, cy + 20, 62, 106, 10, d0, p.text, cardBg, 0);
        tjcDrawBigDigit(cx + 100, cy + 20, 62, 106, 10, d1, p.text, cardBg, 0);
        tjcFillRect(cx + 2, midY + 1, cw - 4, halfH, p.hinge);
        tjcFillRect(cx + 2, midY - 1, cw - 4, 3, p.muted);
        tjcUpdate();
        delay(35);
    }

    // Phase B: New bottom half progressively unfolds behind falling leaf edge
    for (int k = 1; k <= 3; ++k) {
        if (encoderHasPendingInput()) break;
        const int16_t unfold = static_cast<int16_t>((halfH * k) / 4);
        tjcFillRect(cx + 2, midY + 1, cw - 4, unfold, cardBg);
        tjcDrawBigDigit(cx + 20, cy + 20, 62, 106, 10, d0, p.text, cardBg, 0);
        tjcDrawBigDigit(cx + 100, cy + 20, 62, 106, 10, d1, p.text, cardBg, 0);
        const int16_t rem = halfH - unfold;
        if (rem > 0) {
            tjcFillRect(cx + 2, midY + 1 + unfold, cw - 4, rem, p.hinge);
            tjcFillRect(cx + 2, midY + 1 + unfold, cw - 4, min<int16_t>(2, rem), p.muted);
            if (rem > 2) {
                tjcFillRect(cx + 2, midY + 3 + unfold, cw - 4, min<int16_t>(3, rem - 2), 0x0000);
            }
        }
        drawFlipHinge(cx, cy, cw);
        tjcUpdate();
        delay(45);
    }

    // Settled final frame with crisp new digits
    tjcFillRect(cx + 2, cy + 2, cw - 4, halfH, cardBg);
    tjcFillRect(cx + 2, midY + 1, cw - 4, halfH, cardBg);
    tjcDrawBigDigit(cx + 20, cy + 20, 62, 106, 10, d0, p.text, cardBg, 0);
    tjcDrawBigDigit(cx + 100, cy + 20, 62, 106, 10, d1, p.text, cardBg, 0);
    drawFlipHinge(cx, cy, cw);
}

void drawNixieColonTjc(bool on) {
    for (int16_t cy : {80, 118}) {
        tjcFillRect(232, cy - 10, 16, 20, 0x1041);
        tjcDrawRect(232, cy - 10, 16, 20, 0x528A);
        if (on) {
            tjcFillCircle(240, cy, 5, 0x91C0);
            tjcFillCircle(240, cy, 3, 0xFC83);
            tjcFillRect(239, cy - 1, 2, 2, 0xFED3);
        }
    }
}

// =========================================================================
// MARIO CLOCK HELPERS (PNG SPRITES + 12-FRAME PARABOLIC JUMP-HIT)
// =========================================================================
constexpr uint16_t MARIO_SKY = 0x5CB3;

void drawMarioBackgroundTjc(const tm& ti, bool hasTime, const DeviceConfig& cfg, const WeatherData& wx) {
    tjcDrawPicCrop(0, 29, SCREEN_W, 212, 0);

    char info[40];
    if (hasTime) {
        snprintf(info, sizeof(info), "%02d %s %s", ti.tm_mday, TR_MONTHS_SHORT[ti.tm_mon % 12], TR_DAYS_SHORT[ti.tm_wday % 7]);
    } else {
        strlcpy(info, "MARIO SAAT", sizeof(info));
    }
    tjcDrawText(14, 34, info, TjcFont::F8X16, 0xFFFF, MARIO_SKY, false, TjcAlign::LEFT);
    if (wx.valid) {
        char wBuf[28];
        snprintf(wBuf, sizeof(wBuf), "%s %d°C", cfg.city, static_cast<int>(lroundf(wx.tempC)));
        tjcDrawText(466, 34, wBuf, TjcFont::F8X16, 0xFF92, MARIO_SKY, false, TjcAlign::RIGHT);
    } else {
        tjcDrawText(466, 34, cfg.city, TjcFont::F8X16, 0xFF92, MARIO_SKY, false, TjcAlign::RIGHT);
    }
}

void animateMarioJumpHitTjc(int oldDigit, int newDigit) {
    constexpr int FRAMES = 12;
    for (int f = 0; f <= FRAMES; ++f) {
        if (encoderHasPendingInput()) {
            tjcDrawPicCrop(282, 34, 68, 174, 0);
            tjcDrawPic(284, 76, static_cast<uint16_t>(1 + (newDigit % 10)));
            tjcDrawPic(297, 172, 11);
            tjcUpdate();
            return;
        }
        const float t = static_cast<float>(f) / FRAMES;
        const float arc = 4.0f * t * (1.0f - t);
        const int16_t marioY = 172 - static_cast<int16_t>(lroundf(arc * 34.0f));
        const bool hit = (f >= FRAMES / 2);
        const int16_t bounce = (f == 6 || f == 7) ? -10 : ((f == 5 || f == 8) ? -5 : 0);

        tjcDrawPicCrop(282, 34, 68, 174, 0);
        if (f >= 6 && f <= 11) {
            const int16_t coinY = 58 - (f - 5) * 4;
            tjcDrawPic(306, coinY, 13);
        }
        tjcDrawPic(284, 76 + bounce, static_cast<uint16_t>(1 + ((hit ? newDigit : oldDigit) % 10)));
        tjcDrawPic(297, marioY, (arc > 0.15f) ? 12 : 11);
        tjcUpdate();
        delay(22);
    }
}

// =========================================================================
// TETRIS CLOCK HELPERS (PNG GLOSSY BLOCKS + SMOOTH 18PX ROW DROP)
// =========================================================================
constexpr uint16_t TETRIS_FIELD_BG = 0x0883;
constexpr uint16_t TETRIS_GRID_COL = 0x10E5;
constexpr uint16_t TETRIS_WALL_COL = 0x3A2C;
constexpr int16_t  TETRIS_COL_X[4] = {24, 90, 186, 252};
constexpr int16_t  TETRIS_BS       = 18;
constexpr int16_t  TETRIS_DY       = 114;

const char* const TETRIS_MAP[10][5] = {
    {"III", "S.L", "S.L", "O.J", "OOJ"},
    {".I.", "II.", ".I.", ".I.", "LLL"},
    {"III", "..L", "TTT", "Z..", "OOO"},
    {"LLL", "..L", "SSS", "..J", "JJJ"},
    {"S.L", "S.L", "TTT", "..J", "..J"},
    {"ZZZ", "Z..", "TTT", "..L", "OOO"},
    {"TTT", "T..", "ZZO", "ZOO", "JJO"},
    {"III", "..L", "..L", ".J.", ".J."},
    {"TTT", "S.L", "OOO", "Z.J", "ZZJ"},
    {"TTT", "S.L", "OOO", "..J", "JJJ"}
};

inline uint16_t tetroPicId(char k) {
    switch (k) {
        case 'I': return 25;
        case 'O': return 26;
        case 'T': return 27;
        case 'S': return 28;
        case 'Z': return 29;
        case 'L': return 30;
        case 'J': return 31;
        default:  return 25;
    }
}

void drawTetroCellTjc(int16_t x, int16_t y, int16_t bs, uint16_t col) {
    tjcFillRect(x, y, bs - 1, bs - 1, col);
    tjcDrawHLine(x, y, bs - 1, 0xFFFF);
    tjcDrawVLine(x, y, bs - 1, 0xFFFF);
}

void drawTetrisPieceTjc(int16_t bx, int16_t by, uint8_t kind) {
    static constexpr int8_t SHAPES[7][4][2] = {
        {{0,1},{1,1},{2,1},{3,1}}, // I
        {{1,0},{2,0},{1,1},{2,1}}, // O
        {{1,0},{0,1},{1,1},{2,1}}, // T
        {{1,0},{2,0},{0,1},{1,1}}, // S
        {{0,0},{1,0},{1,1},{2,1}}, // Z
        {{0,0},{0,1},{1,1},{2,1}}, // L
        {{2,0},{0,1},{1,1},{2,1}}  // J
    };
    const uint8_t k = kind % 7;
    tjcFillRect(bx - 2, by, 76, 40, TETRIS_FIELD_BG);
    for (int i = 0; i < 4; ++i) {
        tjcDrawPic(bx + SHAPES[k][i][0] * 18, by + 2 + SHAPES[k][i][1] * 18, static_cast<uint16_t>(25 + k));
    }
}

void drawTetrisFrameTjc() {
    const auto& p = uiPalette();
    tjcFillRect(12, 32, 314, 204, TETRIS_FIELD_BG);
    tjcDrawRect(12, 32, 314, 204, TETRIS_WALL_COL);

    for (int16_t gx = 24; gx <= 312; gx += TETRIS_BS) {
        tjcDrawVLine(gx, 33, 202, TETRIS_GRID_COL);
    }
    for (int16_t gy = 42; gy <= 222; gy += TETRIS_BS) {
        tjcDrawHLine(13, gy, 312, TETRIS_GRID_COL);
    }

    const char keys[6] = {'Z', 'I', 'O', 'S', 'T', 'L'};
    for (int i = 0; i < 17; ++i) {
        tjcDrawPic(16 + i * TETRIS_BS, 216, tetroPicId(keys[i % 6]));
    }

    tjcFillRect(336, 32, 132, 204, p.surface);
    tjcDrawRect(336, 32, 132, 204, p.border);
    tjcDrawText(402, 38, "SONRAKI", TjcFont::F8X16, p.cyan, p.surface, false, TjcAlign::CENTER);
    tjcDrawHLine(346, 108, 112, p.border);
}

void drawTetrisColumnStaticTjc(int colIdx, int digit) {
    const int16_t x0 = TETRIS_COL_X[colIdx];
    const int16_t cw = 3 * TETRIS_BS;
    tjcFillRect(x0, 38, cw, 174, TETRIS_FIELD_BG);
    tjcDrawVLine(x0, 38, 174, TETRIS_GRID_COL);
    tjcDrawVLine(x0 + TETRIS_BS, 38, 174, TETRIS_GRID_COL);
    tjcDrawVLine(x0 + 2 * TETRIS_BS, 38, 174, TETRIS_GRID_COL);
    for (int16_t gy = 42; gy <= 204; gy += TETRIS_BS) {
        tjcDrawHLine(x0, gy, cw, TETRIS_GRID_COL);
    }
    for (int r = 0; r < 5; ++r) {
        const char* row = TETRIS_MAP[digit % 10][r];
        for (int c = 0; c < 3; ++c) {
            if (row[c] != '.') {
                tjcDrawPic(x0 + c * TETRIS_BS, TETRIS_DY + r * TETRIS_BS, tetroPicId(row[c]));
            }
        }
    }
}

void animateTetrisDigitDropTjc(int colIdx, int newDigit) {
    const int16_t x0 = TETRIS_COL_X[colIdx];
    const int16_t cw = 3 * TETRIS_BS;
    tjcFillRect(x0, 38, cw, 174, TETRIS_FIELD_BG);
    tjcDrawVLine(x0, 38, 174, TETRIS_GRID_COL);
    tjcDrawVLine(x0 + TETRIS_BS, 38, 174, TETRIS_GRID_COL);
    tjcDrawVLine(x0 + 2 * TETRIS_BS, 38, 174, TETRIS_GRID_COL);
    for (int16_t gy = 42; gy <= 204; gy += TETRIS_BS) {
        tjcDrawHLine(x0, gy, cw, TETRIS_GRID_COL);
    }
    tjcUpdate();

    for (int r = 4; r >= 0; --r) {
        const char* rowStr = TETRIS_MAP[newDigit % 10][r];
        const int16_t targetY = TETRIS_DY + r * TETRIS_BS;
        int16_t prevY = -1;
        for (int16_t curY = 42; curY <= targetY; curY += TETRIS_BS) {
            if (encoderHasPendingInput()) {
                drawTetrisColumnStaticTjc(colIdx, newDigit);
                tjcUpdate();
                return;
            }
            if (prevY >= 42) {
                tjcFillRect(x0, prevY, cw, TETRIS_BS, TETRIS_FIELD_BG);
                tjcDrawVLine(x0, prevY, TETRIS_BS, TETRIS_GRID_COL);
                tjcDrawVLine(x0 + TETRIS_BS, prevY, TETRIS_BS, TETRIS_GRID_COL);
                tjcDrawVLine(x0 + 2 * TETRIS_BS, prevY, TETRIS_BS, TETRIS_GRID_COL);
                tjcDrawHLine(x0, prevY, cw, TETRIS_GRID_COL);
            }
            for (int c = 0; c < 3; ++c) {
                if (rowStr[c] != '.') {
                    tjcDrawPic(x0 + c * TETRIS_BS, curY, tetroPicId(rowStr[c]));
                }
            }
            tjcUpdate();
            delay(24);
            prevY = curY;
        }
    }
}

void drawMarketRow(int16_t y, const char* name, const char* sub,
                   const char* valStr, uint16_t valCol, float chgPct, bool highlighted) {
    const auto& p = uiPalette();
    const int16_t rx = 12;
    const int16_t rw = 456;
    const int16_t rh = 38;
    const uint16_t accentCol = (chgPct > 0.005f) ? p.ok : ((chgPct < -0.005f) ? p.err : p.gold);

    tjcFillRoundRect(rx, y, rw, rh, 6, p.surface);
    tjcDrawRoundRect(rx, y, rw, rh, 6, highlighted ? accentCol : p.border);
    if (highlighted) {
        tjcFillRect(rx + 3, y + 5, 4, rh - 10, accentCol);
    }

    const int16_t tx = highlighted ? 26 : 22;
    tjcDrawText(tx, y + 4, name, TjcFont::F8X16, highlighted ? accentCol : p.text, p.surface, true, TjcAlign::LEFT);
    tjcDrawText(tx, y + 20, sub, TjcFont::F8X16, p.muted, p.surface, true, TjcAlign::LEFT);

    tjcDrawText(348, y + 9, valStr, TjcFont::F10X20, valCol, p.surface, true, TjcAlign::RIGHT);

    const bool neg = chgPct < -0.005f;
    const uint16_t badgeBg = uiIsLightTheme()
        ? (neg ? 0xFDB6 : 0xC7B8)
        : (neg ? 0x30A2 : 0x1184);
    const uint16_t badgeFg = neg ? p.err : p.ok;
    tjcFillRoundRect(362, y + 8, 96, 22, 5, badgeBg);

    char chgBuf[16];
    if (fabsf(chgPct) < 0.005f) {
        strlcpy(chgBuf, "TCMB", sizeof(chgBuf));
    } else {
        snprintf(chgBuf, sizeof(chgBuf), "%+.2f%%", chgPct);
    }
    tjcDrawText(410, y + 11, chgBuf, TjcFont::F8X16, badgeFg, badgeBg, true, TjcAlign::CENTER);
}

void drawMarketRowByIndex(const MarketData& mk, uint8_t idx, bool highlighted) {
    const auto& p = uiPalette();
    char valBuf[24];
    switch (idx % 5) {
        case 0:
            snprintf(valBuf, sizeof(valBuf), "%.2f TL", mk.usdTry);
            drawMarketRow(34, "USD / TRY", "TCMB Satış", valBuf, p.text, mk.usdChg, highlighted);
            break;
        case 1:
            snprintf(valBuf, sizeof(valBuf), "%.2f TL", mk.eurTry);
            drawMarketRow(75, "EUR / TRY", "TCMB Satış", valBuf, p.text, mk.eurChg, highlighted);
            break;
        case 2:
            snprintf(valBuf, sizeof(valBuf), "%.2f TL", mk.gbpTry);
            drawMarketRow(116, "GBP / TRY", "TCMB Satış", valBuf, p.text, mk.gbpChg, highlighted);
            break;
        case 3:
            snprintf(valBuf, sizeof(valBuf), "%.0f TL", mk.gramAltinTry);
            drawMarketRow(157, "GRAM ALTIN", "24 Ayar", valBuf, p.gold, mk.gramChg, highlighted);
            break;
        default:
            snprintf(valBuf, sizeof(valBuf), "%.0f $", mk.onsAltinUsd);
            drawMarketRow(198, "ONS ALTIN", "XAU / USD", valBuf, p.gold, mk.onsChg, highlighted);
            break;
    }
}

struct MenuTileMeta {
    const char* title;
    const char* sub;
};

#ifdef ESP_MUSE_PROTO
constexpr uint8_t TJC_MENU_TILE_COUNT = 9;
constexpr MenuTileMeta MENU_TILES[9] = {
    {"Saat",      "5 Tema"},
    {"Hava",      "Tahmin"},
    {"Piyasa",    "TCMB"},
    {"Dünya",     "4 Şehir"},
    {"Alarm",     "3 Alarm"},
    {"Haber",     "Gündem"},
    {"Radyo",     "MP3 DAC"},
    {"AI Sohbet", "Bas-Konuş"},
    {"Ayarlar",   "Sistem"}
};

void drawMenuTile(uint8_t idx, bool focused, bool hasUpdate) {
    const auto& p = uiPalette();
    const uint16_t tileColors[9] = {
        p.accent, p.cyan, p.gold, p.accent2, p.err, p.purple, p.radio, p.cyan, p.muted
    };

    const int16_t col = idx % 3;
    const int16_t row = idx / 3;
    const int16_t w = 148;
    const int16_t h = 62;
    const int16_t x = 10 + col * (w + 8);
    const int16_t y = 36 + row * (h + 6);

    const uint16_t bg = focused ? p.cardTop : p.surface;
    const uint16_t border = focused ? tileColors[idx] : p.border;

    tjcFillRoundRect(x, y, w, h, 8, bg);
    tjcDrawRoundRect(x, y, w, h, 8, border);
    if (focused) {
        tjcFillRect(x + 4, y + 8, 4, h - 16, tileColors[idx]);
    }

    tjcFillRect(x + 12, y + 14, 10, 14, tileColors[idx]);
    tjcDrawText(x + 28, y + 11, MENU_TILES[idx].title, TjcFont::F10X20, p.text, bg, false, TjcAlign::LEFT);
    tjcDrawText(x + 12, y + 38, MENU_TILES[idx].sub, TjcFont::F8X16, p.muted, bg, false, TjcAlign::LEFT);

    if (idx == 8 && hasUpdate) {
        tjcFillRect(x + w - 14, y + 8, 6, 6, p.ok);
    }
}
#else
constexpr uint8_t TJC_MENU_TILE_COUNT = 8;
constexpr MenuTileMeta MENU_TILES[8] = {
    {"Saat",    "5 Tema"},
    {"Hava",    "Tahmin"},
    {"Piyasa",  "TCMB"},
    {"Dünya",   "4 Şehir"},
    {"Alarm",   "3 Alarm"},
    {"Haber",   "Gündem"},
    {"Radyo",   "MP3 DAC"},
    {"Ayarlar", "Sistem"}
};

void drawMenuTile(uint8_t idx, bool focused, bool hasUpdate) {
    const auto& p = uiPalette();
    const uint16_t tileColors[8] = {
        p.accent, p.cyan, p.gold, p.accent2, p.err, p.purple, p.radio, p.muted
    };

    const int16_t col = idx % 4;
    const int16_t row = idx / 4;
    const int16_t w = 110;
    const int16_t h = 92;
    const int16_t x = 10 + col * (w + 6);
    const int16_t y = 38 + row * (h + 8);

    const uint16_t bg = focused ? p.cardTop : p.surface;
    const uint16_t border = focused ? tileColors[idx] : p.border;

    tjcFillRoundRect(x, y, w, h, 8, bg);
    tjcDrawRoundRect(x, y, w, h, 8, border);
    if (focused) {
        tjcFillRect(x + 4, y + 8, 4, h - 16, tileColors[idx]);
    }

    tjcFillRect(x + 14, y + 18, 12, 16, tileColors[idx]);
    tjcDrawText(x + 32, y + 16, MENU_TILES[idx].title, TjcFont::F10X20, p.text, bg, false, TjcAlign::LEFT);
    tjcDrawText(x + 14, y + 54, MENU_TILES[idx].sub, TjcFont::F8X16, p.muted, bg, false, TjcAlign::LEFT);

    if (idx == 7 && hasUpdate) {
        tjcFillRect(x + w - 14, y + 8, 6, 6, p.ok);
    }
}
#endif

} // namespace

void uiTjcSplashRun() {
    const auto& p = uiPalette();
    tjcClear(p.bg);
    tjcFillRoundRect(24, 24, 432, 224, 12, p.surface);
    tjcDrawRoundRect(24, 24, 432, 224, 12, p.accent);
    tjcFillRect(44, 62, 392, 3, p.accent);
    tjcDrawText(240, 78, "DESKHUB", TjcFont::F16X32, p.accent, p.surface, true, TjcAlign::CENTER);
    tjcDrawText(240, 122, "Ender 3 S1 • TJC 4.3\" Masaüstü İstasyonu", TjcFont::F10X20, p.text, p.surface, true, TjcAlign::CENTER);
    tjcDrawText(240, 160, DESKHUB_VERSION, TjcFont::F8X16, p.accent2, p.surface, true, TjcAlign::CENTER);
    tjcDrawText(240, 200, "Başlatılıyor...", TjcFont::F8X16, p.muted, p.surface, true, TjcAlign::CENTER);
    tjcUpdate();
    delay(700);
}

void uiTjcSplashStatus(const char* subText) {
    const auto& p = uiPalette();
    tjcFillRect(36, 194, 408, 28, p.surface);
    tjcDrawText(240, 198, subText ? subText : "", TjcFont::F8X16, p.muted, p.surface, true, TjcAlign::CENTER);
    tjcUpdate();
}

void uiTjcDrawPortalScreen(const char* apName, const char* ipStr) {
    const auto& p = uiPalette();
    tjcClear(p.bg);
    tjcFillRoundRect(16, 16, 448, 240, 10, p.surface);
    tjcDrawRoundRect(16, 16, 448, 240, 10, p.accent);

    tjcDrawText(240, 32, "Wi-Fi Kurulumu", TjcFont::F12X24, p.accent, p.surface, true, TjcAlign::CENTER);
    tjcDrawHLine(32, 66, 416, p.border);

    char apLine[56];
    snprintf(apLine, sizeof(apLine), "1. Ag: %s", apName ? apName : "ESP32-DeskHub");
    tjcDrawText(36, 92, apLine, TjcFont::F10X20, p.accent2, p.surface, true, TjcAlign::LEFT);

    char ipLine[48];
    snprintf(ipLine, sizeof(ipLine), "2. http://%s", ipStr ? ipStr : "192.168.4.1");
    tjcDrawText(36, 134, ipLine, TjcFont::F10X20, p.ok, p.surface, true, TjcAlign::LEFT);

    tjcDrawText(36, 186, "3. Kaydet -> Yeniden Baslar", TjcFont::F8X16, p.muted, p.surface, true, TjcAlign::LEFT);
    tjcUpdate();
}

void uiTjcDrawWifiWarnScreen(const char* detailText, uint8_t secsLeft, uint8_t totalSecs, bool fullRedraw) {
    const auto& p = uiPalette();
    if (fullRedraw) {
        tjcClear(p.bg);
        tjcFillRoundRect(16, 16, 448, 240, 10, p.surface);
        tjcDrawRoundRect(16, 16, 448, 240, 10, p.accent2);

        tjcDrawText(240, 28, "Wi-Fi Bağlantısı Yok", TjcFont::F12X24, p.accent2, p.surface, true, TjcAlign::CENTER);
        tjcDrawHLine(32, 60, 416, p.border);
        tjcDrawText(240, 70, (detailText && detailText[0]) ? detailText : "Ağa bağlanılamadı", TjcFont::F8X16, p.muted, p.surface, true, TjcAlign::CENTER);
        tjcDrawText(240, 96, "Geri sayım bitince çevrimdışı menüler açılır.", TjcFont::F8X16, p.text, p.surface, true, TjcAlign::CENTER);
        tjcDrawText(240, 118, "Wi-Fi ayarları için şimdi düğmeye basın.", TjcFont::F8X16, p.text, p.surface, true, TjcAlign::CENTER);

        tjcDrawRoundRect(44, 178, 392, 14, 5, p.border);
        tjcFillRoundRect(70, 206, 340, 36, 8, p.accent);
        tjcDrawText(240, 214, "Düğmeye Bas: Wi-Fi Ayarları", TjcFont::F10X20, p.onAccent, p.accent, true, TjcAlign::CENTER);
    }

    char cntBuf[40];
    snprintf(cntBuf, sizeof(cntBuf), "Çevrimdışı açılış: %u sn", static_cast<unsigned>(secsLeft));
    tjcFillRect(44, 144, 392, 28, p.surface);
    tjcDrawText(240, 148, cntBuf, TjcFont::F10X20, p.accent2, p.surface, true, TjcAlign::CENTER);

    const uint8_t tot = (totalSecs > 0) ? totalSecs : 1;
    const int16_t fillW = static_cast<int16_t>((388L * min<uint8_t>(secsLeft, tot)) / tot);
    tjcFillRect(46, 180, 388, 10, p.bg);
    if (fillW > 0) {
        tjcFillRect(46, 180, fillW, 10, p.accent2);
    }
    tjcUpdate();
}

void uiTjcDrawOtaScreen(uint8_t pct, const char* msg) {
    const auto& p = uiPalette();
    tjcClear(p.bg);
    tjcFillRoundRect(24, 34, 432, 204, 10, p.surface);
    tjcDrawRoundRect(24, 34, 432, 204, 10, p.accent);

    tjcDrawText(240, 52, "Yazılım Güncelleniyor", TjcFont::F12X24, p.accent, p.surface, true, TjcAlign::CENTER);
    tjcDrawText(240, 92, msg ? msg : "Lütfen gücü kesmeyin...", TjcFont::F8X16, p.text, p.surface, true, TjcAlign::CENTER);

    const int16_t bx = 56;
    const int16_t by = 132;
    const int16_t bw = 368;
    const int16_t bh = 26;
    tjcFillRoundRect(bx, by, bw, bh, 6, p.bg);
    tjcDrawRoundRect(bx, by, bw, bh, 6, p.border);
    const int16_t fillW = static_cast<int16_t>((static_cast<int32_t>(bw - 4) * constrain(pct, 0, 100)) / 100);
    if (fillW > 0) {
        tjcFillRoundRect(bx + 2, by + 2, fillW, bh - 4, 4, p.ok);
    }

    char pctBuf[12];
    snprintf(pctBuf, sizeof(pctBuf), "%%%u", pct);
    tjcDrawText(240, 174, pctBuf, TjcFont::F12X24, p.accent2, p.surface, true, TjcAlign::CENTER);
    tjcUpdate();
}

void uiTjcDrawUpdatePrompt(const FirmwareUpdateInfo& upd, uint8_t focusBtn) {
    const auto& p = uiPalette();
    tjcFillRoundRect(34, 38, 412, 196, 10, p.surface);
    tjcDrawRoundRect(34, 38, 412, 196, 10, p.ok);

    tjcDrawText(240, 52, "Yeni Güncelleme Mevcut!", TjcFont::F12X24, p.ok, p.surface, true, TjcAlign::CENTER);

    char verBuf[64];
    snprintf(verBuf, sizeof(verBuf), "Mevcut: %s  ->  Yeni: %s", DESKHUB_VERSION, upd.latestVer);
    tjcDrawText(240, 94, verBuf, TjcFont::F10X20, p.text, p.surface, true, TjcAlign::CENTER);
    tjcDrawText(240, 128, "GitHub OTA ile doğrudan güncellensin mi?", TjcFont::F8X16, p.muted, p.surface, true, TjcAlign::CENTER);

    const bool skipSel = (focusBtn == 0);
    tjcFillRoundRect(68, 166, 152, 42, 7, skipSel ? p.cardTop : p.bg);
    tjcDrawRoundRect(68, 166, 152, 42, 7, skipSel ? p.accent : p.border);
    tjcDrawText(144, 177, "Atla", TjcFont::F10X20, skipSel ? p.accent : p.text, skipSel ? p.cardTop : p.bg, true, TjcAlign::CENTER);

    const bool instSel = (focusBtn != 0);
    tjcFillRoundRect(260, 166, 152, 42, 7, instSel ? p.ok : p.bg);
    tjcDrawRoundRect(260, 166, 152, 42, 7, instSel ? p.accent2 : p.border);
    tjcDrawText(336, 177, "Yükle", TjcFont::F10X20, instSel ? p.onAccent : p.text, instSel ? p.ok : p.bg, true, TjcAlign::CENTER);

    tjcUpdate();
}

void uiTjcClockEnter(const DeviceConfig& cfg, const WeatherData& wx) {
    g_clkLastH = -1;
    g_clkLastM = -1;
    g_clkLastS = -1;
    g_clkLastDay = -1;
    for (int i = 0; i < 4; ++i) g_clkPrevDigits[i] = -1;
    g_clkLastWxValid = false;
    g_clkLastTemp = -999;
    g_clkLastTheme = 255;
    g_tetrisNextIdx = 255;
    g_clkEnterMs = millis();
    g_clkPreviewDone = false;

    uint8_t theme = cfg.clockTheme;
    if (theme == 3 || theme == 4 || theme >= 7) theme = 0;

    const auto& p = uiPalette();
    tjcClear(p.bg);
    drawTopBar("DeskHub", TR_THEME_NAMES[theme], netIsFetching());
    drawBottomNav(0);

    uiTjcClockTick(cfg, wx, netIsFetching());
}

void uiTjcClockTick(const DeviceConfig& cfg, const WeatherData& wx, bool fetching) {
    const auto& p = uiPalette();
    uint8_t theme = cfg.clockTheme;
    if (theme == 3 || theme == 4 || theme >= 7) theme = 0;

    struct tm ti{};
    const bool hasTime = getLocalTime(&ti, 2);
    const int8_t hh = hasTime ? static_cast<int8_t>(ti.tm_hour) : -1;
    const int8_t mm = hasTime ? static_cast<int8_t>(ti.tm_min) : -1;
    const int8_t ss = hasTime ? static_cast<int8_t>(ti.tm_sec) : -1;
    const int8_t d[4] = {
        hasTime ? static_cast<int8_t>(ti.tm_hour / 10) : static_cast<int8_t>(0),
        hasTime ? static_cast<int8_t>(ti.tm_hour % 10) : static_cast<int8_t>(0),
        hasTime ? static_cast<int8_t>(ti.tm_min / 10) : static_cast<int8_t>(0),
        hasTime ? static_cast<int8_t>(ti.tm_min % 10) : static_cast<int8_t>(0)
    };

    const bool fullCardRedraw = (theme != g_clkLastTheme);
    if (fullCardRedraw) {
        g_clkLastTheme = theme;
        g_clkLastH = -2;
        g_clkLastM = -2;
        g_clkLastS = -2;
        g_clkLastDay = -2;
        for (int i = 0; i < 4; ++i) g_clkPrevDigits[i] = -2;
        g_tetrisNextIdx = 255;
        g_clkEnterMs = millis();
        g_clkPreviewDone = false;

        drawTopBar("DeskHub", TR_THEME_NAMES[theme], fetching);
        if (theme != 1 && theme != 5) {
            tjcFillRect(0, 29, SCREEN_W, 212, p.bg);
        }
    }

    bool runPreview = false;
    if (!fullCardRedraw && !g_clkPreviewDone && (millis() - g_clkEnterMs) >= 350) {
        g_clkPreviewDone = true;
        runPreview = true;
    }

    const int16_t roundedTemp = wx.valid ? static_cast<int16_t>(lroundf(wx.tempC)) : -999;
    const int8_t curDay = hasTime ? static_cast<int8_t>(ti.tm_mday) : -1;
    const bool footerChanged = fullCardRedraw || (curDay != g_clkLastDay) ||
                               (wx.valid != g_clkLastWxValid) || (roundedTemp != g_clkLastTemp);

    if (theme == 0) {
        // 0: YAPRAK SAAT (Flip Clock w/ fold animation)
        const uint16_t cardBg = p.cardTop;
        if (fullCardRedraw) {
            tjcFillRect(16, 36, 186, 148, cardBg);
            tjcDrawRect(16, 36, 186, 148, p.border);
            tjcFillRect(236, 36, 186, 148, cardBg);
            tjcDrawRect(236, 36, 186, 148, p.border);
            tjcFillCircle(219, 88, 5, p.accent);
            tjcFillCircle(219, 128, 5, p.accent);
            tjcFillRect(428, 36, 36, 148, p.surface);
            tjcDrawRect(428, 36, 36, 148, p.border);
            tjcDrawText(446, 46, "SN", TjcFont::F8X16, p.muted, p.surface, false, TjcAlign::CENTER);
        }
        if (hh != g_clkLastH) {
            const bool doAnim = (!fullCardRedraw && g_clkLastH >= 0);
            g_clkLastH = hh;
            if (doAnim) {
                animateFlipCardTjc(16, 36, 186, 148, hh, cardBg);
            } else {
                tjcDrawBigDigit(36, 56, 62, 106, 10, (hh >= 0) ? ('0' + hh / 10) : '-', p.text, cardBg, 0);
                tjcDrawBigDigit(116, 56, 62, 106, 10, (hh >= 0) ? ('0' + hh % 10) : '-', p.text, cardBg, 0);
                tjcDrawHLine(18, 109, 182, 0x0000);
                tjcFillRect(20, 106, 5, 7, p.border);
                tjcFillRect(193, 106, 5, 7, p.border);
            }
        }
        if (mm != g_clkLastM) {
            const bool doAnim = (!fullCardRedraw && g_clkLastM >= 0);
            g_clkLastM = mm;
            if (doAnim) {
                animateFlipCardTjc(236, 36, 186, 148, mm, cardBg);
            } else {
                tjcDrawBigDigit(256, 56, 62, 106, 10, (mm >= 0) ? ('0' + mm / 10) : '-', p.text, cardBg, 0);
                tjcDrawBigDigit(336, 56, 62, 106, 10, (mm >= 0) ? ('0' + mm % 10) : '-', p.text, cardBg, 0);
                drawFlipHinge(236, 36, 186);
            }
        } else if (runPreview && mm >= 0) {
            animateFlipCardTjc(236, 36, 186, 148, mm, cardBg);
        }
        if (ss != g_clkLastS) {
            g_clkLastS = ss;
            char secBuf[6];
            if (ss >= 0) snprintf(secBuf, sizeof(secBuf), "%02d", ss);
            else strlcpy(secBuf, "--", sizeof(secBuf));
            tjcDrawText(446, 72, secBuf, TjcFont::F10X20, p.accent, p.surface, true, TjcAlign::CENTER);
            const int16_t barMax = 68;
            const int16_t barH = (ss >= 0) ? static_cast<int16_t>((ss * barMax) / 59) : 0;
            tjcFillRect(441, 102, 10, barMax, p.bg);
            if (barH > 0) tjcFillRect(441, 102 + (barMax - barH), 10, barH, p.accent);
        }
        if (footerChanged) {
            g_clkLastDay = curDay; g_clkLastWxValid = wx.valid; g_clkLastTemp = roundedTemp;
            drawClockFooterBar(ti, hasTime, cfg, wx, p.surface, p.border, p.text, p.accent2);
        }
    } else if (theme == 1) {
        // 1: NIXIE TÜP (Photorealistic IN-18 Glass Tube PNGs + Plinth)
        const int16_t tx[4] = {18, 120, 268, 370};
        if (fullCardRedraw) {
            tjcDrawPicCrop(0, 29, SCREEN_W, 212, 14);
            for (int i = 0; i < 4; ++i) {
                g_clkPrevDigits[i] = d[i];
                tjcDrawPic(tx[i], 32, static_cast<uint16_t>(15 + (d[i] % 10)));
            }
            g_clkLastS = ss;
            drawNixieColonTjc(ss < 0 || (ss % 2) == 0);
        } else {
            for (int i = 0; i < 4; ++i) {
                if (d[i] != g_clkPrevDigits[i]) {
                    g_clkPrevDigits[i] = d[i];
                    tjcDrawPic(tx[i], 32, static_cast<uint16_t>(15 + (d[i] % 10)));
                }
            }
            if (ss != g_clkLastS) {
                g_clkLastS = ss;
                drawNixieColonTjc(ss < 0 || (ss % 2) == 0);
            }
        }
        if (footerChanged) {
            g_clkLastDay = curDay; g_clkLastWxValid = wx.valid; g_clkLastTemp = roundedTemp;
            drawClockFooterBar(ti, hasTime, cfg, wx, 0x1061, 0x4163, 0xEDE6, 0xFC85);
        }
    } else if (theme == 2) {
        // 2: DİJİTAL LED (Casio LCD in Light mode, High-contrast Cyan LED in Dark mode)
        const bool light = uiIsLightTheme();
        const uint16_t bezelBg = light ? 0xB5D4 : 0x0000;
        const uint16_t ledFg   = light ? 0x18E3 : p.cyan;
        const uint16_t ledDim  = light ? 0x9CF0 : 0x0184;
        const uint16_t borderC = light ? 0x4228 : p.cyan;
        if (fullCardRedraw) {
            tjcFillRect(16, 36, 448, 148, bezelBg);
            tjcDrawRect(16, 36, 448, 148, borderC);
            tjcDrawText(28, 44, "24H", TjcFont::F8X16, ledFg, bezelBg, false, TjcAlign::LEFT);
        }
        if (hh != g_clkLastH) {
            g_clkLastH = hh;
            tjcDrawBigDigit(32, 62, 62, 102, 10, (hh >= 0) ? ('0' + hh / 10) : '-', ledFg, bezelBg, ledDim);
            tjcDrawBigDigit(104, 62, 62, 102, 10, (hh >= 0) ? ('0' + hh % 10) : '-', ledFg, bezelBg, ledDim);
        }
        if (mm != g_clkLastM) {
            g_clkLastM = mm;
            tjcDrawBigDigit(194, 62, 62, 102, 10, (mm >= 0) ? ('0' + mm / 10) : '-', ledFg, bezelBg, ledDim);
            tjcDrawBigDigit(266, 62, 62, 102, 10, (mm >= 0) ? ('0' + mm % 10) : '-', ledFg, bezelBg, ledDim);
        }
        if (ss != g_clkLastS) {
            g_clkLastS = ss;
            const uint16_t colonCol = (ss >= 0 && (ss % 2) == 1) ? ledDim : ledFg;
            tjcFillCircle(178, 92, 5, colonCol);
            tjcFillCircle(178, 132, 5, colonCol);
            tjcDrawBigDigit(350, 96, 44, 68, 7, (ss >= 0) ? ('0' + ss / 10) : '-', ledFg, bezelBg, ledDim);
            tjcDrawBigDigit(402, 96, 44, 68, 7, (ss >= 0) ? ('0' + ss % 10) : '-', ledFg, bezelBg, ledDim);
        }
        if (footerChanged) {
            g_clkLastDay = curDay; g_clkLastWxValid = wx.valid; g_clkLastTemp = roundedTemp;
            drawClockFooterBar(ti, hasTime, cfg, wx, bezelBg, borderC, ledFg, p.accent2);
        }
    } else if (theme == 5) {
        // 5: MARIO SAAT (PNG NES Mario + SMB ? Blocks + Smooth 12-Frame Jump-Hit)
        const int16_t bx[4] = {36, 108, 212, 284};
        if (fullCardRedraw || footerChanged) {
            g_clkLastDay = curDay; g_clkLastWxValid = wx.valid; g_clkLastTemp = roundedTemp;
            drawMarioBackgroundTjc(ti, hasTime, cfg, wx);
            for (int i = 0; i < 4; ++i) g_clkPrevDigits[i] = -2;
            g_clkLastS = -2;
        }
        for (int i = 0; i < 3; ++i) {
            if (d[i] != g_clkPrevDigits[i]) {
                g_clkPrevDigits[i] = d[i];
                tjcDrawPic(bx[i], 76, static_cast<uint16_t>(1 + (d[i] % 10)));
            }
        }
        if (g_clkPrevDigits[3] < 0) {
            g_clkPrevDigits[3] = d[3];
            tjcDrawPic(bx[3], 76, static_cast<uint16_t>(1 + (d[3] % 10)));
            tjcDrawPic(297, 172, 11);
        } else if (d[3] != g_clkPrevDigits[3]) {
            const int8_t oldD = g_clkPrevDigits[3];
            g_clkPrevDigits[3] = d[3];
            animateMarioJumpHitTjc(oldD, d[3]);
        } else if (runPreview) {
            animateMarioJumpHitTjc((d[3] + 9) % 10, d[3]);
        }
        if (ss != g_clkLastS) {
            g_clkLastS = ss;
            const uint16_t cc = (ss >= 0 && (ss % 2) == 1) ? 0x2292 : 0xFFFF;
            tjcFillRect(187, 95, 8, 8, cc);
            tjcFillRect(187, 117, 8, 8, cc);
        }
    } else {
        // 6: TETRIS SAAT (Authentic Tetromino Digits + Falling Block Animation)
        if (fullCardRedraw) {
            drawTetrisFrameTjc();
            for (int i = 0; i < 4; ++i) {
                g_clkPrevDigits[i] = d[i];
                drawTetrisColumnStaticTjc(i, d[i]);
            }
        } else {
            bool anyDigitAnim = false;
            for (int i = 0; i < 4; ++i) {
                if (d[i] != g_clkPrevDigits[i]) {
                    g_clkPrevDigits[i] = d[i];
                    animateTetrisDigitDropTjc(i, d[i]);
                    anyDigitAnim = true;
                }
            }
            if (!anyDigitAnim && runPreview) {
                animateTetrisDigitDropTjc(3, d[3]);
            }
        }
        if (ss != g_clkLastS) {
            g_clkLastS = ss;
            const uint16_t cc = (ss >= 0 && (ss % 2) == 1) ? 0x2104 : p.gold;
            drawTetroCellTjc(158, 136, 14, cc);
            drawTetroCellTjc(158, 166, 14, cc);

            const uint8_t piece = (ss >= 0) ? static_cast<uint8_t>((ss / 5) % 7) : 0;
            if (piece != g_tetrisNextIdx) {
                g_tetrisNextIdx = piece;
                drawTetrisPieceTjc(366, 58, piece);
            }
            char sBuf[12];
            if (ss >= 0) snprintf(sBuf, sizeof(sBuf), "SN: %02d", ss);
            else strlcpy(sBuf, "SN: --", sizeof(sBuf));
            tjcDrawText(402, 122, sBuf, TjcFont::F10X20, p.cyan, p.surface, true, TjcAlign::CENTER);
        }
        if (footerChanged) {
            g_clkLastDay = curDay; g_clkLastWxValid = wx.valid; g_clkLastTemp = roundedTemp;
            char dBuf[20];
            if (hasTime) snprintf(dBuf, sizeof(dBuf), "%02d %s %s", ti.tm_mday, TR_MONTHS_SHORT[ti.tm_mon % 12], TR_DAYS_SHORT[ti.tm_wday % 7]);
            else strlcpy(dBuf, "TARIH --", sizeof(dBuf));
            tjcDrawText(402, 160, dBuf, TjcFont::F8X16, p.text, p.surface, true, TjcAlign::CENTER);

            char wBuf[20];
            if (wx.valid) snprintf(wBuf, sizeof(wBuf), "%d°C", roundedTemp);
            else strlcpy(wBuf, cfg.city, sizeof(wBuf));
            tjcDrawText(402, 194, wBuf, TjcFont::F10X20, p.accent2, p.surface, true, TjcAlign::CENTER);
        }
    }

    tjcUpdate();
}

void uiTjcWeatherDraw(const DeviceConfig& cfg, const WeatherData& wx, bool fetching) {
    const auto& p = uiPalette();
    tjcClear(p.bg);
    char hdr[48];
    snprintf(hdr, sizeof(hdr), "Hava • %s", cfg.city);
    drawTopBar(hdr, "24s Detay", fetching, true);

    if (!wx.valid) {
        tjcFillRoundRect(24, 52, 432, 160, 10, p.surface);
        tjcDrawRoundRect(24, 52, 432, 160, 10, p.border);
        tjcDrawText(240, 108, wx.hasError ? wx.errorMsg : "Hava durumu yükleniyor...", TjcFont::F12X24,
                    wx.hasError ? p.err : p.accent, p.surface, true, TjcAlign::CENTER);
        tjcDrawText(240, 146, "Open-Meteo verisi bekleniyor", TjcFont::F8X16, p.muted, p.surface, true, TjcAlign::CENTER);
        drawBottomNav(1);
        tjcUpdate();
        return;
    }

    // Hero card
    tjcFillRoundRect(12, 34, 456, 110, 10, p.surface);
    tjcDrawRoundRect(12, 34, 456, 110, 10, p.accent);
    tjcDrawWeatherIcon(64, 88, 30, wx.wmoCode, wx.isDay, p.surface);

    // Big temperature digits (kept left of x=246 even for -12°C)
    char tempStr[8];
    snprintf(tempStr, sizeof(tempStr), "%d", static_cast<int>(lroundf(wx.tempC)));
    int16_t tx = 108;
    for (size_t i = 0; tempStr[i]; ++i) {
        tjcDrawBigDigit(tx, 54, 32, 60, 6, tempStr[i], p.text, p.surface, 0);
        tx += 37;
    }
    tjcDrawText(tx + 2, 56, "°C", TjcFont::F12X24, p.accent2, p.surface, false, TjcAlign::LEFT);

    // Condition & metrics on right half (4 clean lines inside hero card)
    tjcDrawText(256, 42, wmoToTurkish(wx.wmoCode), TjcFont::F10X20, p.accent, p.surface, false, TjcAlign::LEFT);
    char m1[32], m2[24], m3[28];
    snprintf(m1, sizeof(m1), "Hissedilen: %.0f°C", wx.feelsLikeC);
    snprintf(m2, sizeof(m2), "Nem: %%%d", wx.humidity);
    snprintf(m3, sizeof(m3), "Rüzgar: %.0f km/s", wx.windKmh);
    tjcDrawText(256, 68, m1, TjcFont::F8X16, p.text, p.surface, false, TjcAlign::LEFT);
    tjcDrawText(256, 90, m2, TjcFont::F8X16, p.muted, p.surface, false, TjcAlign::LEFT);
    tjcDrawText(256, 112, m3, TjcFont::F8X16, p.muted, p.surface, false, TjcAlign::LEFT);

    // 4-day forecast cards
    const int16_t cw = 110;
    const int16_t gap = 5;
    for (int i = 0; i < 4; ++i) {
        const int16_t x = 12 + i * (cw + gap);
        const int16_t y = 152;
        const int16_t ch = 82;
        tjcFillRoundRect(x, y, cw, ch, 8, p.surface);
        tjcDrawRoundRect(x, y, cw, ch, 8, (i == 0) ? p.accent2 : p.border);

        tjcDrawText(x + cw / 2, y + 6, dayLabelFromIso(wx.daily[i].dateIso, i),
                    TjcFont::F8X16, p.accent, p.surface, true, TjcAlign::CENTER);
        tjcDrawWeatherIcon(x + cw / 2, y + 40, 12, wx.daily[i].wmoCode, true, p.surface);

        char rangeBuf[20];
        snprintf(rangeBuf, sizeof(rangeBuf), "%.0f° / %.0f°", wx.daily[i].tempMax, wx.daily[i].tempMin);
        tjcDrawText(x + cw / 2, y + 60, rangeBuf, TjcFont::F8X16, p.text, p.surface, true, TjcAlign::CENTER);
    }

    drawBottomNav(1);
    tjcUpdate();
}

void uiTjcWeatherDrawHourly(const DeviceConfig& cfg, const WeatherData& wx, uint8_t dayIdx, bool fetching) {
    const auto& p = uiPalette();
    tjcClear(p.bg);
    dayIdx %= 4;
    char hdr[48];
    snprintf(hdr, sizeof(hdr), "24s • %s (%s)", cfg.city, dayLabelFromIso(wx.daily[dayIdx].dateIso, dayIdx));
    drawTopBar(hdr, "Çevir:Gün", fetching, false);

    if (!wx.valid || !wx.hasHourly) {
        tjcFillRoundRect(24, 60, 432, 140, 10, p.surface);
        tjcDrawRoundRect(24, 60, 432, 140, 10, p.border);
        tjcDrawText(240, 118, "Saatlik tahmin verisi henüz yok", TjcFont::F10X20, p.muted, p.surface, true, TjcAlign::CENTER);
        drawBottomNav(1);
        tjcUpdate();
        return;
    }

    tjcFillRoundRect(12, 34, 456, 200, 10, p.surface);
    tjcDrawRoundRect(12, 34, 456, 200, 10, p.border);

    int8_t tMin = 120, tMax = -120;
    for (int h = 0; h < 24; ++h) {
        if (wx.hourlyTemp[dayIdx][h] < tMin) tMin = wx.hourlyTemp[dayIdx][h];
        if (wx.hourlyTemp[dayIdx][h] > tMax) tMax = wx.hourlyTemp[dayIdx][h];
    }
    if (tMax <= tMin) tMax = tMin + 1;

    const int16_t gx = 28;
    const int16_t gy = 64;
    const int16_t gh = 116;
    const int16_t barW = 14;
    const int16_t step = 18;

    for (int h = 0; h < 24; ++h) {
        const int8_t t = wx.hourlyTemp[dayIdx][h];
        const uint8_t pop = wx.hourlyPop[dayIdx][h];
        const int16_t x = gx + h * step;
        const int16_t bh = max<int16_t>(6, static_cast<int16_t>(((t - tMin) * (gh - 18)) / (tMax - tMin)) + 14);
        const uint16_t col = (pop >= 45) ? p.cyan : ((t >= 25) ? p.warn : p.accent);
        tjcFillRect(x, gy + gh - bh, barW, bh, col);

        if ((h % 3) == 0) {
            char hLbl[4], tLbl[6];
            snprintf(hLbl, sizeof(hLbl), "%02d", h);
            snprintf(tLbl, sizeof(tLbl), "%d°", t);
            tjcDrawText(x + barW / 2, gy + gh + 6, hLbl, TjcFont::F8X16, p.muted, p.surface, true, TjcAlign::CENTER);
            tjcDrawText(x + barW / 2, 42, tLbl, TjcFont::F8X16, p.text, p.surface, true, TjcAlign::CENTER);
        }
    }

    tjcDrawText(240, 210, "Bas / Uzun Bas: 4 Günlük Görünüme Dön", TjcFont::F8X16, p.accent2, p.surface, true, TjcAlign::CENTER);
    drawBottomNav(1);
    tjcUpdate();
}

void uiTjcMarketDraw(const DeviceConfig& cfg, const MarketData& mk, uint8_t focusRow, bool fetching) {
    const auto& p = uiPalette();
    tjcClear(p.bg);
    drawTopBar(cfg.autoCycle ? "Piyasa" : "Piyasa • TCMB & Altın", "Yenile", fetching, cfg.autoCycle);

    if (!mk.valid) {
        tjcFillRoundRect(24, 52, 432, 160, 10, p.surface);
        tjcDrawRoundRect(24, 52, 432, 160, 10, p.border);
        tjcDrawText(240, 110, mk.hasError ? mk.errorMsg : "Piyasa verisi yükleniyor...", TjcFont::F12X24,
                    mk.hasError ? p.err : p.gold, p.surface, true, TjcAlign::CENTER);
        tjcDrawText(240, 146, "TCMB XML ve Altın kuru bekleniyor", TjcFont::F8X16, p.muted, p.surface, true, TjcAlign::CENTER);
        drawBottomNav(2);
        tjcUpdate();
        return;
    }

    const uint8_t active = focusRow % 5;
    for (uint8_t i = 0; i < 5; ++i) {
        drawMarketRowByIndex(mk, i, i == active);
    }
    drawBottomNav(2);
    tjcUpdate();
}

void uiTjcMarketUpdateHighlight(const MarketData& mk, uint8_t prevRow, uint8_t newRow) {
    if (!mk.valid) return;
    prevRow %= 5;
    newRow %= 5;
    if (prevRow != newRow) {
        drawMarketRowByIndex(mk, prevRow, false);
    }
    drawMarketRowByIndex(mk, newRow, true);
    tjcUpdate();
}

void uiTjcWorldDraw(const DeviceConfig& cfg, bool fetching) {
    const auto& p = uiPalette();
    tjcClear(p.bg);
    drawTopBar("Dünya Saatleri", "4 Şehir", fetching, false);

    time_t nowUtc = time(nullptr);
    const bool timeValid = (nowUtc > 1700000000);
    struct tm localTm{};
    int localYday = -1;
    if (timeValid && getLocalTime(&localTm, 2)) {
        localYday = localTm.tm_yday;
    }

    const int16_t cw = 224;
    const int16_t ch = 96;
    for (int i = 0; i < 4; ++i) {
        const int16_t x = 12 + (i % 2) * (cw + 8);
        const int16_t y = 36 + (i / 2) * (ch + 8);

        tjcFillRoundRect(x, y, cw, ch, 9, p.surface);
        tjcDrawRoundRect(x, y, cw, ch, 9, p.border);

        const WorldCity& wc = cfg.worldCities[i];
        time_t cityTime = nowUtc + static_cast<time_t>(wc.utcOffsetMin) * 60;
        struct tm ct{};
        gmtime_r(&cityTime, &ct);

        const bool isDay = timeValid ? (ct.tm_hour >= 6 && ct.tm_hour < 19) : true;
        tjcFillCircle(x + cw - 16, y + 16, 5, isDay ? p.accent2 : p.cyan);

        tjcDrawText(x + 12, y + 8, wc.name, TjcFont::F10X20, p.accent, p.surface, true, TjcAlign::LEFT);

        char tBuf[10];
        if (timeValid) snprintf(tBuf, sizeof(tBuf), "%02d:%02d", ct.tm_hour, ct.tm_min);
        else strlcpy(tBuf, "--:--", sizeof(tBuf));
        tjcDrawText(x + 12, y + 36, tBuf, TjcFont::F16X32, p.text, p.surface, true, TjcAlign::LEFT);

        const int offH = wc.utcOffsetMin / 60;
        const int offM = abs(wc.utcOffsetMin % 60);
        const char* dayRel = "Bugün";
        if (timeValid && localYday >= 0) {
            if (ct.tm_yday > localYday || (localYday > 350 && ct.tm_yday < 5)) dayRel = "Yarın";
            else if (ct.tm_yday < localYday) dayRel = "Dün";
        }
        char meta[28];
        if (offM == 0) snprintf(meta, sizeof(meta), "%s • UTC%+d", dayRel, offH);
        else snprintf(meta, sizeof(meta), "%s • UTC%+d:%02d", dayRel, offH, offM);
        tjcDrawText(x + 12, y + ch - 22, meta, TjcFont::F8X16, p.muted, p.surface, true, TjcAlign::LEFT);
    }

    drawBottomNav(3);
    tjcUpdate();
}

void uiTjcAlarmDraw(const DeviceConfig& cfg, uint8_t selectedIdx, int8_t editIdx, uint8_t editField, bool controlActive, bool fetching) {
    const auto& p = uiPalette();
    tjcClear(p.bg);

    if (editIdx >= 0 && editIdx < 3) {
        const AlarmItem& a = cfg.alarms[editIdx];
        char hdr[36];
        snprintf(hdr, sizeof(hdr), "Alarm %d Düzenle", editIdx + 1);
        drawTopBar(hdr, "AKTİF", fetching, false, true);

        tjcFillRoundRect(18, 36, 444, 198, 10, p.surface);
        tjcDrawRoundRect(18, 36, 444, 198, 10, p.accent);

        char hStr[4], mStr[4];
        snprintf(hStr, sizeof(hStr), "%02u", a.hour);
        snprintf(mStr, sizeof(mStr), "%02u", a.minute);

        // Hour box (field 0)
        const bool fH = (editField == 0);
        tjcFillRoundRect(92, 44, 118, 76, 8, fH ? p.cardTop : p.bg);
        tjcDrawRoundRect(92, 44, 118, 76, 8, fH ? p.accent : p.border);
        tjcDrawBigDigit(110, 52, 36, 58, 6, hStr[0], p.text, fH ? p.cardTop : p.bg, 0);
        tjcDrawBigDigit(156, 52, 36, 58, 6, hStr[1], p.text, fH ? p.cardTop : p.bg, 0);

        tjcFillCircle(240, 72, 5, p.accent);
        tjcFillCircle(240, 96, 5, p.accent);

        // Minute box (field 1)
        const bool fM = (editField == 1);
        tjcFillRoundRect(270, 44, 118, 76, 8, fM ? p.cardTop : p.bg);
        tjcDrawRoundRect(270, 44, 118, 76, 8, fM ? p.accent : p.border);
        tjcDrawBigDigit(288, 52, 36, 58, 6, mStr[0], p.text, fM ? p.cardTop : p.bg, 0);
        tjcDrawBigDigit(334, 52, 36, 58, 6, mStr[1], p.text, fM ? p.cardTop : p.bg, 0);

        // Repeat mode (field 2)
        const bool fR = (editField == 2);
        tjcFillRoundRect(34, 130, 174, 36, 8, fR ? p.cardTop : p.bg);
        tjcDrawRoundRect(34, 130, 174, 36, 8, fR ? p.accent2 : p.border);
        tjcDrawText(121, 140, repeatLabel(a.repeatMode), TjcFont::F8X16, fR ? p.accent2 : p.text, fR ? p.cardTop : p.bg, true, TjcAlign::CENTER);

        // Sound source (field 3): Zil or Radyo station
        const bool fSnd = (editField == 3);
        char sndBuf[32];
        if (a.soundMode == 1 && cfg.radioStationCount > 0) {
            const char* stNm = cfg.radioStations[a.radioStationIdx % cfg.radioStationCount].name;
            snprintf(sndBuf, sizeof(sndBuf), "Radyo: %.14s", stNm);
        } else {
            strlcpy(sndBuf, "Ses: Zil", sizeof(sndBuf));
        }
        tjcFillRoundRect(218, 130, 228, 36, 8, fSnd ? p.cardTop : p.bg);
        tjcDrawRoundRect(218, 130, 228, 36, 8, fSnd ? p.radio : p.border);
        tjcDrawText(332, 140, sndBuf, TjcFont::F8X16, fSnd ? p.radio : p.text, fSnd ? p.cardTop : p.bg, true, TjcAlign::CENTER);

        // Save button (field 4)
        const bool fS = (editField == 4);
        tjcFillRoundRect(140, 176, 200, 44, 8, fS ? p.ok : p.bg);
        tjcDrawRoundRect(140, 176, 200, 44, 8, fS ? p.accent2 : p.border);
        tjcDrawText(240, 188, "Kaydet", TjcFont::F10X20, fS ? p.onAccent : p.text, fS ? p.ok : p.bg, true, TjcAlign::CENTER);

        drawBottomNav(4);
        tjcUpdate();
        return;
    }

    if (controlActive) {
        drawTopBar("Alarmlar", "AKTİF", fetching, false, true);
    } else {
        drawTopBar("Alarmlar", "", fetching, true, false);
    }

    const uint8_t selRow = selectedIdx % 3;

    for (uint8_t i = 0; i < 3; ++i) {
        const AlarmItem& a = cfg.alarms[i];
        const int16_t y = 38 + i * 60;
        const int16_t h = 54;
        const bool rowFocus = controlActive && (i == selRow);
        const uint16_t bg = rowFocus ? p.cardTop : p.surface;
        const uint16_t border = rowFocus ? p.accent : (a.enabled ? p.ok : p.border);

        tjcFillRect(14, y, 452, h, bg);
        tjcDrawRect(14, y, 452, h, border);
        if (rowFocus) {
            tjcFillRect(18, y + 6, 4, h - 12, p.accent);
        }

        char tbuf[10];
        snprintf(tbuf, sizeof(tbuf), "%02u:%02u", a.hour, a.minute);
        tjcDrawText(32, y + 6, tbuf, TjcFont::F12X24, a.enabled ? p.text : p.muted, bg, false, TjcAlign::LEFT);

        char sub[56];
        if (a.soundMode == 1 && cfg.radioStationCount > 0) {
            const char* stNm = cfg.radioStations[a.radioStationIdx % cfg.radioStationCount].name;
            snprintf(sub, sizeof(sub), "%s • %.11s • Radyo:%s", repeatLabel(a.repeatMode), a.label, stNm);
        } else {
            snprintf(sub, sizeof(sub), "%s • %s • Zil", a.label, repeatLabel(a.repeatMode));
        }
        tjcDrawText(32, y + 32, sub, TjcFont::F8X16, p.muted, bg, false, TjcAlign::LEFT);

        const int16_t px = 368;
        const int16_t py = y + 13;
        const uint16_t pillCol = a.enabled ? p.ok : p.bg;
        tjcFillRect(px, py, 82, 28, pillCol);
        tjcDrawRect(px, py, 82, 28, a.enabled ? p.ok : p.border);
        tjcDrawText(px + 41, py + 6, a.enabled ? "AÇIK" : "KAPALI", TjcFont::F8X16,
                    a.enabled ? p.onAccent : p.text, pillCol, false, TjcAlign::CENTER);
    }

    tjcDrawText(240, 222,
                controlActive ? "Bas: Aç/Kapa • 2x: Düzenle • Bas+Sol: Çık" : "Çevir: Sayfa • Tıkla: Kontrolü Aç",
                TjcFont::F8X16, controlActive ? p.accent2 : p.muted, p.bg, false, TjcAlign::CENTER);
    drawBottomNav(4);
    tjcUpdate();
}

void uiTjcAlarmRingingDraw(const AlarmItem& alarm, bool invertPhase, bool fullRedraw, const char* soundSub) {
    const auto& p = uiPalette();
    const uint16_t frameCol = invertPhase ? p.err : p.bg;
    const uint16_t border = invertPhase ? p.accent2 : p.err;

    if (fullRedraw) {
        tjcClear(p.bg);
        tjcFillRect(0, 0, SCREEN_W, 10, frameCol);
        tjcFillRect(0, 262, SCREEN_W, 10, frameCol);
        tjcFillRect(0, 10, 10, 252, frameCol);
        tjcFillRect(470, 10, 10, 252, frameCol);

        tjcFillRoundRect(24, 24, 432, 150, 12, p.surface);
        tjcDrawRoundRect(24, 24, 432, 150, 12, border);

        tjcDrawText(240, 36, "ALARM ÇALIYOR!", TjcFont::F12X24, p.accent2, p.surface, false, TjcAlign::CENTER);

        char tbuf[10];
        snprintf(tbuf, sizeof(tbuf), "%02u:%02u", alarm.hour, alarm.minute);
        tjcDrawText(240, 74, tbuf, TjcFont::F16X32, p.text, p.surface, false, TjcAlign::CENTER);
        tjcDrawText(240, 122, alarm.label, TjcFont::F10X20, p.muted, p.surface, false, TjcAlign::CENTER);
        if (soundSub && soundSub[0]) {
            tjcDrawText(240, 148, soundSub, TjcFont::F8X16, p.radio, p.surface, false, TjcAlign::CENTER);
        }

        tjcFillRoundRect(36, 192, 190, 52, 8, p.surface);
        tjcDrawRoundRect(36, 192, 190, 52, 8, p.accent);
#ifdef ESP_MUSE_PROTO
        tjcDrawText(131, 210, "AI Bas: 5 DK ERTELE", TjcFont::F8X16, p.text, p.surface, false, TjcAlign::CENTER);
#else
        tjcDrawText(131, 210, "Bas: 5 DK ERTELE", TjcFont::F8X16, p.text, p.surface, false, TjcAlign::CENTER);
#endif

        tjcFillRoundRect(254, 192, 190, 52, 8, p.err);
#ifdef ESP_MUSE_PROTO
        tjcDrawText(349, 210, "AI Uzun: DURDUR", TjcFont::F8X16, p.onAccent, p.err, false, TjcAlign::CENTER);
#else
        tjcDrawText(349, 208, "Uzun: DURDUR", TjcFont::F10X20, p.onAccent, p.err, false, TjcAlign::CENTER);
#endif
        tjcUpdate();
        return;
    }

    // Differential pulse-only update (~6 packets) so encoderPoll() remains responsive
    tjcFillRect(0, 0, SCREEN_W, 10, frameCol);
    tjcFillRect(0, 262, SCREEN_W, 10, frameCol);
    tjcFillRect(0, 10, 10, 252, frameCol);
    tjcFillRect(470, 10, 10, 252, frameCol);
    tjcDrawRoundRect(24, 24, 432, 150, 12, border);
    tjcUpdate();
}

void uiTjcNewsDraw(const NewsData& news, uint8_t itemIdx, bool controlActive, bool fetching) {
    const auto& p = uiPalette();
    tjcClear(p.bg);
    const uint8_t topicIdx = (news.topic < static_cast<uint8_t>(NewsTopic::COUNT)) ? news.topic : 0;
    char hdr[40];
    snprintf(hdr, sizeof(hdr), "Haber • %s", TR_TOPIC_NAMES[topicIdx]);
    if (controlActive) {
        drawTopBar(hdr, "AKTİF", fetching, false, true);
    } else {
        drawTopBar(hdr, "", fetching, true, false);
    }

    if (!news.valid || news.count == 0) {
        tjcFillRoundRect(24, 52, 432, 160, 10, p.surface);
        tjcDrawRoundRect(24, 52, 432, 160, 10, controlActive ? p.accent : p.border);
        tjcDrawText(240, 108, news.hasError ? news.errorMsg : "Haberler yükleniyor...", TjcFont::F12X24,
                    news.hasError ? p.err : p.accent, p.surface, true, TjcAlign::CENTER);
        tjcDrawText(240, 146, "Google Haberler TR bekleniyor", TjcFont::F8X16, p.muted, p.surface, true, TjcAlign::CENTER);
        drawBottomNav(5);
        tjcUpdate();
        return;
    }

    const uint8_t idx = itemIdx % news.count;
    const NewsItem& item = news.items[idx];

    tjcFillRoundRect(12, 36, 456, 168, 10, p.surface);
    tjcDrawRoundRect(12, 36, 456, 168, 10, controlActive ? p.accent : p.border);

    tjcDrawText(26, 46, TR_TOPIC_NAMES[topicIdx], TjcFont::F8X16, p.accent, p.surface, true, TjcAlign::LEFT);

    char countBuf[16];
    snprintf(countBuf, sizeof(countBuf), "%u / %u", idx + 1, news.count);
    tjcDrawText(454, 46, countBuf, TjcFont::F8X16, p.muted, p.surface, true, TjcAlign::RIGHT);

    tjcDrawWrappedText(26, 74, 428, 28, 3, item.title, TjcFont::F10X20, p.text, p.surface, true);

    tjcDrawHLine(26, 170, 428, p.border);
    tjcDrawText(26, 178, item.source, TjcFont::F8X16, p.accent2, p.surface, true, TjcAlign::LEFT);
    tjcDrawText(454, 178, item.timeStr, TjcFont::F8X16, p.muted, p.surface, true, TjcAlign::RIGHT);

    tjcDrawText(240, 214,
                controlActive ? "Çevir: Haber • Bas: Konu • Bas+Sol: Çık" : "Çevir: Sayfa • Tıkla: Kontrolü Aç",
                TjcFont::F8X16, controlActive ? p.accent2 : p.muted, p.bg, false, TjcAlign::CENTER);
    drawBottomNav(5);
    tjcUpdate();
}

void drawMusicVolumeBar(uint8_t volume, bool volMode) {
    const auto& p = uiPalette();
    const uint8_t vol = constrain(volume, 0, 100);
    const uint16_t border = volMode ? p.accent2 : p.border;

    tjcFillRect(12, 160, 456, 22, p.surface);
    tjcDrawRect(12, 160, 456, 22, border);

    char vLbl[18];
    snprintf(vLbl, sizeof(vLbl), volMode ? "SES: %%%u" : "Ses: %%%u", vol);
    tjcDrawText(22, 163, vLbl, TjcFont::F8X16, volMode ? p.accent2 : p.text, p.surface, false, TjcAlign::LEFT);

    const int16_t bx = 114;
    const int16_t by = 166;
    const int16_t bw = 276;
    const int16_t bh = 10;
    tjcFillRect(bx, by, bw, bh, p.bg);
    const int16_t fw = static_cast<int16_t>((static_cast<int32_t>(bw) * vol) / 100);
    if (fw > 0) {
        tjcFillRect(bx, by, fw, bh, volMode ? p.accent2 : p.radio);
    }

    tjcDrawText(460, 163, volMode ? "SES MODU" : "2x: Ses", TjcFont::F8X16,
                volMode ? p.accent2 : p.muted, p.surface, false, TjcAlign::RIGHT);
}

void drawMusicMeterBars(const RadioState& radio) {
    const auto& p = uiPalette();
    const int16_t mx = 26;
    const int16_t my = 140;
    const int16_t mw = 428;
    const int16_t mh = 11;

    tjcFillRect(mx, my, mw, mh + 2, p.surface);

    const int16_t segW = 22;
    const int16_t gap = 4;
    const int activeL = radio.isPlaying ? ((radio.vuLeft * 8 + 5) / 100) : 0;
    const int activeR = radio.isPlaying ? ((radio.vuRight * 8 + 5) / 100) : 0;

    // Center-out stereo: Left expands [7 -> 0], Right expands [8 -> 15]
    for (int i = 0; i < 8; ++i) {
        const uint16_t cL = (i < activeL) ? ((i >= 6) ? p.err : (i >= 4 ? p.accent2 : p.radio)) : p.border;
        const uint16_t cR = (i < activeR) ? ((i >= 6) ? p.err : (i >= 4 ? p.accent2 : p.radio)) : p.border;
        tjcFillRect(mx + (7 - i) * (segW + gap), my, segW, mh, cL);
        tjcFillRect(mx + (8 + i) * (segW + gap) + 12, my, segW, mh, cR);
    }
    tjcFillRect(mx + 8 * (segW + gap) + 3, my - 1, 2, mh + 2, p.muted);
}

void uiTjcMusicDrawMeter(const RadioState& radio) {
    drawMusicMeterBars(radio);
    tjcUpdate();
}

void uiTjcMusicDrawVolume(uint8_t volume, bool volMode) {
    drawMusicVolumeBar(volume, volMode);
    tjcUpdate();
}

void uiTjcDrawVolumeBanner(uint8_t volume) {
    const auto& p = uiPalette();
    const uint8_t vol = constrain(volume, 0, 100);
    tjcFillRect(114, 3, 252, 22, p.cardTop);
    tjcDrawRect(114, 3, 252, 22, p.accent2);

    char vBuf[14];
    snprintf(vBuf, sizeof(vBuf), "SES %%%u", vol);
    tjcDrawText(122, 6, vBuf, TjcFont::F8X16, p.accent2, p.cardTop, false, TjcAlign::LEFT);

    const int16_t bx = 204;
    const int16_t by = 9;
    const int16_t bw = 152;
    const int16_t bh = 10;
    tjcFillRect(bx, by, bw, bh, p.bg);
    const int16_t fw = static_cast<int16_t>((static_cast<int32_t>(bw) * vol) / 100);
    if (fw > 0) {
        tjcFillRect(bx, by, fw, bh, p.accent2);
    }
    tjcUpdate();
}

void uiTjcMusicDraw(const DeviceConfig& cfg, const RadioState& radio, uint8_t selectedStationIdx, bool volMode, bool controlActive, bool fetching) {
    const auto& p = uiPalette();
    tjcClear(p.bg);
    if (controlActive) {
        drawTopBar("İnternet Radyosu", "AKTİF", fetching || radio.connecting, false, true);
    } else {
        drawTopBar("İnternet Radyosu", "", fetching || radio.connecting, true, false);
    }

    // Station selector bar
    tjcFillRect(12, 34, 456, 30, p.surface);
    tjcDrawRect(12, 34, 456, 30, controlActive ? p.radio : p.border);

    char stBuf[64];
    const uint8_t stCount = cfg.radioStationCount;
    const char* selName = "Kanal";
    if (stCount > 0) {
        const uint8_t idx = selectedStationIdx % stCount;
        selName = cfg.radioStations[idx].name[0] ? cfg.radioStations[idx].name : "Kanal";
        const bool isCurrent = (idx == radio.stationIdx);
        snprintf(stBuf, sizeof(stBuf), "%u/%u • %s%s",
                 static_cast<unsigned>(idx + 1),
                 static_cast<unsigned>(stCount),
                 selName,
                 (isCurrent && radio.isPlaying) ? " (Çalıyor)" : "");
    } else {
        strlcpy(stBuf, "Kanal yok — Web UI üzerinden ekleyin", sizeof(stBuf));
    }
    tjcDrawText(24, 40, stBuf, TjcFont::F8X16, p.text, p.surface, false, TjcAlign::LEFT);

    // Now-Playing Card
    const uint16_t cardBorder = radio.hasError ? p.err : (radio.isPlaying ? p.radio : p.border);
    tjcFillRect(12, 70, 456, 86, p.surface);
    tjcDrawRect(12, 70, 456, 86, cardBorder);

    const char* statusTxt = radio.statusMsg[0] ? radio.statusMsg : (radio.isPlaying ? "CANLI MP3 • ICY" : "Hazır");
    tjcDrawText(24, 76, statusTxt, TjcFont::F8X16,
                radio.hasError ? p.err : (radio.connecting ? p.accent2 : p.radio),
                p.surface, false, TjcAlign::LEFT);

    const char* mainTitle = radio.streamTitle[0] ? radio.streamTitle : (radio.stationName[0] ? radio.stationName : "İnternet Radyosu");
    tjcDrawWrappedText(24, 96, 432, 20, 2, mainTitle, TjcFont::F10X20, p.text, p.surface, false);

    drawMusicMeterBars(radio);
    drawMusicVolumeBar(cfg.volume, volMode);

    // Action bar
    const bool active = radio.isPlaying || radio.connecting;
    tjcFillRect(12, 188, 150, 42, active ? p.radio : p.surface);
    tjcDrawRect(12, 188, 150, 42, active ? p.radio : (controlActive ? p.radio : p.border));
    const char* leftAct = controlActive ? (active ? "Bas: Durdur" : "Bas: Çal") : (active ? "Çalıyor" : "Durdu");
    tjcDrawText(87, 199, leftAct, TjcFont::F10X20,
                active ? p.onAccent : p.text, active ? p.radio : p.surface, false, TjcAlign::CENTER);

    tjcFillRect(172, 188, 296, 42, p.surface);
    tjcDrawRect(172, 188, 296, 42, volMode ? p.accent2 : (controlActive ? p.radio : p.border));
    const char* rightAct = !controlActive
        ? "Çevir: Sayfa | Tıkla: Kontrol"
        : (volMode ? "Çevir: Ses | Bas: Bitti" : "2x: Ses | Bas+Sol: Çık");
    tjcDrawText(320, 201, rightAct,
                TjcFont::F8X16, volMode ? p.accent2 : (controlActive ? p.text : p.muted), p.surface, false, TjcAlign::CENTER);

    drawBottomNav(6);
    tjcUpdate();
}

void uiTjcMenuDraw(const DeviceConfig& cfg, uint8_t selectedIdx, bool hasUpdate) {
    (void)cfg;
    const auto& p = uiPalette();
    tjcClear(p.bg);
    drawTopBar("Ana Menü", "Bas: Aç", netIsFetching(), true);

    selectedIdx %= TJC_MENU_TILE_COUNT;
    for (uint8_t i = 0; i < TJC_MENU_TILE_COUNT; ++i) {
        drawMenuTile(i, i == selectedIdx, hasUpdate);
    }

    drawBottomNav(7);
    tjcUpdate();
}

void uiTjcMenuUpdateFocus(const DeviceConfig& cfg, uint8_t prevIdx, uint8_t newIdx, bool hasUpdate) {
    (void)cfg;
    prevIdx %= TJC_MENU_TILE_COUNT;
    newIdx %= TJC_MENU_TILE_COUNT;
    if (prevIdx != newIdx) {
        drawMenuTile(prevIdx, false, hasUpdate);
    }
    drawMenuTile(newIdx, true, hasUpdate);
    tjcUpdate();
}

void uiTjcSettingsDraw(const DeviceConfig& cfg, const FirmwareUpdateInfo& upd, uint8_t selectedIdx, bool briEditMode) {
    const auto& p = uiPalette();
    tjcClear(p.bg);
    drawTopBar("Sistem Ayarları", DESKHUB_VERSION, netIsFetching(), false);

    char updSub[40];
    if (upd.checking) strlcpy(updSub, "Kontrol ediliyor...", sizeof(updSub));
    else if (upd.available) snprintf(updSub, sizeof(updSub), "Yeni: %s", upd.latestVer);
    else if (upd.checked) strlcpy(updSub, "Güncel", sizeof(updSub));
    else strlcpy(updSub, "Kontrol Et", sizeof(updSub));

    char ipStr[24];
    if (netIsWifiConnected()) {
        snprintf(ipStr, sizeof(ipStr), "%s", WiFi.localIP().toString().c_str());
    } else {
        strlcpy(ipStr, "Bağlı değil", sizeof(ipStr));
    }

    char briStr[16];
    if (briEditMode) snprintf(briStr, sizeof(briStr), "[ %%%u ]", static_cast<unsigned>(constrain(cfg.screenBrightness, 10, 100)));
    else snprintf(briStr, sizeof(briStr), "%%%u", static_cast<unsigned>(constrain(cfg.screenBrightness, 10, 100)));

    char hrStr[20];
    if (cfg.hourlyChimeEnabled) {
        snprintf(hrStr, sizeof(hrStr), "%02u:00-%02u:00", static_cast<unsigned>(cfg.hourlyStartHour % 24), static_cast<unsigned>(cfg.hourlyEndHour % 24));
    } else {
        strlcpy(hrStr, "Kapalı", sizeof(hrStr));
    }

    const char* labels[8] = {
        "Wi-Fi Portal",
        "Ekran Işığı",
        "Saat Başı Anons",
        "Tema",
        "Oto Döngü",
        "Gece Modu",
        "Güncelleme",
        "Geri"
    };
    const char* values[8] = {
        ipStr,
        briStr,
        hrStr,
        cfg.lightTheme ? "Açık" : "Koyu",
        cfg.autoCycle ? "Açık" : "Kapalı",
        "Aç",
        updSub,
        "Saat"
    };

    selectedIdx %= 8;
    for (uint8_t i = 0; i < 8; ++i) {
        const int16_t y = 34 + i * 25;
        const bool sel = (i == selectedIdx);
        const bool activeBri = (sel && i == 1 && briEditMode);
        const uint16_t bg = sel ? p.cardTop : p.surface;
        tjcFillRoundRect(14, y, 452, 23, 5, bg);
        tjcDrawRoundRect(14, y, 452, 23, 5, activeBri ? p.accent2 : (sel ? p.accent : p.border));
        if (sel) {
            tjcFillRect(18, y + 4, 4, 15, activeBri ? p.accent2 : p.accent);
        }
        tjcDrawText(28, y + 4, labels[i], TjcFont::F8X16, activeBri ? p.accent2 : (sel ? p.accent : p.text), bg, false, TjcAlign::LEFT);
        tjcDrawText(454, y + 4, values[i], TjcFont::F8X16, sel ? p.accent2 : p.muted, bg, false, TjcAlign::RIGHT);
    }

    drawBottomNav(7);
    tjcUpdate();
}

void uiTjcNightDraw(const DeviceConfig& cfg, const WeatherData& wx) {
    const auto& p = uiPalette();
    tjcClear(0x0000);

    struct tm ti{};
    const bool hasTime = getLocalTime(&ti, 2);

    char hhStr[4] = "--";
    char mmStr[4] = "--";
    if (hasTime) {
        snprintf(hhStr, sizeof(hhStr), "%02d", ti.tm_hour);
        snprintf(mmStr, sizeof(mmStr), "%02d", ti.tm_min);
    }

    const uint16_t nightCol = p.nightRed;
    tjcDrawBigDigit(58, 56, 72, 120, 10, hhStr[0], nightCol, 0x0000, 0);
    tjcDrawBigDigit(142, 56, 72, 120, 10, hhStr[1], nightCol, 0x0000, 0);
    tjcFillCircle(240, 96, 6, nightCol);
    tjcFillCircle(240, 138, 6, nightCol);
    tjcDrawBigDigit(266, 56, 72, 120, 10, mmStr[0], nightCol, 0x0000, 0);
    tjcDrawBigDigit(350, 56, 72, 120, 10, mmStr[1], nightCol, 0x0000, 0);

    char sub[56];
    if (wx.valid) {
        snprintf(sub, sizeof(sub), "%s • %.0f°C • Uyandırmak için dokun/çevir", cfg.city, wx.tempC);
    } else {
        snprintf(sub, sizeof(sub), "%s • Uyandırmak için çevir veya bas", cfg.city);
    }
    tjcDrawText(240, 212, sub, TjcFont::F8X16, 0x7800, 0x0000, true, TjcAlign::CENTER);
    tjcUpdate();
}

namespace {
void drawAiMeterOnly(const AiState& ai) {
    const auto& p = uiPalette();
    const int16_t bx = 294;
    const int16_t by = 43;
    const int16_t bw = 160;
    const int16_t bh = 14;
    tjcFillRect(bx, by, bw, bh, p.bg);
    tjcDrawRect(bx, by, bw, bh, p.border);

    uint16_t fillCol = p.accent;
    if (ai.status == AiStatus::RECORDING) fillCol = p.err;
    else if (ai.status == AiStatus::SPEAKING) fillCol = p.cyan;
    else if (ai.status == AiStatus::THINKING) fillCol = p.accent2;

    const int16_t fw = static_cast<int16_t>((min<uint8_t>(100, ai.level) * (bw - 4)) / 100);
    if (fw > 0) {
        tjcFillRect(bx + 2, by + 2, fw, bh - 4, fillCol);
    }
}

uint8_t wrapAiLines(const char* utf8, int16_t maxW, String outLines[], uint8_t maxOut) {
    if (!utf8 || !*utf8 || maxOut == 0) return 0;
    String src(utf8);
    src.replace("\r", "");
    src.trim();

    uint8_t count = 0;
    int pos = 0;
    const int len = src.length();
    String line;

    while (pos < len && count < maxOut) {
        if (src[pos] == '\n') {
            outLines[count++] = line;
            line = "";
            ++pos;
            continue;
        }
        while (pos < len && src[pos] == ' ') ++pos;
        if (pos >= len) break;
        if (src[pos] == '\n') continue;

        int nextBreak = len;
        for (int i = pos; i < len; ++i) {
            if (src[i] == ' ' || src[i] == '\n') {
                nextBreak = i;
                break;
            }
        }
        String word = src.substring(pos, nextBreak);
        String candidate = line.length() ? (line + " " + word) : word;
        if (tjcTextWidth(candidate.c_str(), TjcFont::F8X16) <= static_cast<uint16_t>(maxW)) {
            line = candidate;
            pos = (nextBreak < len && src[nextBreak] == ' ') ? (nextBreak + 1) : nextBreak;
        } else {
            if (line.length() > 0) {
                outLines[count++] = line;
                line = "";
            } else {
                outLines[count++] = word;
                pos = (nextBreak < len && src[nextBreak] == ' ') ? (nextBreak + 1) : nextBreak;
            }
        }
    }
    if (line.length() > 0 && count < maxOut) {
        outLines[count++] = line;
    }
    return count;
}
} // namespace

void uiTjcAiDrawMeter(const AiState& ai) {
    drawAiMeterOnly(ai);
    tjcUpdate();
}

void uiTjcAiDraw(const DeviceConfig& cfg, const AiState& ai, int16_t scrollLine) {
    const auto& p = uiPalette();
    tjcClear(p.bg);

    const char* provName = (cfg.aiProvider == 1) ? "AI Asistan • Gemini" : "AI Asistan • OpenAI";
    const char* pill = "HAZIR";
    bool pillHl = false;
    if (ai.status == AiStatus::RECORDING) { pill = "KAYIT"; pillHl = true; }
    else if (ai.status == AiStatus::THINKING) { pill = "DÜŞÜN"; pillHl = true; }
    else if (ai.status == AiStatus::SPEAKING) { pill = "KONUŞ"; pillHl = true; }
    else if (ai.status == AiStatus::ERROR) { pill = "HATA"; }

    drawTopBar(provName, pill, ai.status == AiStatus::THINKING, false, pillHl);

    // Status + live audio bar card
    const uint16_t stBorder = (ai.status == AiStatus::RECORDING || ai.status == AiStatus::ERROR)
                                ? p.err
                                : ((ai.status == AiStatus::SPEAKING || ai.status == AiStatus::THINKING) ? p.cyan : p.border);
    tjcFillRoundRect(12, 34, 456, 32, 6, p.surface);
    tjcDrawRoundRect(12, 34, 456, 32, 6, stBorder);

    char stBuf[48];
    if (ai.status == AiStatus::RECORDING) {
        snprintf(stBuf, sizeof(stBuf), "Kayıt: %.1fs (konuşun)", static_cast<float>(ai.recMs) / 1000.0f);
    } else {
        strlcpy(stBuf, ai.statusMsg[0] ? ai.statusMsg : "Basılı Tut & Konuş", sizeof(stBuf));
    }
    tjcDrawText(22, 42, stBuf, TjcFont::F8X16,
                (ai.status == AiStatus::ERROR) ? p.err : ((ai.status == AiStatus::RECORDING) ? p.err : p.text),
                p.surface, false, TjcAlign::LEFT);
    drawAiMeterOnly(ai);

    // Question strip
    tjcFillRoundRect(12, 72, 456, 28, 6, p.surface);
    tjcDrawRoundRect(12, 72, 456, 28, 6, p.border);
    char qBuf[72];
    if (ai.question[0]) {
        snprintf(qBuf, sizeof(qBuf), "Soru: %s", ai.question);
    } else {
        strlcpy(qBuf, "Soru: --", sizeof(qBuf));
    }
    tjcDrawText(22, 78, qBuf, TjcFont::F8X16, ai.question[0] ? p.accent2 : p.muted, p.surface, false, TjcAlign::LEFT);

    // Answer box
    tjcFillRoundRect(12, 106, 456, 128, 8, p.surface);
    tjcDrawRoundRect(12, 106, 456, 128, 8, p.border);

    if (ai.status == AiStatus::ERROR && ai.statusMsg[0]) {
        tjcDrawWrappedText(22, 118, 434, 21, 5, ai.statusMsg, TjcFont::F8X16, p.err, p.surface, false);
    } else if (ai.answer[0]) {
        String lines[28];
        const uint8_t totalLines = wrapAiLines(ai.answer, 434, lines, 28);
        constexpr uint8_t VISIBLE_LINES = 6;
        int16_t maxScroll = (totalLines > VISIBLE_LINES) ? static_cast<int16_t>(totalLines - VISIBLE_LINES) : 0;
        int16_t off = constrain(scrollLine, 0, maxScroll);
        for (uint8_t k = 0; k < VISIBLE_LINES && (off + k) < totalLines; ++k) {
            tjcDrawText(22, 113 + k * 19, lines[off + k].c_str(), TjcFont::F8X16, p.text, p.surface, false, TjcAlign::LEFT);
        }
        if (maxScroll > 0) {
            char pg[16];
            snprintf(pg, sizeof(pg), "%d/%d", static_cast<int>(off + 1), static_cast<int>(maxScroll + 1));
            tjcDrawText(460, 214, pg, TjcFont::F8X16, p.muted, p.surface, false, TjcAlign::RIGHT);
        }
    } else {
        const char* hint = ai.hasApiKey
            ? "Konuşmak için orta tuşa (ENT) basılı tutun, göndermek için bırakın."
            : "Önce http://deskhub.local üzerinden OpenAI veya Gemini API anahtarı kaydedin.";
        tjcDrawWrappedText(22, 122, 434, 22, 4, hint, TjcFont::F8X16, p.muted, p.surface, false);
    }

    // Bottom hint bar
    tjcFillRect(0, 242, SCREEN_W, 30, p.surface);
    tjcDrawHLine(0, 241, SCREEN_W, p.border);
    tjcDrawText(240, 248, "Basılı Tut: Konuş  •  Çevir: Kaydır  •  Bas+Sol: Çık",
                TjcFont::F8X16, p.accent, p.surface, true, TjcAlign::CENTER);
    tjcUpdate();
}

#endif // DISPLAY_TJC_480X272
