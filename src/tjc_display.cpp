#include "tjc_display.h"

#ifdef DISPLAY_TJC_480X272

#include "config.h"
#include "ui_theme.h"
#include <Arduino.h>
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

namespace {

constexpr uint8_t TJC_END[3] = {0xFF, 0xFF, 0xFF};

uint32_t g_baudRate = 921600;
uint16_t g_frameCmds = 0;
uint32_t g_frameStartMs = 0;
bool g_dirty = false;

void sendCmd(const char* cmd) {
    if (!cmd || !*cmd) return;
    if (!g_dirty) {
        g_frameStartMs = millis();
    }
    Serial2.print(cmd);
    Serial2.write(TJC_END, 3);
    g_dirty = true;
    ++g_frameCmds;
}

void sendCmdf(const char* fmt, ...) {
    char buf[256];
    va_list args;
    va_start(args, fmt);
    const int n = vsnprintf(buf, sizeof(buf), fmt, args);
    va_end(args);
    if (n > 0) {
        sendCmd(buf);
    }
}

bool tryConnect(uint32_t baud, char* modelOut, size_t modelMax) {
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
        }
        return true;
    }
    return false;
}

uint8_t tjcFontId(TjcFont font) {
    switch (font) {
        case TjcFont::F8X16:  return 0;
        case TjcFont::F10X20: return 1;
        case TjcFont::F12X24:
        case TjcFont::F14X28: return 2;
        case TjcFont::F16X32: return 3;
        default:              return 0;
    }
}

size_t sanitizeUtf8(const char* utf8, char* out, size_t maxOut) {
    if (!utf8 || !out || maxOut == 0) return 0;
    size_t outLen = 0;
    size_t glyphs = 0;
    const uint8_t* s = reinterpret_cast<const uint8_t*>(utf8);
    while (*s && outLen + 1 < maxOut) {
        uint8_t c = *s;
        if (c < 0x80) {
            if (c == '"') c = '\'';
            else if (c == '\\') c = '/';
            else if (c < 0x20) c = ' ';
            out[outLen++] = static_cast<char>(c);
            ++glyphs;
            ++s;
            continue;
        }
        if ((c & 0xE0) == 0xC0 && s[1]) {
            if (outLen + 2 < maxOut) {
                out[outLen++] = static_cast<char>(s[0]);
                out[outLen++] = static_cast<char>(s[1]);
                ++glyphs;
            }
            s += 2;
            continue;
        }
        if ((c & 0xF0) == 0xE0 && s[1] && s[2]) {
            const uint32_t cp = (static_cast<uint32_t>(c & 0x0F) << 12) |
                                (static_cast<uint32_t>(s[1] & 0x3F) << 6) |
                                static_cast<uint32_t>(s[2] & 0x3F);
            if (cp == 0x2022 || cp == 0x20BA || cp == 0x20AC) {
                if (outLen + 3 < maxOut) {
                    out[outLen++] = static_cast<char>(s[0]);
                    out[outLen++] = static_cast<char>(s[1]);
                    out[outLen++] = static_cast<char>(s[2]);
                    ++glyphs;
                }
            } else if (cp == 0x2013 || cp == 0x2014) {
                out[outLen++] = '-';
                ++glyphs;
            } else if (cp == 0x2018 || cp == 0x2019 || cp == 0x201C || cp == 0x201D) {
                out[outLen++] = '\'';
                ++glyphs;
            } else {
                out[outLen++] = ' ';
                ++glyphs;
            }
            s += 3;
            continue;
        }
        if ((c & 0xF8) == 0xF0 && s[1] && s[2] && s[3]) {
            s += 4;
            out[outLen++] = ' ';
            ++glyphs;
            continue;
        }
        ++s;
    }
    out[outLen] = '\0';
    return glyphs;
}

void drawSun(int16_t cx, int16_t cy, int16_t r, uint16_t col) {
    const int16_t core = max<int16_t>(4, (r * 45) / 100);
    tjcFillCircle(cx, cy, core, col);
    const int16_t r1 = core + max<int16_t>(2, r / 7);
    const int16_t r2 = r - 1;
    for (int i = 0; i < 8; ++i) {
        const float a = static_cast<float>(i) * 0.785398f;
        const int16_t x0 = cx + static_cast<int16_t>(lroundf(cosf(a) * r1));
        const int16_t y0 = cy + static_cast<int16_t>(lroundf(sinf(a) * r1));
        const int16_t x1 = cx + static_cast<int16_t>(lroundf(cosf(a) * r2));
        const int16_t y1 = cy + static_cast<int16_t>(lroundf(sinf(a) * r2));
        tjcDrawLine(x0, y0, x1, y1, col);
    }
}

void drawMoon(int16_t cx, int16_t cy, int16_t r, uint16_t col, uint16_t bg) {
    const int16_t mr = max<int16_t>(5, (r * 65) / 100);
    tjcFillCircle(cx, cy, mr, col);
    tjcFillCircle(cx + mr / 2, cy - mr / 3, (mr * 80) / 100, bg);
}

void drawCloud(int16_t cx, int16_t cy, int16_t r, uint16_t col) {
    const int16_t rL = max<int16_t>(4, (r * 36) / 100);
    const int16_t rM = max<int16_t>(5, (r * 46) / 100);
    const int16_t rR = max<int16_t>(4, (r * 34) / 100);
    tjcFillCircle(cx - r / 3, cy + r / 8, rL, col);
    tjcFillCircle(cx, cy - r / 10, rM, col);
    tjcFillCircle(cx + r / 3, cy + r / 8, rR, col);
    tjcFillRect(cx - r / 3, cy + r / 8, (r * 2) / 3, rL + 1, col);
}

} // namespace

bool tjcInit(uint8_t cfgRotation) {
    (void)cfgRotation;
    Serial2.setTxBufferSize(2048);
    Serial2.begin(921600, SERIAL_8N1, TJC_UART_RX_PIN, TJC_UART_TX_PIN);
    delay(500);

    const uint32_t probeBauds[] = {921600, 256000, 115200, 9600, 57600, 38400};
    char model[48]{};
    uint32_t foundBaud = 0;
    for (uint32_t b : probeBauds) {
        if (tryConnect(b, model, sizeof(model))) {
            foundBaud = b;
            break;
        }
    }

    bool ok = (foundBaud != 0);
    if (ok) {
        g_baudRate = foundBaud;
        if (foundBaud != 921600) {
            Serial2.print("baud=921600");
            Serial2.write(TJC_END, 3);
            Serial2.flush();
            delay(80);
            if (tryConnect(921600, model, sizeof(model))) {
                g_baudRate = 921600;
            } else {
                Serial2.updateBaudRate(foundBaud);
                delay(30);
                Serial2.print("baud=256000");
                Serial2.write(TJC_END, 3);
                Serial2.flush();
                delay(80);
                if (tryConnect(256000, model, sizeof(model))) {
                    g_baudRate = 256000;
                } else if (foundBaud != 115200) {
                    Serial2.updateBaudRate(foundBaud);
                    delay(30);
                    Serial2.print("baud=115200");
                    Serial2.write(TJC_END, 3);
                    Serial2.flush();
                    delay(80);
                    if (tryConnect(115200, model, sizeof(model))) {
                        g_baudRate = 115200;
                    } else {
                        g_baudRate = foundBaud;
                    }
                } else {
                    g_baudRate = foundBaud;
                }
            }
        }
        Serial2.updateBaudRate(g_baudRate);
        delay(20);
    }

    sendCmd("bkcmd=0");
    sendCmd("page 0");
    Serial2.flush();
    delay(150);
    sendCmd("dim=100");
    sendCmd("cls 0");
    Serial2.flush();
    delay(30);
    g_dirty = false;
    g_frameCmds = 0;

    Serial.printf("[TJC] init handshake=%s baud=%lu model='%s'\n",
                  ok ? "OK" : "FAIL",
                  static_cast<unsigned long>(g_baudRate),
                  model);
    return ok;
}

void tjcSetRotation(uint8_t cfgRotation) {
    (void)cfgRotation;
}

void tjcSetBrightness(uint8_t bri) {
    const uint8_t pct = static_cast<uint8_t>(min<uint16_t>(100U, (static_cast<uint16_t>(bri) * 100U + 127U) / 255U));
    sendCmdf("dim=%u", static_cast<unsigned>(pct));
}

void tjcUpdate() {
    if (!g_dirty) return;
    Serial2.flush();
    if (g_frameCmds >= 8) {
        Serial.printf("[TJC] frame cmds=%u ms=%lu\n",
                      g_frameCmds,
                      static_cast<unsigned long>(millis() - g_frameStartMs));
    }
    g_dirty = false;
    g_frameCmds = 0;
}

void tjcClear(uint16_t color) {
    sendCmdf("cls %u", static_cast<unsigned>(color));
}

void tjcFillRect(int16_t x, int16_t y, int16_t w, int16_t h, uint16_t color) {
    if (w <= 0 || h <= 0) return;
    int16_t x0 = x;
    int16_t y0 = y;
    int16_t x1 = x + w - 1;
    int16_t y1 = y + h - 1;
    if (x1 < 0 || y1 < 0 || x0 >= SCREEN_W || y0 >= SCREEN_H) return;
    x0 = constrain(x0, 0, SCREEN_W - 1);
    y0 = constrain(y0, 0, SCREEN_H - 1);
    x1 = constrain(x1, 0, SCREEN_W - 1);
    y1 = constrain(y1, 0, SCREEN_H - 1);
    sendCmdf("fill %d,%d,%d,%d,%u", x0, y0, x1 - x0 + 1, y1 - y0 + 1, static_cast<unsigned>(color));
}

void tjcDrawRect(int16_t x, int16_t y, int16_t w, int16_t h, uint16_t color) {
    if (w <= 0 || h <= 0) return;
    if (w == 1 || h == 1) {
        tjcFillRect(x, y, w, h, color);
        return;
    }
    const int16_t x0 = constrain(x, 0, SCREEN_W - 1);
    const int16_t y0 = constrain(y, 0, SCREEN_H - 1);
    const int16_t x1 = constrain(x + w - 1, 0, SCREEN_W - 1);
    const int16_t y1 = constrain(y + h - 1, 0, SCREEN_H - 1);
    if (x1 <= x0 || y1 <= y0) return;
    sendCmdf("draw %d,%d,%d,%d,%u", x0, y0, x1, y1, static_cast<unsigned>(color));
}

void tjcDrawLine(int16_t x0, int16_t y0, int16_t x1, int16_t y1, uint16_t color) {
    x0 = constrain(x0, 0, SCREEN_W - 1);
    y0 = constrain(y0, 0, SCREEN_H - 1);
    x1 = constrain(x1, 0, SCREEN_W - 1);
    y1 = constrain(y1, 0, SCREEN_H - 1);
    sendCmdf("line %d,%d,%d,%d,%u", x0, y0, x1, y1, static_cast<unsigned>(color));
}

void tjcDrawThickLine(int16_t x0, int16_t y0, int16_t x1, int16_t y1, uint16_t color) {
    tjcDrawLine(x0, y0, x1, y1, color);
    if (abs(y1 - y0) >= abs(x1 - x0)) {
        tjcDrawLine(x0 + 1, y0, x1 + 1, y1, color);
    } else {
        tjcDrawLine(x0, y0 + 1, x1, y1 + 1, color);
    }
}

void tjcDrawHLine(int16_t x, int16_t y, int16_t w, uint16_t color) {
    tjcFillRect(x, y, w, 1, color);
}

void tjcDrawVLine(int16_t x, int16_t y, int16_t h, uint16_t color) {
    tjcFillRect(x, y, 1, h, color);
}

void tjcFillRoundRect(int16_t x, int16_t y, int16_t w, int16_t h, int16_t r, uint16_t color) {
    (void)r;
    tjcFillRect(x, y, w, h, color);
}

void tjcDrawRoundRect(int16_t x, int16_t y, int16_t w, int16_t h, int16_t r, uint16_t color) {
    (void)r;
    tjcDrawRect(x, y, w, h, color);
}

void tjcFillCircle(int16_t cx, int16_t cy, int16_t r, uint16_t color) {
    if (r <= 0) {
        tjcFillRect(cx, cy, 1, 1, color);
        return;
    }
    sendCmdf("cirs %d,%d,%d,%u", cx, cy, r, static_cast<unsigned>(color));
}

void tjcDrawCircle(int16_t cx, int16_t cy, int16_t r, uint16_t color) {
    if (r <= 0) return;
    sendCmdf("cir %d,%d,%d,%u", cx, cy, r, static_cast<unsigned>(color));
}

void tjcDrawPic(int16_t x, int16_t y, uint16_t picId) {
    sendCmdf("pic %d,%d,%u", x, y, static_cast<unsigned>(picId));
}

void tjcDrawPicCrop(int16_t x, int16_t y, int16_t w, int16_t h, uint16_t picId) {
    if (w <= 0 || h <= 0) return;
    int16_t x0 = x;
    int16_t y0 = y;
    int16_t x1 = x + w - 1;
    int16_t y1 = y + h - 1;
    if (x1 < 0 || y1 < 0 || x0 >= SCREEN_W || y0 >= SCREEN_H) return;
    x0 = constrain(x0, 0, SCREEN_W - 1);
    y0 = constrain(y0, 0, SCREEN_H - 1);
    x1 = constrain(x1, 0, SCREEN_W - 1);
    y1 = constrain(y1, 0, SCREEN_H - 1);
    sendCmdf("picq %d,%d,%d,%d,%u", x0, y0, x1 - x0 + 1, y1 - y0 + 1, static_cast<unsigned>(picId));
}

uint8_t tjcFontWidth(TjcFont font) {
    switch (font) {
        case TjcFont::F8X16:  return 8;
        case TjcFont::F10X20: return 10;
        case TjcFont::F12X24: return 13;
        case TjcFont::F14X28: return 15;
        case TjcFont::F16X32: return 18;
        default:              return 8;
    }
}

uint8_t tjcFontHeight(TjcFont font) {
    switch (font) {
        case TjcFont::F8X16:  return 16;
        case TjcFont::F10X20: return 20;
        case TjcFont::F12X24: return 24;
        case TjcFont::F14X28: return 28;
        case TjcFont::F16X32: return 32;
        default:              return 16;
    }
}

uint16_t tjcTextWidth(const char* utf8, TjcFont font) {
    if (!utf8 || !*utf8) return 0;
    size_t chars = 0;
    const uint8_t* s = reinterpret_cast<const uint8_t*>(utf8);
    while (*s) {
        if ((*s & 0xC0) != 0x80) {
            ++chars;
        }
        ++s;
    }
    return static_cast<uint16_t>(chars * tjcFontWidth(font));
}

void tjcDrawText(int16_t x, int16_t y, const char* utf8, TjcFont font,
                 uint16_t fg, uint16_t bg, bool drawBg, TjcAlign align) {
    if (!utf8 || !*utf8) return;
    char text[224];
    const size_t n = sanitizeUtf8(utf8, text, sizeof(text));
    if (n == 0) return;

    const uint8_t fw = tjcFontWidth(font);
    const uint8_t fh = tjcFontHeight(font);
    const int16_t textW = static_cast<int16_t>(n * fw) + 8;

    int16_t bx = x;
    int16_t bw = textW;
    uint8_t xcen = 0;

    if (align == TjcAlign::CENTER) {
        xcen = 1;
        if (drawBg) {
            bx = max<int16_t>(0, x - textW / 2);
            bw = min<int16_t>(textW, SCREEN_W - bx);
        } else {
            const int16_t half = min<int16_t>(x, SCREEN_W - x);
            bx = x - half;
            bw = max<int16_t>(1, half * 2);
        }
    } else if (align == TjcAlign::RIGHT) {
        xcen = 2;
        if (drawBg) {
            bx = max<int16_t>(0, x - textW);
            bw = max<int16_t>(1, x - bx);
        } else {
            bx = 0;
            bw = max<int16_t>(1, x);
        }
    } else {
        xcen = 0;
        bx = max<int16_t>(0, x);
        bw = drawBg ? min<int16_t>(textW, SCREEN_W - bx) : (SCREEN_W - bx);
    }

    if (bx >= SCREEN_W || y >= SCREEN_H || y + fh <= 0 || bw <= 0) return;
    const int16_t by = max<int16_t>(0, y);
    const int16_t bh = min<int16_t>(fh, SCREEN_H - by);

    sendCmdf("xstr %d,%d,%d,%d,%u,%u,%u,%u,1,%u,\"%s\"",
             bx, by, bw, bh,
             static_cast<unsigned>(tjcFontId(font)),
             static_cast<unsigned>(fg),
             static_cast<unsigned>(bg),
             static_cast<unsigned>(xcen),
             drawBg ? 1U : 3U,
             text);
}

uint8_t tjcDrawWrappedText(int16_t x, int16_t y, int16_t maxW, int16_t lineH,
                           uint8_t maxLines, const char* utf8, TjcFont font,
                           uint16_t fg, uint16_t bg, bool drawBg) {
    if (!utf8 || !*utf8 || maxLines == 0) return 0;

    String src(utf8);
    src.trim();

    uint8_t lines = 0;
    int pos = 0;
    const int len = src.length();
    String line;

    while (pos < len && lines < maxLines) {
        while (pos < len && src[pos] == ' ') ++pos;
        if (pos >= len) break;

        int nextSpace = src.indexOf(' ', pos);
        if (nextSpace < 0) nextSpace = len;
        String word = src.substring(pos, nextSpace);

        String candidate = line.length() ? (line + " " + word) : word;
        if (tjcTextWidth(candidate.c_str(), font) <= static_cast<uint16_t>(maxW)) {
            line = candidate;
            pos = nextSpace + 1;
        } else {
            if (line.length() > 0) {
                tjcDrawText(x, y + lines * lineH, line.c_str(), font, fg, bg, drawBg, TjcAlign::LEFT);
                ++lines;
                line = "";
            } else {
                tjcDrawText(x, y + lines * lineH, word.c_str(), font, fg, bg, drawBg, TjcAlign::LEFT);
                ++lines;
                pos = nextSpace + 1;
            }
        }
    }

    if (line.length() > 0 && lines < maxLines) {
        tjcDrawText(x, y + lines * lineH, line.c_str(), font, fg, bg, drawBg, TjcAlign::LEFT);
        ++lines;
    }
    return lines;
}

void tjcDrawBigDigit(int16_t x, int16_t y, int16_t w, int16_t h, int16_t thick,
                     char ch, uint16_t fg, uint16_t bg, uint16_t dimSeg) {
    static constexpr uint8_t SEG_MAP[12] = {
        0b0111111, // 0
        0b0000110, // 1
        0b1011011, // 2
        0b1001111, // 3
        0b1100110, // 4
        0b1101101, // 5
        0b1111101, // 6
        0b0000111, // 7
        0b1111111, // 8
        0b1101111, // 9
        0b1000000, // -
        0b0000000  // space
    };

    tjcFillRect(x, y, w, h, bg);

    if (ch == ':') {
        const int16_t dot = max<int16_t>(4, thick);
        tjcFillRect(x + (w - dot) / 2, y + h / 3 - dot / 2, dot, dot, fg);
        tjcFillRect(x + (w - dot) / 2, y + (h * 2) / 3 - dot / 2, dot, dot, fg);
        return;
    }
    if (ch == '.') {
        const int16_t dot = max<int16_t>(4, thick);
        tjcFillRect(x + (w - dot) / 2, y + h - dot, dot, dot, fg);
        return;
    }

    uint8_t mask = 0;
    if (ch >= '0' && ch <= '9') {
        mask = SEG_MAP[ch - '0'];
    } else if (ch == '-') {
        mask = SEG_MAP[10];
    } else {
        return;
    }

    const int16_t t = max<int16_t>(3, thick);
    const int16_t g = 1;
    const int16_t halfH = h / 2;
    const int16_t segW = w - 2 * (t + g);
    const int16_t segHTop = halfH - t - t / 2 - g;
    const int16_t segHBot = h - halfH - t - t / 2 - g;

    auto segColor = [&](uint8_t bit) -> uint16_t {
        if (mask & (1U << bit)) return fg;
        return dimSeg ? dimSeg : bg;
    };

    auto drawSeg = [&](uint8_t bit, int16_t sx, int16_t sy, int16_t sw, int16_t sh) {
        const uint16_t c = segColor(bit);
        if (c != bg) {
            tjcFillRect(sx, sy, sw, sh, c);
        }
    };

    drawSeg(0, x + t + g, y, segW, t);                                   // A
    drawSeg(1, x + w - t, y + t + g, t, segHTop);                        // B
    drawSeg(2, x + w - t, y + halfH + t / 2 + g, t, segHBot);            // C
    drawSeg(3, x + t + g, y + h - t, segW, t);                           // D
    drawSeg(4, x, y + halfH + t / 2 + g, t, segHBot);                    // E
    drawSeg(5, x, y + t + g, t, segHTop);                                // F
    drawSeg(6, x + t + g, y + halfH - t / 2, segW, t);                   // G
}

void tjcDrawWeatherIcon(int16_t cx, int16_t cy, int16_t r, int wmoCode, bool isDay, uint16_t bg) {
    if (r >= 20 && !uiIsLightTheme()) {
        uint16_t picId = 36;
        if (wmoCode == 0) {
            picId = isDay ? 32 : 33;
        } else if (wmoCode >= 1 && wmoCode <= 2) {
            picId = isDay ? 34 : 35;
        } else if (wmoCode == 45 || wmoCode == 48) {
            picId = 37;
        } else if ((wmoCode >= 51 && wmoCode <= 67) || (wmoCode >= 80 && wmoCode <= 82)) {
            picId = 38;
        } else if ((wmoCode >= 71 && wmoCode <= 77) || wmoCode == 85 || wmoCode == 86 || wmoCode >= 95) {
            picId = 39;
        }
        tjcDrawPic(cx - 24, cy - 24, picId);
        return;
    }

    const uint16_t SUN_COL   = 0xFD60;
    const uint16_t MOON_COL  = 0xFEA8;
    const uint16_t CLOUD_COL = 0xDEFB;
    const uint16_t RAIN_COL  = 0x3DDF;
    const uint16_t SNOW_COL  = 0xFFFF;
    const uint16_t BOLT_COL  = 0xFFE0;

    if (wmoCode == 0) {
        if (isDay) drawSun(cx, cy, r, SUN_COL);
        else drawMoon(cx, cy, r, MOON_COL, bg);
        return;
    }

    if (wmoCode >= 1 && wmoCode <= 2) {
        if (isDay) drawSun(cx - r / 4, cy - r / 4, (r * 7) / 10, SUN_COL);
        else drawMoon(cx - r / 4, cy - r / 4, (r * 7) / 10, MOON_COL, bg);
        drawCloud(cx + r / 10, cy + r / 6, (r * 85) / 100, CLOUD_COL);
        return;
    }

    drawCloud(cx, cy - r / 8, r, CLOUD_COL);

    if (wmoCode == 45 || wmoCode == 48) {
        tjcFillRect(cx - r / 2, cy + r / 2, r, 2, 0x9CF3);
        tjcFillRect(cx - r / 3, cy + r / 2 + 5, (r * 2) / 3, 2, 0x9CF3);
    } else if ((wmoCode >= 51 && wmoCode <= 67) || (wmoCode >= 80 && wmoCode <= 82)) {
        for (int i = -1; i <= 1; ++i) {
            const int16_t rx = cx + i * max<int16_t>(4, r / 3);
            tjcDrawLine(rx, cy + r / 3, rx - 3, cy + r - 1, RAIN_COL);
        }
    } else if ((wmoCode >= 71 && wmoCode <= 77) || wmoCode == 85 || wmoCode == 86) {
        for (int i = -1; i <= 1; ++i) {
            const int16_t sx = cx + i * max<int16_t>(4, r / 3);
            tjcFillRect(sx - 1, cy + r / 2, 3, 3, SNOW_COL);
        }
    } else if (wmoCode >= 95) {
        tjcDrawLine(cx + 1, cy + r / 4, cx - 4, cy + (r * 2) / 3, BOLT_COL);
        tjcDrawLine(cx - 4, cy + (r * 2) / 3, cx + 3, cy + (r * 2) / 3, BOLT_COL);
        tjcDrawLine(cx + 3, cy + (r * 2) / 3, cx - 2, cy + r, BOLT_COL);
    }
}

#endif // DISPLAY_TJC_480X272
