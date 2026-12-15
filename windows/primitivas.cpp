#define _USE_MATH_DEFINES
#include "primitivas.h"
#include "libs/graphics.h"

#include <algorithm>
#include <cmath>

Matrix3 translation(double x, double y) {
  return {{{1, 0, x}, {0, 1, y}, {0, 0, 1}}};
}

Matrix3 scaling(double x, double y) {
  return {{{x, 0, 0}, {0, y, 0}, {0, 0, 1}}};
}

Matrix3 multiply(const Matrix3 &a, const Matrix3 &b) {
  Matrix3 result = {};
  for (int i = 0; i < 3; ++i)
    for (int j = 0; j < 3; ++j)
      for (int k = 0; k < 3; ++k)
        result.values[i][j] += a.values[i][k] * b.values[k][j];
  return result;
}

Point transform(const Matrix3 &matrix, double x, double y) {
  const auto &m = matrix.values;
  return {(int)round(m[0][0] * x + m[0][1] * y + m[0][2]),
          (int)round(m[1][0] * x + m[1][1] * y + m[1][2])};
}

void dda(Point start, Point end, int color) {
  int dx = end.x - start.x, dy = end.y - start.y;
  int steps = std::max(std::abs(dx), std::abs(dy));
  putpixel(start.x, start.y, color);
  if (!steps)
    return;

  double x = start.x, y = start.y;
  double stepX = double(dx) / steps, stepY = double(dy) / steps;
  for (int i = 0; i < steps; ++i) {
    x += stepX;
    y += stepY;
    putpixel((int)round(x), (int)round(y), color);
  }
}

void bresenham(Point start, Point end, int color) {
  int dx = std::abs(end.x - start.x), dy = std::abs(end.y - start.y);
  int sx = start.x < end.x ? 1 : -1;
  int sy = start.y < end.y ? 1 : -1;
  int error = dx - dy;
  for (;;) {
    putpixel(start.x, start.y, color);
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
  int x = 0, y = radius, decision = 1 - radius;
  while (x <= y) {
    for (int sx : {-1, 1}) {
      for (int sy : {-1, 1}) {
        putpixel(center.x + sx * x, center.y + sy * y, color);
        putpixel(center.x + sx * y, center.y + sy * x, color);
      }
    }
    ++x;
    if (decision >= 0) {
      --y;
      decision -= 2 * y;
    }
    decision += 2 * x + 1;
  }
}

void scanLine(const std::vector<Point> &polygon, int color) {
  if (polygon.size() < 3)
    return;
  int top = polygon[0].y, bottom = top;
  for (Point point : polygon) {
    top = std::min(top, point.y);
    bottom = std::max(bottom, point.y);
  }
  std::vector<int> intersections;
  for (int y = top; y < bottom; ++y) {
    intersections.clear();
    Point a = polygon.back();
    for (Point b : polygon) {
      if ((a.y > y) != (b.y > y))
        intersections.push_back(a.x + (y - a.y) * (b.x - a.x) / (b.y - a.y));
      a = b;
    }
    std::sort(intersections.begin(), intersections.end());
    for (size_t i = 1; i < intersections.size(); i += 2)
      bresenham({intersections[i - 1], y}, {intersections[i], y}, color);
  }
}
