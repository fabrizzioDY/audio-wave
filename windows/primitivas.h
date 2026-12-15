#pragma once

#include <vector>

struct Point {
  int x, y;
};

struct Matrix3 {
  double values[3][3];
};

Matrix3 translation(double x, double y);
Matrix3 scaling(double x, double y);
Matrix3 multiply(const Matrix3 &a, const Matrix3 &b);
Point transform(const Matrix3 &matrix, double x, double y);
void dda(Point start, Point end, int color);
void bresenham(Point start, Point end, int color);
void midpointCircle(Point center, int radius, int color);
void scanLine(const std::vector<Point> &polygon, int color);
