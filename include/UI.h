#pragma once
#include "lgfx_conf.h"

inline uint16_t scale5(uint32_t v) { return static_cast<uint16_t>((v * 31u) / 255u); }
inline uint16_t scale6(uint32_t v) { return static_cast<uint16_t>((v * 63u) / 255u); }

static inline uint16_t rgb888ToRgb565(uint32_t rgb)
{
    const uint16_t r = scale5((rgb >> 16) & 0xff);
    const uint16_t g = scale6((rgb >> 8) & 0xff);
    const uint16_t b = scale5(rgb & 0xff);
    return static_cast<uint16_t>((r << 11) | (g << 5) | b);

}

void messageBoxDraw(LGFX& tft, int centerX, const char* line1, const char* line2,
                    uint16_t line1Color, uint16_t line2Color,
                    int line1Size, int line2Size, int padding);

void showPausedScreen(LGFX& tft);

void drawSdCard(lgfx::LovyanGFX &gfx, int32_t x, int32_t y, int32_t w, uint16_t color);

void drawBatteryIcon(lgfx::LovyanGFX &gfx, int x, int y, int w, int h, int percent, uint16_t bg_color=TFT_BLACK);
