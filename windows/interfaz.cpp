#define _USE_MATH_DEFINES
#include "interfaz.h"
#include "libs/graphics.h"

#include <algorithm>
#include <cmath>
#include <cstring>

// Exported by WinBGIm (libs/libbgi.a): acquires and releases the active
// offscreen page HDC once per frame instead of per pixel.
HDC BGI__GetWinbgiDC(HWND hWnd = nullptr);
void BGI__ReleaseWinbgiDC(HWND hWnd = nullptr);

namespace {
inline float clampf(float v, float lo, float hi) {
  return v < lo ? lo : (v > hi ? hi : v);
}

inline unsigned char toByte(float v) {
  if (v <= 0.0f)
    return 0;
  if (v >= 255.0f)
    return 255;
  return (unsigned char)(v + 0.5f);
}

inline ColorF lerpColor(ColorF a, ColorF b, float t) {
  return {a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t};
}

inline float roundedBoxSdf(float px, float py, float halfW, float halfH,
                           float r) {
  float qx = std::fabs(px) - halfW + r;
  float qy = std::fabs(py) - halfH + r;
  float ox = qx > 0.0f ? qx : 0.0f;
  float oy = qy > 0.0f ? qy : 0.0f;
  float inside = std::max(qx, qy);
  if (inside > 0.0f)
    inside = 0.0f;
  return std::sqrt(ox * ox + oy * oy) + inside - r;
}

HFONT makeFont(const wchar_t *family, int heightPx, int weight,
               DWORD quality = CLEARTYPE_QUALITY) {
  return CreateFontW(-heightPx, 0, 0, 0, weight, FALSE, FALSE, FALSE,
                     DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                     quality, DEFAULT_PITCH | FF_SWISS, family);
}
}

void FontSet::init() {
  brand = makeFont(L"Segoe UI", 20, FW_BOLD);
  titleLarge = makeFont(L"Segoe UI", 22, FW_BOLD);
  heading = makeFont(L"Segoe UI", 16, FW_SEMIBOLD);
  bodyBold = makeFont(L"Segoe UI", 14, FW_SEMIBOLD);
  body = makeFont(L"Segoe UI", 13, FW_NORMAL);
  caption = makeFont(L"Segoe UI", 12, FW_MEDIUM);
  tabular = makeFont(L"Consolas", 13, FW_BOLD);
  tabularBig = makeFont(L"Consolas", 26, FW_BOLD);
  lyricActive = makeFont(L"Segoe UI", 28, FW_EXTRABOLD);
  lyricInactive = makeFont(L"Segoe UI", 22, FW_SEMIBOLD);
  lyricSub = makeFont(L"Segoe UI", 17, FW_MEDIUM);
  lyricBlurActive = makeFont(L"Segoe UI", 28, FW_EXTRABOLD, ANTIALIASED_QUALITY);
  lyricBlurInactive =
      makeFont(L"Segoe UI", 22, FW_SEMIBOLD, ANTIALIASED_QUALITY);
  lyricBlurSub = makeFont(L"Segoe UI", 17, FW_MEDIUM, ANTIALIASED_QUALITY);
}

void FontSet::shutdown() {
  HFONT *all[] = {&brand,         &titleLarge,        &heading,
                  &bodyBold,      &body,              &caption,
                  &tabular,       &tabularBig,        &lyricActive,
                  &lyricInactive, &lyricSub,          &lyricBlurActive,
                  &lyricBlurInactive, &lyricBlurSub};
  for (HFONT *f : all) {
    if (*f) {
      DeleteObject(*f);
      *f = nullptr;
    }
  }
}

ThemeColors defaultTheme() {
  ThemeColors t;
  t.c0 = {52.0f, 212.0f, 168.0f};
  t.c1 = {84.0f, 108.0f, 232.0f};
  t.c2 = {24.0f, 36.0f, 72.0f};
  t.c3 = {152.0f, 78.0f, 206.0f};
  t.accent = {76.0f, 230.0f, 178.0f};
  t.accent2 = {112.0f, 154.0f, 248.0f};
  t.textSecondary = {184.0f, 202.0f, 204.0f};
  return t;
}

ThemeColors themeFromCover(const Cover &cover) {
  if (!cover.hasPalette)
    return defaultTheme();
  ThemeColors t;
  t.c0 = {(float)cover.palette[0][0], (float)cover.palette[0][1],
          (float)cover.palette[0][2]};
  t.c1 = {(float)cover.palette[1][0], (float)cover.palette[1][1],
          (float)cover.palette[1][2]};
  t.c2 = {(float)cover.palette[2][0], (float)cover.palette[2][1],
          (float)cover.palette[2][2]};
  t.c3 = {(float)cover.palette[3][0], (float)cover.palette[3][1],
          (float)cover.palette[3][2]};
  t.accent = t.c0;
  t.accent2 = t.c1;
  // Tinted secondary text derived from foreground white + 14% cover accent hue
  t.textSecondary = {172.0f + t.accent.r * 0.14f, 172.0f + t.accent.g * 0.14f,
                     172.0f + t.accent.b * 0.14f};
  return t;
}

void lerpTheme(ThemeColors &cur, const ThemeColors &target, float alpha) {
  cur.c0 = lerpColor(cur.c0, target.c0, alpha);
  cur.c1 = lerpColor(cur.c1, target.c1, alpha);
  cur.c2 = lerpColor(cur.c2, target.c2, alpha);
  cur.c3 = lerpColor(cur.c3, target.c3, alpha);
  cur.accent = lerpColor(cur.accent, target.accent, alpha);
  cur.accent2 = lerpColor(cur.accent2, target.accent2, alpha);
  cur.textSecondary = lerpColor(cur.textSecondary, target.textSecondary, alpha);
}

Pixel toPixel(const ColorF &c) {
  return {{toByte(c.r), toByte(c.g), toByte(c.b)}};
}

COLORREF toColorRef(const ColorF &c) {
  return RGB(toByte(c.r), toByte(c.g), toByte(c.b));
}

int toBgiColor(const ColorF &c) {
  return COLOR(toByte(c.r), toByte(c.g), toByte(c.b));
}

void GlassySurface::init() {
  pixels.assign(size_t(width * height), 0x0A0E18u);
  ambientGrid.assign(size_t(gridW * gridH), {10.0f, 14.0f, 24.0f});
  frostedGrid.assign(size_t(gridW * gridH), {10.0f, 14.0f, 24.0f});
  blurScratch.assign(size_t(gridW * gridH), {10.0f, 14.0f, 24.0f});
  fonts.init();

  HDC screenDC = GetDC(nullptr);
  blurDC = CreateCompatibleDC(screenDC);
  ReleaseDC(nullptr, screenDC);
  if (blurDC) {
    BITMAPINFO bmi = {};
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = blurW;
    bmi.bmiHeader.biHeight = -blurH;
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 32;
    bmi.bmiHeader.biCompression = BI_RGB;
    void *bits = nullptr;
    blurBmp = CreateDIBSection(blurDC, &bmi, DIB_RGB_COLORS, &bits, nullptr, 0);
    if (blurBmp && bits) {
      blurOldBmp = (HBITMAP)SelectObject(blurDC, blurBmp);
      blurBits = static_cast<unsigned int *>(bits);
      SetBkMode(blurDC, TRANSPARENT);
    }
  }
  alphaBufA.assign(size_t(blurW * blurH), 0);
  alphaBufB.assign(size_t(blurW * blurH), 0);
}

void GlassySurface::shutdown() {
  if (blurDC) {
    if (blurOldBmp)
      SelectObject(blurDC, blurOldBmp);
    if (blurBmp)
      DeleteObject(blurBmp);
    DeleteDC(blurDC);
  }
  blurDC = nullptr;
  blurBmp = nullptr;
  blurOldBmp = nullptr;
  blurBits = nullptr;
  fonts.shutdown();
}

inline void GlassySurface::blendPixel(int x, int y, unsigned char r,
                                      unsigned char g, unsigned char b,
                                      unsigned char alpha) {
  if (x < 0 || y < 0 || x >= width || y >= height || alpha == 0)
    return;
  unsigned int &dst = pixels[size_t(y * width + x)];
  if (alpha == 255) {
    dst = (unsigned(r) << 16) | (unsigned(g) << 8) | unsigned(b);
    return;
  }
  unsigned int a = alpha;
  unsigned int inv = 255u - a;
  unsigned int dr = (dst >> 16) & 0xFFu;
  unsigned int dg = (dst >> 8) & 0xFFu;
  unsigned int db = dst & 0xFFu;
  unsigned int rr = (r * a + dr * inv) / 255u;
  unsigned int rg = (g * a + dg * inv) / 255u;
  unsigned int rb = (b * a + db * inv) / 255u;
  dst = (rr << 16) | (rg << 8) | rb;
}

inline void GlassySurface::sampleFrosted(int x, int y, unsigned char &r,
                                         unsigned char &g,
                                         unsigned char &b) const {
  int gx = x >> 4;
  int gy = y >> 4;
  int gx1 = gx + 1 < gridW ? gx + 1 : gridW - 1;
  int gy1 = gy + 1 < gridH ? gy + 1 : gridH - 1;
  float fx = (x & 15) * (1.0f / 16.0f);
  float fy = (y & 15) * (1.0f / 16.0f);
  const ColorF &c00 = frostedGrid[size_t(gy * gridW + gx)];
  const ColorF &c10 = frostedGrid[size_t(gy * gridW + gx1)];
  const ColorF &c01 = frostedGrid[size_t(gy1 * gridW + gx)];
  const ColorF &c11 = frostedGrid[size_t(gy1 * gridW + gx1)];
  float w00 = (1.0f - fx) * (1.0f - fy);
  float w10 = fx * (1.0f - fy);
  float w01 = (1.0f - fx) * fy;
  float w11 = fx * fy;
  r = toByte(c00.r * w00 + c10.r * w10 + c01.r * w01 + c11.r * w11);
  g = toByte(c00.g * w00 + c10.g * w10 + c01.g * w01 + c11.g * w11);
  b = toByte(c00.b * w00 + c10.b * w10 + c01.b * w01 + c11.b * w11);
}

void GlassySurface::renderAmbientBackground(const ThemeColors &theme,
                                            float timeSec, float bassEnergy,
                                            const Cover *cover,
                                            Rect coverHint) {
  // Layer 0: Dynamic 4-blob organic radial shader on 80x45 grid
  float t = timeSec * 0.35f;
  float bx[4] = {0.22f + 0.14f * std::sin(t * 0.71f),
                 0.78f + 0.13f * std::cos(t * 0.57f + 1.1f),
                 0.52f + 0.16f * std::sin(t * 0.43f + 2.4f),
                 0.32f + 0.18f * std::cos(t * 0.63f + 4.0f)};
  float by[4] = {0.28f + 0.15f * std::cos(t * 0.61f),
                 0.30f + 0.16f * std::sin(t * 0.49f + 0.8f),
                 0.76f + 0.12f * std::cos(t * 0.53f + 1.7f),
                 0.72f + 0.14f * std::sin(t * 0.67f + 3.2f)};
  float boost = 1.0f + clampf(bassEnergy, 0.0f, 1.0f) * 0.18f;
  ColorF cols[4] = {theme.c0, theme.c1, theme.c2, theme.c3};

  // Layer 1: Adaptive contrast overlay (darker when palette is bright)
  float avgLum =
      (theme.c0.r * 0.299f + theme.c0.g * 0.587f + theme.c0.b * 0.114f +
       theme.c1.r * 0.299f + theme.c1.g * 0.587f + theme.c1.b * 0.114f) /
      510.0f;
  float contrastScale = 0.50f - clampf(avgLum - 0.5f, 0.0f, 0.45f) * 0.22f;

  for (int y = 0; y < gridH; ++y) {
    float ny = (y + 0.5f) / float(gridH);
    for (int x = 0; x < gridW; ++x) {
      float nx = (x + 0.5f) / float(gridW);
      float sr = 12.0f, sg = 16.0f, sb = 26.0f;
      float wSum = 0.45f;
      for (int i = 0; i < 4; ++i) {
        float dx = (nx - bx[i]) * 1.45f;
        float dy = ny - by[i];
        float d2 = dx * dx + dy * dy;
        float w = 1.0f / (0.11f + d2 * 2.15f);
        sr += cols[i].r * w;
        sg += cols[i].g * w;
        sb += cols[i].b * w;
        wSum += w;
      }
      float r = (sr / wSum) * boost;
      float g = (sg / wSum) * boost;
      float b = (sb / wSum) * boost;

      // Subtle vignette + Layer 1 dark contrast tint
      float vx = nx - 0.5f, vy = ny - 0.5f;
      float vig = clampf(1.0f - (vx * vx + vy * vy) * 0.65f, 0.58f, 1.0f);
      float k = contrastScale * vig;
      ambientGrid[size_t(y * gridW + x)] = {clampf(r * k + 6.0f, 0.0f, 255.0f),
                                            clampf(g * k + 8.0f, 0.0f, 255.0f),
                                            clampf(b * k + 14.0f, 0.0f, 255.0f)};
    }
  }

  // Frosted grid: copy ambient + soft cover bleed + 2 passes of 3x3 Gaussian
  frostedGrid = ambientGrid;
  if (cover && !cover->pixels.empty() && coverHint.w > 0 && coverHint.h > 0) {
    int gx0 = std::max(0, (coverHint.x - 48) >> 4);
    int gy0 = std::max(0, (coverHint.y - 48) >> 4);
    int gx1 = std::min(gridW - 1, (coverHint.x + coverHint.w + 48) >> 4);
    int gy1 = std::min(gridH - 1, (coverHint.y + coverHint.h + 48) >> 4);
    for (int gy = gy0; gy <= gy1; ++gy) {
      int sy = clampf(float((gy << 4) - coverHint.y) / float(coverHint.h), 0.0f,
                      0.999f) *
               Cover::size;
      for (int gx = gx0; gx <= gx1; ++gx) {
        int sx = clampf(float((gx << 4) - coverHint.x) / float(coverHint.w),
                        0.0f, 0.999f) *
                 Cover::size;
        const Pixel &cp = cover->pixels[size_t(sy * Cover::size + sx)];
        ColorF &fg = frostedGrid[size_t(gy * gridW + gx)];
        fg.r = fg.r * 0.78f + cp[0] * 0.14f;
        fg.g = fg.g * 0.78f + cp[1] * 0.14f;
        fg.b = fg.b * 0.78f + cp[2] * 0.14f;
      }
    }
  }

  for (int pass = 0; pass < 2; ++pass) {
    for (int y = 0; y < gridH; ++y) {
      int ym = y > 0 ? y - 1 : 0;
      int yp = y + 1 < gridH ? y + 1 : gridH - 1;
      for (int x = 0; x < gridW; ++x) {
        int xm = x > 0 ? x - 1 : 0;
        int xp = x + 1 < gridW ? x + 1 : gridW - 1;
        const ColorF &c00 = frostedGrid[size_t(ym * gridW + xm)];
        const ColorF &c10 = frostedGrid[size_t(ym * gridW + x)];
        const ColorF &c20 = frostedGrid[size_t(ym * gridW + xp)];
        const ColorF &c01 = frostedGrid[size_t(y * gridW + xm)];
        const ColorF &c11 = frostedGrid[size_t(y * gridW + x)];
        const ColorF &c21 = frostedGrid[size_t(y * gridW + xp)];
        const ColorF &c02 = frostedGrid[size_t(yp * gridW + xm)];
        const ColorF &c12 = frostedGrid[size_t(yp * gridW + x)];
        const ColorF &c22 = frostedGrid[size_t(yp * gridW + xp)];
        blurScratch[size_t(y * gridW + x)] = {
            (c00.r + 2 * c10.r + c20.r + 2 * c01.r + 4 * c11.r + 2 * c21.r +
             c02.r + 2 * c12.r + c22.r) *
                (1.0f / 16.0f),
            (c00.g + 2 * c10.g + c20.g + 2 * c01.g + 4 * c11.g + 2 * c21.g +
             c02.g + 2 * c12.g + c22.g) *
                (1.0f / 16.0f),
            (c00.b + 2 * c10.b + c20.b + 2 * c01.b + 4 * c11.b + 2 * c21.b +
             c02.b + 2 * c12.b + c22.b) *
                (1.0f / 16.0f)};
      }
    }
    frostedGrid.swap(blurScratch);
  }

  // Fast 16x16 fixed-point bilinear upscale of ambientGrid to 1280x720 + dither
  static const int bayer[2][2] = {{-1, 1}, {1, 0}};
  for (int gy = 0; gy < gridH; ++gy) {
    int gy1 = gy + 1 < gridH ? gy + 1 : gridH - 1;
    int yBase = gy << 4;
    for (int gx = 0; gx < gridW; ++gx) {
      int gx1 = gx + 1 < gridW ? gx + 1 : gridW - 1;
      int xBase = gx << 4;
      const ColorF &a = ambientGrid[size_t(gy * gridW + gx)];
      const ColorF &b = ambientGrid[size_t(gy * gridW + gx1)];
      const ColorF &c = ambientGrid[size_t(gy1 * gridW + gx)];
      const ColorF &d = ambientGrid[size_t(gy1 * gridW + gx1)];
      int ar = int(a.r * 16.0f), ag = int(a.g * 16.0f), ab = int(a.b * 16.0f);
      int br = int(b.r * 16.0f), bg = int(b.g * 16.0f), bb = int(b.b * 16.0f);
      int cr = int(c.r * 16.0f), cg = int(c.g * 16.0f), cb = int(c.b * 16.0f);
      int dr = int(d.r * 16.0f), dg = int(d.g * 16.0f), db = int(d.b * 16.0f);

      for (int ly = 0; ly < 16; ++ly) {
        int iy = 16 - ly;
        int lr0 = (ar * iy + cr * ly) >> 4;
        int lg0 = (ag * iy + cg * ly) >> 4;
        int lb0 = (ab * iy + cb * ly) >> 4;
        int lr1 = (br * iy + dr * ly) >> 4;
        int lg1 = (bg * iy + dg * ly) >> 4;
        int lb1 = (bb * iy + db * ly) >> 4;
        unsigned int *row = &pixels[size_t((yBase + ly) * width + xBase)];
        const int *dRow = bayer[ly & 1];
        for (int lx = 0; lx < 16; ++lx) {
          int ix = 16 - lx;
          int dit = dRow[lx & 1];
          int r = ((lr0 * ix + lr1 * lx) >> 8) + dit;
          int g = ((lg0 * ix + lg1 * lx) >> 8) + dit;
          int bl = ((lb0 * ix + lb1 * lx) >> 8) + dit;
          if (r < 0) r = 0; else if (r > 255) r = 255;
          if (g < 0) g = 0; else if (g > 255) g = 255;
          if (bl < 0) bl = 0; else if (bl > 255) bl = 255;
          row[lx] = (unsigned(r) << 16) | (unsigned(g) << 8) | unsigned(bl);
        }
      }
    }
  }
}

void GlassySurface::drawGlassPanel(Rect rect, const GlassStyle &style,
                                   const ThemeColors &theme) {
  float halfW = rect.w * 0.5f;
  float halfH = rect.h * 0.5f;
  float cx = rect.x + halfW;
  float cy = rect.y + halfH;
  float r = std::min(float(style.radius), std::min(halfW, halfH));

  int spread = style.shadowSpread;
  int minX = std::max(0, rect.x - spread);
  int maxX = std::min(width - 1, rect.x + rect.w + spread);
  int minY = std::max(0, rect.y - spread);
  int maxY = std::min(height - 1, rect.y + rect.h + spread + style.shadowOffsetY);

  // Soft outer drop shadow (offsetY + smooth quadratic falloff)
  if (spread > 0) {
    float invSpread = 1.0f / float(spread);
    for (int y = minY; y <= maxY; ++y) {
      float psy = (y - style.shadowOffsetY) - cy;
      float py = y - cy;
      for (int x = minX; x <= maxX; ++x) {
        float px = x - cx;
        if (roundedBoxSdf(px, py, halfW, halfH, r) <= 0.0f)
          continue;
        float sd = roundedBoxSdf(px, psy, halfW, halfH, r);
        if (sd > 0.0f && sd < float(spread)) {
          float fall = 1.0f - sd * invSpread;
          unsigned char sa = toByte(fall * fall * 92.0f);
          blendPixel(x, y, 4, 6, 12, sa);
        }
      }
    }
  }

  // Frosted glass body + 1px directional specular border
  int gx0 = std::max(0, rect.x - 1);
  int gx1 = std::min(width - 1, rect.x + rect.w + 1);
  int gy0 = std::max(0, rect.y - 1);
  int gy1 = std::min(height - 1, rect.y + rect.h + 1);
  float darkF = style.darkAlpha / 255.0f;
  float frostF = style.frostAlpha / 255.0f;
  Pixel acc = toPixel(theme.accent);

  for (int y = gy0; y <= gy1; ++y) {
    float py = y - cy;
    float normY = float(y - rect.y) / float(std::max(1, rect.h));
    for (int x = gx0; x <= gx1; ++x) {
      float px = x - cx;
      float sd = roundedBoxSdf(px, py, halfW, halfH, r);
      if (sd > 0.75f)
        continue;
      float cov = clampf(0.5f - sd, 0.0f, 1.0f);
      unsigned char fr, fg, fb;
      sampleFrosted(x, y, fr, fg, fb);

      // Frosted backdrop tinted with dark glass + white frost
      float br = fr * (1.0f - darkF) + 14.0f * darkF;
      float bg = fg * (1.0f - darkF) + 17.0f * darkF;
      float bb = fb * (1.0f - darkF) + 25.0f * darkF;
      br = br * (1.0f - frostF) + 255.0f * frostF;
      bg = bg * (1.0f - frostF) + 255.0f * frostF;
      bb = bb * (1.0f - frostF) + 255.0f * frostF;

      if (style.accentGlow) {
        float gFactor = 0.08f * (1.0f - normY);
        br = br * (1.0f - gFactor) + acc.at(0) * gFactor;
        bg = bg * (1.0f - gFactor) + acc.at(1) * gFactor;
        bb = bb * (1.0f - gFactor) + acc.at(2) * gFactor;
      }

      // 1px directional specular edge highlight (brighter top/left)
      if (sd > -1.25f) {
        float edge = clampf(1.25f + sd, 0.0f, 1.0f);
        float light = clampf(1.0f - normY * 0.85f, 0.0f, 1.0f);
        float ba = (style.borderBottomAlpha +
                    (style.borderTopAlpha - style.borderBottomAlpha) * light) /
                   255.0f;
        float k = edge * ba;
        float er = style.accentGlow ? (185.0f + acc.at(0) * 0.27f) : 255.0f;
        float eg = style.accentGlow ? (185.0f + acc.at(1) * 0.27f) : 255.0f;
        float eb = style.accentGlow ? (185.0f + acc.at(2) * 0.27f) : 255.0f;
        br = br * (1.0f - k) + er * k;
        bg = bg * (1.0f - k) + eg * k;
        bb = bb * (1.0f - k) + eb * k;
      }
      blendPixel(x, y, toByte(br), toByte(bg), toByte(bb), toByte(cov * 255.0f));
    }
  }
}

void GlassySurface::drawRoundedFill(Rect rect, int radius, unsigned char r,
                                    unsigned char g, unsigned char b,
                                    unsigned char alpha) {
  if (rect.w <= 0 || rect.h <= 0 || alpha == 0)
    return;
  float halfW = rect.w * 0.5f, halfH = rect.h * 0.5f;
  float cx = rect.x + halfW, cy = rect.y + halfH;
  float rad = std::min(float(radius), std::min(halfW, halfH));
  int x0 = std::max(0, rect.x - 1), x1 = std::min(width - 1, rect.x + rect.w + 1);
  int y0 = std::max(0, rect.y - 1), y1 = std::min(height - 1, rect.y + rect.h + 1);
  for (int y = y0; y <= y1; ++y) {
    float py = y - cy;
    for (int x = x0; x <= x1; ++x) {
      float sd = roundedBoxSdf(x - cx, py, halfW, halfH, rad);
      if (sd >= 0.75f)
        continue;
      float cov = clampf(0.5f - sd, 0.0f, 1.0f);
      blendPixel(x, y, r, g, b, toByte(cov * alpha));
    }
  }
}

void GlassySurface::drawRoundedBorder(Rect rect, int radius, unsigned char r,
                                      unsigned char g, unsigned char b,
                                      unsigned char alpha) {
  if (rect.w <= 0 || rect.h <= 0 || alpha == 0)
    return;
  float halfW = rect.w * 0.5f, halfH = rect.h * 0.5f;
  float cx = rect.x + halfW, cy = rect.y + halfH;
  float rad = std::min(float(radius), std::min(halfW, halfH));
  int x0 = std::max(0, rect.x - 1), x1 = std::min(width - 1, rect.x + rect.w + 1);
  int y0 = std::max(0, rect.y - 1), y1 = std::min(height - 1, rect.y + rect.h + 1);
  for (int y = y0; y <= y1; ++y) {
    float py = y - cy;
    for (int x = x0; x <= x1; ++x) {
      float sd = roundedBoxSdf(x - cx, py, halfW, halfH, rad);
      if (sd > 0.75f || sd < -1.25f)
        continue;
      float ring = 1.0f - std::fabs(sd + 0.25f);
      if (ring <= 0.0f)
        continue;
      blendPixel(x, y, r, g, b, toByte(ring * alpha));
    }
  }
}

void GlassySurface::drawSoftCircle(float cx, float cy, float radius,
                                   unsigned char r, unsigned char g,
                                   unsigned char b, unsigned char alpha) {
  if (radius <= 0.0f || alpha == 0)
    return;
  int x0 = std::max(0, (int)std::floor(cx - radius - 1.0f));
  int x1 = std::min(width - 1, (int)std::ceil(cx + radius + 1.0f));
  int y0 = std::max(0, (int)std::floor(cy - radius - 1.0f));
  int y1 = std::min(height - 1, (int)std::ceil(cy + radius + 1.0f));
  for (int y = y0; y <= y1; ++y) {
    float dy = y - cy;
    for (int x = x0; x <= x1; ++x) {
      float dx = x - cx;
      float dist = std::sqrt(dx * dx + dy * dy);
      float cov = clampf(radius + 0.5f - dist, 0.0f, 1.0f);
      if (cov > 0.0f)
        blendPixel(x, y, r, g, b, toByte(cov * alpha));
    }
  }
}

void GlassySurface::drawRoundedImage(const std::vector<Pixel> &img, int imgSide,
                                     Point center, double scale, int radius,
                                     bool withShadow) {
  if (img.empty() || imgSide <= 0)
    return;
  // Use 3x3 fixedPointScaling homogeneous matrix from primitivas.h!
  Matrix3 scaleM = fixedPointScaling(center.x, center.y, scale, scale);
  double halfSrc = imgSide * 0.5;
  Point tl = transform(scaleM, center.x - halfSrc, center.y - halfSrc);
  Point br = transform(scaleM, center.x + halfSrc, center.y + halfSrc);
  int w = std::max(1, br.x - tl.x);
  int h = std::max(1, br.y - tl.y);
  float halfW = w * 0.5f, halfH = h * 0.5f;
  float fcx = tl.x + halfW, fcy = tl.y + halfH;
  float rad = std::min(float(radius), std::min(halfW, halfH));

  if (withShadow) {
    int spread = 22, offY = 12;
    int sx0 = std::max(0, tl.x - spread);
    int sx1 = std::min(width - 1, br.x + spread);
    int sy0 = std::max(0, tl.y - spread);
    int sy1 = std::min(height - 1, br.y + spread + offY);
    for (int y = sy0; y <= sy1; ++y) {
      float psy = (y - offY) - fcy;
      float py = y - fcy;
      for (int x = sx0; x <= sx1; ++x) {
        float px = x - fcx;
        if (roundedBoxSdf(px, py, halfW, halfH, rad) <= 0.0f)
          continue;
        float sd = roundedBoxSdf(px, psy, halfW, halfH, rad);
        if (sd > 0.0f && sd < float(spread)) {
          float fall = 1.0f - sd / float(spread);
          blendPixel(x, y, 2, 4, 10, toByte(fall * fall * 135.0f));
        }
      }
    }
  }

  int x0 = std::max(0, tl.x - 1), x1 = std::min(width - 1, br.x + 1);
  int y0 = std::max(0, tl.y - 1), y1 = std::min(height - 1, br.y + 1);
  for (int y = y0; y <= y1; ++y) {
    float fy = (float(y - tl.y) + 0.5f) * float(imgSide) / float(h) - 0.5f;
    fy = clampf(fy, 0.0f, float(imgSide - 1));
    int iy0 = int(fy);
    int iy1 = std::min(imgSide - 1, iy0 + 1);
    float wy = fy - iy0;
    for (int x = x0; x <= x1; ++x) {
      float sd = roundedBoxSdf(x - fcx, y - fcy, halfW, halfH, rad);
      if (sd > 0.75f)
        continue;
      float cov = clampf(0.5f - sd, 0.0f, 1.0f);
      float fx = (float(x - tl.x) + 0.5f) * float(imgSide) / float(w) - 0.5f;
      fx = clampf(fx, 0.0f, float(imgSide - 1));
      int ix0 = int(fx);
      int ix1 = std::min(imgSide - 1, ix0 + 1);
      float wx = fx - ix0;
      const Pixel &p00 = img[size_t(iy0 * imgSide + ix0)];
      const Pixel &p10 = img[size_t(iy0 * imgSide + ix1)];
      const Pixel &p01 = img[size_t(iy1 * imgSide + ix0)];
      const Pixel &p11 = img[size_t(iy1 * imgSide + ix1)];
      float r = (1 - wx) * (1 - wy) * p00[0] + wx * (1 - wy) * p10[0] +
                (1 - wx) * wy * p01[0] + wx * wy * p11[0];
      float g = (1 - wx) * (1 - wy) * p00[1] + wx * (1 - wy) * p10[1] +
                (1 - wx) * wy * p01[1] + wx * wy * p11[1];
      float b = (1 - wx) * (1 - wy) * p00[2] + wx * (1 - wy) * p10[2] +
                (1 - wx) * wy * p01[2] + wx * wy * p11[2];

      // Subtle 1px pure white image outline (make-interfaces-feel-better §11)
      if (sd > -1.15f) {
        float edge = clampf(1.15f + sd, 0.0f, 1.0f) * 0.14f;
        r = r * (1.0f - edge) + 255.0f * edge;
        g = g * (1.0f - edge) + 255.0f * edge;
        b = b * (1.0f - edge) + 255.0f * edge;
      }
      blendPixel(x, y, toByte(r), toByte(g), toByte(b), toByte(cov * 255.0f));
    }
  }
}

void GlassySurface::drawContourBuffer(const unsigned int *buf, int bufSide,
                                      Rect dest, int radius,
                                      const ThemeColors &theme) {
  if (!buf || bufSide <= 0 || dest.w <= 0 || dest.h <= 0)
    return;
  float halfW = dest.w * 0.5f, halfH = dest.h * 0.5f;
  float fcx = dest.x + halfW, fcy = dest.y + halfH;
  float rad = std::min(float(radius), std::min(halfW, halfH));
  Pixel acc = toPixel(theme.accent);

  int x0 = std::max(0, dest.x - 1), x1 = std::min(width - 1, dest.x + dest.w + 1);
  int y0 = std::max(0, dest.y - 1), y1 = std::min(height - 1, dest.y + dest.h + 1);
  for (int y = y0; y <= y1; ++y) {
    int sy = clampf(float(y - dest.y) / float(dest.h), 0.0f, 0.999f) * bufSide;
    for (int x = x0; x <= x1; ++x) {
      float sd = roundedBoxSdf(x - fcx, y - fcy, halfW, halfH, rad);
      if (sd > 0.75f)
        continue;
      float cov = clampf(0.5f - sd, 0.0f, 1.0f);
      int sx = clampf(float(x - dest.x) / float(dest.w), 0.0f, 0.999f) * bufSide;
      unsigned int px = buf[size_t(sy * bufSide + sx)];
      float r = float((px >> 16) & 0xFFu);
      float g = float((px >> 8) & 0xFFu);
      float b = float(px & 0xFFu);
      if (sd > -1.2f) {
        float edge = clampf(1.2f + sd, 0.0f, 1.0f) * 0.24f;
        r = r * (1.0f - edge) + (165.0f + acc[0] * 0.35f) * edge;
        g = g * (1.0f - edge) + (165.0f + acc[1] * 0.35f) * edge;
        b = b * (1.0f - edge) + (165.0f + acc[2] * 0.35f) * edge;
      }
      blendPixel(x, y, toByte(r), toByte(g), toByte(b), toByte(cov * 255.0f));
    }
  }
}

void GlassySurface::drawBlurredText(HFONT font, const std::wstring &text,
                                    Rect rect, Rect clipRect, Pixel color,
                                    float opacity, int blurRadius) {
  if (!blurDC || !blurBits || text.empty() || opacity <= 0.01f)
    return;
  int rw = std::min(blurW, rect.w);
  int rh = std::min(blurH, rect.h);
  if (rw <= 0 || rh <= 0)
    return;

  // Quick reject against clipRect
  if (rect.y + rh <= clipRect.y || rect.y >= clipRect.y + clipRect.h)
    return;

  for (int y = 0; y < rh; ++y)
    std::memset(&blurBits[size_t(y * blurW)], 0, size_t(rw) * sizeof(unsigned int));

  HFONT oldFont = (HFONT)SelectObject(blurDC, font);
  SetTextColor(blurDC, RGB(255, 255, 255));
  RECT rc = {0, 0, rw, rh};
  DrawTextW(blurDC, text.c_str(), (int)text.size(), &rc,
            DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS |
                DT_NOPREFIX);
  SelectObject(blurDC, oldFont);

  for (int y = 0; y < rh; ++y) {
    const unsigned int *src = &blurBits[size_t(y * blurW)];
    unsigned char *dst = &alphaBufA[size_t(y * rw)];
    for (int x = 0; x < rw; ++x) {
      unsigned int p = src[x];
      dst[x] = (unsigned char)((((p >> 16) & 0xFFu) + ((p >> 8) & 0xFFu) +
                                (p & 0xFFu)) /
                               3u);
    }
  }

  int rad = std::max(0, std::min(blurRadius, 4));
  if (rad > 0) {
    int win = rad * 2 + 1;
    // Horizontal box blur pass
    for (int y = 0; y < rh; ++y) {
      const unsigned char *in = &alphaBufA[size_t(y * rw)];
      unsigned char *out = &alphaBufB[size_t(y * rw)];
      int sum = 0;
      for (int k = -rad; k <= rad; ++k)
        sum += in[std::max(0, std::min(rw - 1, k))];
      for (int x = 0; x < rw; ++x) {
        out[x] = (unsigned char)(sum / win);
        int left = std::max(0, x - rad);
        int right = std::min(rw - 1, x + rad + 1);
        sum += in[right] - in[left];
      }
    }
    // Vertical box blur pass
    for (int x = 0; x < rw; ++x) {
      int sum = 0;
      for (int k = -rad; k <= rad; ++k)
        sum += alphaBufB[size_t(std::max(0, std::min(rh - 1, k)) * rw + x)];
      for (int y = 0; y < rh; ++y) {
        alphaBufA[size_t(y * rw + x)] = (unsigned char)(sum / win);
        int top = std::max(0, y - rad);
        int bot = std::min(rh - 1, y + rad + 1);
        sum += alphaBufB[size_t(bot * rw + x)] - alphaBufB[size_t(top * rw + x)];
      }
    }
  }

  int yStart = std::max(0, clipRect.y - rect.y);
  int yEnd = std::min(rh, clipRect.y + clipRect.h - rect.y);
  int xStart = std::max(0, clipRect.x - rect.x);
  int xEnd = std::min(rw, clipRect.x + clipRect.w - rect.x);
  for (int y = yStart; y < yEnd; ++y) {
    int sy = rect.y + y;
    float edgeFade = 1.0f;
    int topDist = sy - clipRect.y;
    int botDist = (clipRect.y + clipRect.h) - sy;
    if (topDist < 36)
      edgeFade = std::min(edgeFade, topDist / 36.0f);
    if (botDist < 36)
      edgeFade = std::min(edgeFade, botDist / 36.0f);
    float lineScale = opacity * clampf(edgeFade, 0.0f, 1.0f);
    if (lineScale <= 0.01f)
      continue;
    const unsigned char *row = &alphaBufA[size_t(y * rw)];
    for (int x = xStart; x < xEnd; ++x) {
      if (row[x] == 0)
        continue;
      blendPixel(rect.x + x, sy, color[0], color[1], color[2],
                 toByte(row[x] * lineScale));
    }
  }
}

void GlassySurface::drawText(HDC hdc, HFONT font, const std::wstring &text,
                             Rect rect, COLORREF color, unsigned format) {
  if (!hdc || text.empty())
    return;
  HFONT oldFont = (HFONT)SelectObject(hdc, font);
  SetTextColor(hdc, color);
  RECT rc = {rect.x, rect.y, rect.x + rect.w, rect.y + rect.h};
  DrawTextW(hdc, text.c_str(), (int)text.size(), &rc, format | DT_NOPREFIX);
  SelectObject(hdc, oldFont);
}

void GlassySurface::presentToBgi(
    const std::function<void(HDC)> &drawTextOverlay) {
  HDC hdc = BGI__GetWinbgiDC(nullptr);
  if (hdc) {
    BITMAPINFO bmi = {};
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = width;
    bmi.bmiHeader.biHeight = -height;
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 32;
    bmi.bmiHeader.biCompression = BI_RGB;
    SetDIBitsToDevice(hdc, 0, 0, width, height, 0, 0, 0, height, pixels.data(),
                      &bmi, DIB_RGB_COLORS);
    SetBkMode(hdc, TRANSPARENT);
    if (drawTextOverlay)
      drawTextOverlay(hdc);
    BGI__ReleaseWinbgiDC(nullptr);
  }
  swapbuffers();
}
