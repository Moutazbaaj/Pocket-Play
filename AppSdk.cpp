#include "AppSdk.h"
#include "Display.h"
#include <algorithm>

static_assert(AppSdk::width == Screen::width && AppSdk::height < Screen::height);

void AppSdk::fill(int x, int y, int w, int h, uint16_t color) {
  const int left = std::clamp(x, 0, width);
  const int top = std::clamp(y, 0, height);
  const int right = std::clamp<int64_t>(int64_t(x) + w, left, width);
  const int bottom = std::clamp<int64_t>(int64_t(y) + h, top, height);
  Screen::fill(left, top, right - left, bottom - top, color);
}

void AppSdk::rect(int x, int y, int w, int h, uint16_t color) {
  if (w <= 0 || h <= 0) return;
  fill(x, y, w, 1, color);
  if (h > 1) fill(x, y + h - 1, w, 1, color);
  if (h > 2) {
    fill(x, y + 1, 1, h - 2, color);
    if (w > 1) fill(x + w - 1, y + 1, 1, h - 2, color);
  }
}

void AppSdk::line(int x1, int y1, int x2, int y2, uint16_t color) {
  if (x1 < 0 || x1 >= width || x2 < 0 || x2 >= width ||
      y1 < 0 || y1 >= height || y2 < 0 || y2 >= height) return;
  const int dx = abs(x2 - x1);
  const int dy = abs(y2 - y1);
  if (!dx || !dy) {
    fill(std::min(x1, x2), std::min(y1, y2), dx + 1, dy + 1, color);
    return;
  }
  const int stepX = x1 < x2 ? 1 : -1;
  const int stepY = y1 < y2 ? 1 : -1;
  int error = dx - dy;
  for (;;) {
    fill(x1, y1, 1, 1, color);
    if (x1 == x2 && y1 == y2) break;
    const int twice = 2 * error;
    if (twice > -dy) { error -= dy; x1 += stepX; }
    if (twice < dx) { error += dx; y1 += stepY; }
  }
}

void AppSdk::text(int x, int y, const char *label, uint16_t fg, uint16_t bg, int scale) {
  if (scale >= 1 && scale <= 3 && x >= 0 && x < width && y >= 0 && y <= height - 8 * scale) {
    Screen::text(x, y, label, fg, bg, scale);
  }
}

void AppSdk::sprite(int x, int y, int w, int h, const uint16_t *pixels) {
  if (pixels && w > 0 && h > 0 && x >= 0 && x <= width - w && y >= 0 && y <= height - h) {
    Screen::drawRgb565(pixels, x, y, w, h);
  }
}
