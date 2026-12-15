#pragma once

#include "primitivas.h"
#include <array>
#include <string>

using Pixel = std::array<unsigned char, 3>;

struct Segment {
  Point start, end;
  int color;
};

struct Cover {
  static const int size = 300;
  std::vector<Pixel> pixels;
  std::vector<Segment> segments;
};

Cover loadCover(const std::wstring &track);
void drawOriginal(const Cover &cover, Point origin);
void drawContours(const Cover &cover, Point origin, size_t first, size_t end);
