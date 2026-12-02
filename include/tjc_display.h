#pragma once
#include <stdint.h>

enum class TjcFont : uint8_t {
    F8X16  = 0x01,
    F10X20 = 0x02,
    F12X24 = 0x03,
    F14X28 = 0x04,
    F16X32 = 0x05
};

enum class TjcAlign : uint8_t {
    LEFT = 0,
    CENTER,
    RIGHT
};

bool tjcInit(uint8_t cfgRotation);
void tjcSetRotation(uint8_t cfgRotation);
void tjcSetBrightness(uint8_t bri);
void tjcUpdate();

void tjcClear(uint16_t color);
void tjcFillRect(int16_t x, int16_t y, int16_t w, int16_t h, uint16_t color);
void tjcDrawRect(int16_t x, int16_t y, int16_t w, int16_t h, uint16_t color);
void tjcDrawLine(int16_t x0, int16_t y0, int16_t x1, int16_t y1, uint16_t color);
void tjcDrawThickLine(int16_t x0, int16_t y0, int16_t x1, int16_t y1, uint16_t color);
void tjcDrawHLine(int16_t x, int16_t y, int16_t w, uint16_t color);
void tjcDrawVLine(int16_t x, int16_t y, int16_t h, uint16_t color);
void tjcFillRoundRect(int16_t x, int16_t y, int16_t w, int16_t h, int16_t r, uint16_t color);
void tjcDrawRoundRect(int16_t x, int16_t y, int16_t w, int16_t h, int16_t r, uint16_t color);
void tjcFillCircle(int16_t cx, int16_t cy, int16_t r, uint16_t color);
void tjcDrawCircle(int16_t cx, int16_t cy, int16_t r, uint16_t color);

uint8_t tjcFontWidth(TjcFont font);
uint8_t tjcFontHeight(TjcFont font);
uint16_t tjcTextWidth(const char* utf8, TjcFont font);

void tjcDrawText(int16_t x, int16_t y, const char* utf8, TjcFont font,
                 uint16_t fg, uint16_t bg, bool drawBg = true,
                 TjcAlign align = TjcAlign::LEFT);

uint8_t tjcDrawWrappedText(int16_t x, int16_t y, int16_t maxW, int16_t lineH,
                           uint8_t maxLines, const char* utf8, TjcFont font,
                           uint16_t fg, uint16_t bg, bool drawBg = true);

void tjcDrawBigDigit(int16_t x, int16_t y, int16_t w, int16_t h, int16_t thick,
                     char ch, uint16_t fg, uint16_t bg, uint16_t dimSeg = 0);

void tjcDrawWeatherIcon(int16_t cx, int16_t cy, int16_t r, int wmoCode, bool isDay, uint16_t bg);
void tjcDrawPic(int16_t x, int16_t y, uint16_t picId);
void tjcDrawPicCrop(int16_t x, int16_t y, int16_t w, int16_t h, uint16_t picId);
