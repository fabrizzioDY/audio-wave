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
Matrix3 rotation(double degrees);
Matrix3 reflectionX();
Matrix3 multiply(const Matrix3 &a, const Matrix3 &b);
Matrix3 pivotRotation(double xp, double yp, double degrees);
Matrix3 fixedPointScaling(double xf, double yf, double sx, double sy);
Point transform(const Matrix3 &matrix, double x, double y);

void bindCanvas(unsigned int *pixels, int width, int height);
void setCanvasAlpha(int alpha);

void dda(Point start, Point end, int color);
void bresenham(Point start, Point end, int color);
void midpointCircle(Point center, int radius, int color);
void midpointEllipse(Point center, int rx, int ry, int color);
void scanLine(const std::vector<Point> &polygon, int color);
