#pragma once

#include "portada.h"
#include "primitivas.h"

#include <windows.h>
#include <functional>
#include <string>
#include <vector>

struct Rect {
  int x, y, w, h;
  bool contains(int px, int py) const {
    return px >= x && px < x + w && py >= y && py < y + h;
  }
};

struct ColorF {
  float r, g, b;
};

struct ThemeColors {
  ColorF c0, c1, c2, c3;
  ColorF accent;
  ColorF accent2;
  ColorF textSecondary;
};

struct GlassStyle {
  int radius = 16;
  unsigned char frostAlpha = 18;
  unsigned char darkAlpha = 108;
  unsigned char borderTopAlpha = 46;
  unsigned char borderBottomAlpha = 18;
  int shadowOffsetY = 8;
  int shadowSpread = 16;
  bool accentGlow = false;
};

struct StaticPanelSpec {
  Rect rect;
  GlassStyle style;
};

struct FontSet {
  HFONT brand = nullptr;
  HFONT titleLarge = nullptr;
  HFONT heading = nullptr;
  HFONT bodyBold = nullptr;
  HFONT body = nullptr;
  HFONT caption = nullptr;
  HFONT tabular = nullptr;
  HFONT tabularBig = nullptr;
  HFONT badgeSmall = nullptr;

  void init();
  void shutdown();
};

ThemeColors defaultTheme();
ThemeColors themeFromCover(const Cover &cover);
void lerpTheme(ThemeColors &cur, const ThemeColors &target, float alpha);
Pixel toPixel(const ColorF &c);
COLORREF toColorRef(const ColorF &c);
int toBgiColor(const ColorF &c);

class GlassySurface {
public:
  static const int width = 1280;
  static const int height = 720;
  static const int gridW = 80;
  static const int gridH = 45;

  std::vector<unsigned int> pixels;
  FontSet fonts;

  void init();
  void shutdown();

  void bakeStaticLayout(const std::vector<StaticPanelSpec> &panels);
  void renderBackdropAndGlass(const ThemeColors &theme, float timeSec,
                              float bassEnergy, const Cover *cover,
                              unsigned coverVersion, Rect coverHint);

  void drawGlassPanel(Rect rect, const GlassStyle &style,
                      const ThemeColors &theme);
  void drawRoundedFill(Rect rect, int radius, unsigned char r, unsigned char g,
                       unsigned char b, unsigned char alpha);
  void drawRoundedBorder(Rect rect, int radius, unsigned char r,
                         unsigned char g, unsigned char b, unsigned char alpha);
  void drawSoftCircle(float cx, float cy, float radius, unsigned char r,
                      unsigned char g, unsigned char b, unsigned char alpha);
  void drawRoundedImageCached(const std::vector<Pixel> &img, int imgSide,
                              unsigned version, Point center, double scale,
                              int radius, bool withShadow);
  void drawRoundedImageMini(const std::vector<Pixel> &img, int imgSide,
                            unsigned version, Point center, int targetSide,
                            int radius);
  void drawContourBuffer(const unsigned int *buf, int bufSide, Rect dest,
                         int radius, const ThemeColors &theme);

  void drawText(HDC hdc, HFONT font, const std::wstring &text, Rect rect,
                COLORREF color, unsigned format);
  void presentToBgi(const std::function<void(HDC)> &drawTextOverlay);

private:
  struct BakedPixel {
    unsigned char shadowA;
    unsigned char glassCov;
    unsigned char darkMix;
    unsigned char frostMix;
    unsigned char specA;
    unsigned char accentMix;
  };

  struct CachedSprite {
    unsigned version = 0;
    double scale = -1.0;
    Rect bounds = {0, 0, 0, 0};
    std::vector<unsigned int> rgb;
    std::vector<unsigned char> alpha;
  };

  std::vector<ColorF> ambientGrid;
  std::vector<ColorF> frostedGrid;
  std::vector<ColorF> blurScratch;
  std::vector<BakedPixel> bakedLayout;
  std::vector<unsigned char> blockFlags;
  std::vector<unsigned int> backdropCache;
  float lastBackdropTime = -10.0f;
  unsigned lastBackdropVersion = 0xFFFFFFFFu;
  ColorF lastBackdropAccent = {-100.0f, -100.0f, -100.0f};
  CachedSprite coverCache;
  CachedSprite miniCache;

  void rebuildSprite(CachedSprite &sprite, const std::vector<Pixel> &img,
                     int imgSide, unsigned version, Point center, double scale,
                     int radius, bool withShadow);
  void blitSprite(const CachedSprite &sprite);
  inline void blendPixel(int x, int y, unsigned char r, unsigned char g,
                         unsigned char b, unsigned char alpha);
};
