#pragma once
#include "lgfx_conf.h"

void messageBoxDraw(LGFX& tft, int centerX, const char* line1, const char* line2,
                    uint16_t line1Color, uint16_t line2Color,
                    int line1Size, int line2Size, int padding);

void showPausedScreen(LGFX& tft);

void drawSdCard(lgfx::LovyanGFX &gfx, int32_t x, int32_t y, int32_t w, uint16_t color);

void drawBatteryIcon(lgfx::LovyanGFX &gfx, int x, int y, int w, int h, int percent, uint16_t bg_color=TFT_BLACK);

void drawArrowUp(lgfx::LGFXBase &g, int x, int y, int size, uint16_t color);

void drawArrowDown(lgfx::LGFXBase &g, int x, int y, int size, uint16_t color);
