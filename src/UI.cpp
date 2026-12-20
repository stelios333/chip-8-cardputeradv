#include "UI.h"
namespace {

constexpr int kBorder = 1;
constexpr int kBoxYOffset = 0x43;  // vertical offset applied to the box's center

struct BoxGeometry {
    int x, y, w, h;
    int line1Width, line1Height;
    int line2Width, line2Height;
};

void drawRectWithBorder(LGFX& tft, int x, int y, int w, int h) {
    tft.fillRect(x, y, w, h, TFT_BLACK);
    tft.drawRect(x, y, w, h, TFT_WHITE);
}

BoxGeometry computeBox(LGFX& tft, const char* line1, const char* line2,
                       int line1Size, int line2Size, int padding, int centerY)
{
    tft.setTextSize(line1Size);
    const int w1 = tft.textWidth(line1);
    const int h1 = tft.fontHeight();

    int w2 = 0;
    int h2 = 0;
    if (line2 && line2[0]) {
        tft.setTextSize(line2Size);
        w2 = tft.textWidth(line2);
        h2 = tft.fontHeight();
    }

    // Border + padding on every side
    const int inset = kBorder + padding;
    const int boxW  = std::max(w1, w2) + 2 * inset;
    const int boxH  = h1 + h2 + 2 * inset;

    BoxGeometry g;
    g.w = boxW;
    g.h = boxH;
    g.x = tft.width() / 2 - boxW / 2;
    g.y = (centerY + kBoxYOffset) - boxH / 2;
    g.line1Width  = w1;
    g.line1Height = h1;
    g.line2Width  = w2;
    g.line2Height = h2;
    return g;
}
}  // namespace



void messageBoxDraw(LGFX& tft, int centerY, const char* line1, const char* line2,
                    uint16_t line1Color, uint16_t line2Color,
                    int line1Size, int line2Size, int padding)
{
    const float oldSize = tft.getTextSizeX();
    const auto oldFont  = tft.getFont();
    tft.setFont(&fonts::Font0);

    const BoxGeometry g = computeBox(tft, line1, line2, line1Size, line2Size,
                                     padding, centerY);
    const int line1Y = g.y + kBorder + padding;

    tft.startWrite();
    drawRectWithBorder(tft, g.x, g.y, g.w, g.h);

    // Center each line within the box itself
    tft.setTextSize(line1Size);
    tft.setTextColor(line1Color);
    tft.drawString(line1, g.x + (g.w - g.line1Width) / 2, line1Y);

    if (line2 && line2[0]) {
        tft.setTextSize(line2Size);
        tft.setTextColor(line2Color);
        tft.drawString(line2, g.x + (g.w - g.line2Width) / 2,
                       line1Y + g.line1Height);
    }
    tft.endWrite();

    tft.setTextSize(oldSize);
    tft.setFont(oldFont);
}

void showPausedScreen(LGFX& tft) {
    
    const int center_x = tft.width()/2;
    const int center_y = tft.height()/2;
    const int box_w = 164;
    const int box_h = 90;
    const int box_x = center_x - box_w/2;
    tft.startWrite();
    drawRectWithBorder(tft, box_x, center_y-box_h/2,box_w,box_h);
    tft.unloadFont();
    tft.setTextColor(TFT_WHITE);
    tft.setFont(&FreeSansBold18pt7b);
    const char* message = "Paused";
    const int message_w = tft.textWidth(message);
    const int message_h = 24;
    tft.drawString(message, center_x - message_w/2, center_y - message_h-8);
    tft.setFont(&FreeSans9pt7b);
    tft.drawString("Press p to continue", box_x + 2, center_y+4);
    tft.drawString("Press esc to quit", box_x + 2, center_y + 20);
    tft.endWrite();
}

void drawSdCard(lgfx::LovyanGFX &gfx, int32_t x, int32_t y, int32_t w, uint16_t color)
{
  int32_t h = (w * 13) / 10;   // card is taller than wide
  int32_t c = w / 4;           // size of the clipped corner

  // Outline: top, clipped corner, right, bottom, left
  gfx.drawLine(x,         y,     x + w - c, y,     color);
  gfx.drawLine(x + w - c, y,     x + w,     y + c, color);
  gfx.drawLine(x + w,     y + c, x + w,     y + h, color);
  gfx.drawLine(x + w,     y + h, x,         y + h, color);
  gfx.drawLine(x,         y + h, x,         y,     color);

  // Three contact pins near the top
  int32_t pinTop = y + 2;
  int32_t pinBot = y + h / 3;
  int32_t gap    = w / 5;
  for (int i = 0; i < 3; i++) {
    int32_t px = x + w / 4 + i * gap;
    gfx.drawFastVLine(px, pinTop, pinBot - pinTop, color);
  }
}

void drawBatteryIcon(lgfx::LovyanGFX &gfx, int x, int y, int w, int h,
                            int percent, uint16_t bg_color)
{
  percent = constrain(percent, 0, 100);

  const int nubW   = max(2, w / 10);          // terminal nub width
  const int bodyW  = w - nubW;                // main body width
  const int border = max(1, h / 12);          // outline thickness
  const int pad    = border + 1;              // gap between outline and fill
  const int radius = max(1, h / 6);

  uint16_t fillColor;
  if      (percent > 50) fillColor = TFT_GREEN;
  else if (percent > 20) fillColor = TFT_YELLOW;
  else                   fillColor = TFT_RED;
  gfx.fillRect(x, y, w, h, bg_color);
  gfx.fillRoundRect(x, y, bodyW, h, radius, TFT_WHITE);
  gfx.fillRoundRect(x + border, y + border,
                    bodyW - 2 * border, h - 2 * border,
                    max(0, radius - border), TFT_BLACK);
  const int nubH = h / 2;
  gfx.fillRoundRect(x + bodyW, y + (h - nubH) / 2, nubW, nubH, 1, TFT_WHITE);
  const int innerX = x + pad;
  const int innerY = y + pad;
  const int innerW = bodyW - 2 * pad;
  const int innerH = h - 2 * pad;
  const int fillW  = (innerW * percent) / 100;

  if (fillW > 0) {
    gfx.fillRect(innerX, innerY, fillW, innerH, fillColor);
  }
}

#define ARROW_GEOM  int h = size / 2; int t = max(1, size / 3); int off = (size - t) / 2;\

void drawArrowUp(lgfx::LGFXBase& g, int x, int y, int size, uint16_t color) {
  ARROW_GEOM
  g.fillTriangle(x + size / 2, y, x, y + h, x + size, y + h, color);
  g.fillRect(x + off, y + h, t, size - h, color);
}

void drawArrowDown(lgfx::LGFXBase& g, int x, int y, int size, uint16_t color) {
  ARROW_GEOM
  g.fillTriangle(x + size / 2, y + size, x, y + size - h, x + size, y + size - h, color);
  g.fillRect(x + off, y, t, size - h, color);
}