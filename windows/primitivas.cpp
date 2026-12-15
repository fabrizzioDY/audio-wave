#define _USE_MATH_DEFINES
#include "primitivas.h"
#include "libs/graphics.h"

#include <algorithm>
#include <cmath>

namespace {
unsigned int *canvasPixels = nullptr;
int canvasWidth = 0;
int canvasHeight = 0;
int canvasAlpha = 255;

inline void decodeColor(int color, unsigned int &sr, unsigned int &sg,
                        unsigned int &sb) {
  int cr = IS_RGB_COLOR(color) ? (color & 0xFFFFFF) : converttorgb(color);
  sr = (unsigned int)(cr & 0xFF);
  sg = (unsigned int)((cr >> 8) & 0xFF);
  sb = (unsigned int)((cr >> 16) & 0xFF);
}

inline void plotDecoded(int x, int y, int rawColor, unsigned int sr,
                        unsigned int sg, unsigned int sb) {
  if (!canvasPixels) {
    putpixel(x, y, rawColor);
    return;
  }
  if ((unsigned)x >= (unsigned)canvasWidth ||
      (unsigned)y >= (unsigned)canvasHeight || canvasAlpha <= 0)
    return;
  unsigned int &dst = canvasPixels[y * canvasWidth + x];
  if (canvasAlpha >= 255) {
    dst = (sr << 16) | (sg << 8) | sb;
    return;
  }
  unsigned int a = (unsigned int)canvasAlpha;
  unsigned int inv = 256u - a;
  unsigned int dr = (dst >> 16) & 0xFFu;
  unsigned int dg = (dst >> 8) & 0xFFu;
  unsigned int db = dst & 0xFFu;
  unsigned int rr = (sr * a + dr * inv + 128u) >> 8;
  unsigned int rg = (sg * a + dg * inv + 128u) >> 8;
  unsigned int rb = (sb * a + db * inv + 128u) >> 8;
  dst = (rr << 16) | (rg << 8) | rb;
}

inline void fillSpanDecoded(int y, int x1, int x2, int rawColor,
                            unsigned int sr, unsigned int sg, unsigned int sb) {
  if (!canvasPixels) {
    bresenham({x1, y}, {x2, y}, rawColor);
    return;
  }
  if ((unsigned)y >= (unsigned)canvasHeight || canvasAlpha <= 0)
    return;
  if (x1 > x2)
    std::swap(x1, x2);
  if (x2 < 0 || x1 >= canvasWidth)
    return;
  if (x1 < 0)
    x1 = 0;
  if (x2 >= canvasWidth)
    x2 = canvasWidth - 1;
  unsigned int *row = canvasPixels + y * canvasWidth;
  if (canvasAlpha >= 255) {
    unsigned int packed = (sr << 16) | (sg << 8) | sb;
    for (int x = x1; x <= x2; ++x)
      row[x] = packed;
    return;
  }
  unsigned int a = (unsigned int)canvasAlpha;
  unsigned int inv = 256u - a;
  unsigned int sra = sr * a + 128u;
  unsigned int sga = sg * a + 128u;
  unsigned int sba = sb * a + 128u;
  for (int x = x1; x <= x2; ++x) {
    unsigned int dst = row[x];
    unsigned int rr = (sra + ((dst >> 16) & 0xFFu) * inv) >> 8;
    unsigned int rg = (sga + ((dst >> 8) & 0xFFu) * inv) >> 8;
    unsigned int rb = (sba + (dst & 0xFFu) * inv) >> 8;
    row[x] = (rr << 16) | (rg << 8) | rb;
  }
}

inline void plotEllipse4(int cx, int cy, int x, int y, int rawColor,
                         unsigned int sr, unsigned int sg, unsigned int sb) {
  plotDecoded(cx + x, cy + y, rawColor, sr, sg, sb);
  plotDecoded(cx - x, cy + y, rawColor, sr, sg, sb);
  plotDecoded(cx + x, cy - y, rawColor, sr, sg, sb);
  plotDecoded(cx - x, cy - y, rawColor, sr, sg, sb);
}
}

void bindCanvas(unsigned int *pixels, int width, int height) {
  canvasPixels = pixels;
  canvasWidth = width;
  canvasHeight = height;
}

void setCanvasAlpha(int alpha) {
  canvasAlpha = std::max(0, std::min(alpha, 255));
}

Matrix3 translation(double x, double y) {
  return {{{1, 0, x}, {0, 1, y}, {0, 0, 1}}};
}

Matrix3 scaling(double x, double y) {
  return {{{x, 0, 0}, {0, y, 0}, {0, 0, 1}}};
}

Matrix3 rotation(double degrees) {
  double rad = degrees * M_PI / 180.0;
  double c = std::cos(rad), s = std::sin(rad);
  return {{{c, -s, 0}, {s, c, 0}, {0, 0, 1}}};
}

Matrix3 reflectionX() {
  return {{{1, 0, 0}, {0, -1, 0}, {0, 0, 1}}};
}

Matrix3 multiply(const Matrix3 &a, const Matrix3 &b) {
  Matrix3 result = {};
  for (int i = 0; i < 3; ++i)
    for (int j = 0; j < 3; ++j)
      for (int k = 0; k < 3; ++k)
        result.values[i][j] += a.values[i][k] * b.values[k][j];
  return result;
}

Matrix3 pivotRotation(double xp, double yp, double degrees) {
  return multiply(translation(xp, yp),
                  multiply(rotation(degrees), translation(-xp, -yp)));
}

Matrix3 fixedPointScaling(double xf, double yf, double sx, double sy) {
  return multiply(translation(xf, yf),
                  multiply(scaling(sx, sy), translation(-xf, -yf)));
}

Point transform(const Matrix3 &matrix, double x, double y) {
  const auto &m = matrix.values;
  return {(int)round(m[0][0] * x + m[0][1] * y + m[0][2]),
          (int)round(m[1][0] * x + m[1][1] * y + m[1][2])};
}

void dda(Point start, Point end, int color) {
  unsigned int sr = 0, sg = 0, sb = 0;
  if (canvasPixels)
    decodeColor(color, sr, sg, sb);
  int dx = end.x - start.x, dy = end.y - start.y;
  int steps = std::max(std::abs(dx), std::abs(dy));
  plotDecoded(start.x, start.y, color, sr, sg, sb);
  if (!steps)
    return;

  double x = start.x, y = start.y;
  double stepX = double(dx) / steps, stepY = double(dy) / steps;
  for (int i = 0; i < steps; ++i) {
    x += stepX;
    y += stepY;
    plotDecoded((int)round(x), (int)round(y), color, sr, sg, sb);
  }
}

void bresenham(Point start, Point end, int color) {
  unsigned int sr = 0, sg = 0, sb = 0;
  if (canvasPixels)
    decodeColor(color, sr, sg, sb);
  int dx = std::abs(end.x - start.x), dy = std::abs(end.y - start.y);
  int sx = start.x < end.x ? 1 : -1;
  int sy = start.y < end.y ? 1 : -1;
  int error = dx - dy;
  for (;;) {
    plotDecoded(start.x, start.y, color, sr, sg, sb);
    if (start.x == end.x && start.y == end.y)
      break;
    int twice = 2 * error;
    if (twice >= -dy) {
      error -= dy;
      start.x += sx;
    }
    if (twice <= dx) {
      error += dx;
      start.y += sy;
    }
  }
}

void midpointCircle(Point center, int radius, int color) {
  if (radius < 0)
    return;
  unsigned int sr = 0, sg = 0, sb = 0;
  if (canvasPixels)
    decodeColor(color, sr, sg, sb);
  int x = 0, y = radius, decision = 1 - radius;
  while (x <= y) {
    plotDecoded(center.x + x, center.y + y, color, sr, sg, sb);
    plotDecoded(center.x - x, center.y + y, color, sr, sg, sb);
    plotDecoded(center.x + x, center.y - y, color, sr, sg, sb);
    plotDecoded(center.x - x, center.y - y, color, sr, sg, sb);
    plotDecoded(center.x + y, center.y + x, color, sr, sg, sb);
    plotDecoded(center.x - y, center.y + x, color, sr, sg, sb);
    plotDecoded(center.x + y, center.y - x, color, sr, sg, sb);
    plotDecoded(center.x - y, center.y - x, color, sr, sg, sb);
    ++x;
    if (decision >= 0) {
      --y;
      decision -= 2 * y;
    }
    decision += 2 * x + 1;
  }
}

void midpointEllipse(Point center, int rx, int ry, int color) {
  if (rx < 0 || ry < 0)
    return;
  if (rx == 0 || ry == 0) {
    bresenham({center.x - rx, center.y - ry}, {center.x + rx, center.y + ry},
              color);
    return;
  }
  unsigned int sr = 0, sg = 0, sb = 0;
  if (canvasPixels)
    decodeColor(color, sr, sg, sb);
  double rx2 = double(rx) * rx, ry2 = double(ry) * ry;
  int x = 0, y = ry;
  double dx = 0.0, dy = 2.0 * rx2 * y;
  double p1 = ry2 - rx2 * ry + 0.25 * rx2;

  while (dx < dy) {
    plotEllipse4(center.x, center.y, x, y, color, sr, sg, sb);
    ++x;
    dx += 2.0 * ry2;
    if (p1 < 0.0) {
      p1 += dx + ry2;
    } else {
      --y;
      dy -= 2.0 * rx2;
      p1 += dx - dy + ry2;
    }
  }

  double p2 = ry2 * (x + 0.5) * (x + 0.5) + rx2 * (y - 1.0) * (y - 1.0) -
              rx2 * ry2;
  while (y >= 0) {
    plotEllipse4(center.x, center.y, x, y, color, sr, sg, sb);
    --y;
    dy -= 2.0 * rx2;
    if (p2 > 0.0) {
      p2 += rx2 - dy;
    } else {
      ++x;
      dx += 2.0 * ry2;
      p2 += dx - dy + rx2;
    }
  }
}

void scanLine(const std::vector<Point> &polygon, int color) {
  if (polygon.size() < 3)
    return;
  unsigned int sr = 0, sg = 0, sb = 0;
  if (canvasPixels)
    decodeColor(color, sr, sg, sb);
  int top = polygon[0].y, bottom = top;
  for (Point point : polygon) {
    top = std::min(top, point.y);
    bottom = std::max(bottom, point.y);
  }
  int intersections[64];
  for (int y = top; y < bottom; ++y) {
    int count = 0;
    Point a = polygon.back();
    for (Point b : polygon) {
      if ((a.y > y) != (b.y > y) && count < 64)
        intersections[count++] =
            a.x + (y - a.y) * (b.x - a.x) / (b.y - a.y);
      a = b;
    }
    std::sort(intersections, intersections + count);
    for (int i = 1; i < count; i += 2)
      fillSpanDecoded(y, intersections[i - 1], intersections[i], color, sr, sg,
                      sb);
  }
}
