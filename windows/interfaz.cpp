#define _USE_MATH_DEFINES
#include "interfaz.h"
#include "libs/graphics.h"

#include <algorithm>
#include <cmath>
#include <cstring>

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

HFONT makeFont(const wchar_t *family, int heightPx, int weight) {
  return CreateFontW(-heightPx, 0, 0, 0, weight, FALSE, FALSE, FALSE,
                     DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                     CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, family);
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
  badgeSmall = makeFont(L"Segoe UI", 10, FW_BOLD);
}

void FontSet::shutdown() {
  HFONT *all[] = {&brand,   &titleLarge, &heading,    &bodyBold, &body,
                  &caption, &tabular,    &tabularBig, &badgeSmall};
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
  backdropCache.assign(size_t(width * height), 0x0A0E18u);
  ambientGrid.assign(size_t(gridW * gridH), {10.0f, 14.0f, 24.0f});
  frostedGrid.assign(size_t(gridW * gridH), {10.0f, 14.0f, 24.0f});
  blurScratch.assign(size_t(gridW * gridH), {10.0f, 14.0f, 24.0f});
  bakedLayout.assign(size_t(width * height), BakedPixel{0, 0, 0, 0, 0, 0});
  blockFlags.assign(size_t(gridW * gridH), 0);
  lastBackdropTime = -10.0f;
  lastBackdropVersion = 0xFFFFFFFFu;
  fonts.init();
}

void GlassySurface::shutdown() { fonts.shutdown(); }

inline void GlassySurface::blendPixel(int x, int y, unsigned char r,
                                      unsigned char g, unsigned char b,
                                      unsigned char alpha) {
  if ((unsigned)x >= (unsigned)width || (unsigned)y >= (unsigned)height ||
      alpha == 0)
    return;
  unsigned int &dst = pixels[size_t(y * width + x)];
  if (alpha == 255) {
    dst = (unsigned(r) << 16) | (unsigned(g) << 8) | unsigned(b);
    return;
  }
  unsigned int a = alpha;
  unsigned int inv = 256u - a;
  unsigned int rr = (r * a + ((dst >> 16) & 0xFFu) * inv + 128u) >> 8;
  unsigned int rg = (g * a + ((dst >> 8) & 0xFFu) * inv + 128u) >> 8;
  unsigned int rb = (b * a + (dst & 0xFFu) * inv + 128u) >> 8;
  dst = (rr << 16) | (rg << 8) | rb;
}

void GlassySurface::bakeStaticLayout(
    const std::vector<StaticPanelSpec> &panels) {
  std::fill(bakedLayout.begin(), bakedLayout.end(), BakedPixel{0, 0, 0, 0, 0, 0});

  for (const StaticPanelSpec &spec : panels) {
    const Rect &rect = spec.rect;
    const GlassStyle &style = spec.style;
    float halfW = rect.w * 0.5f, halfH = rect.h * 0.5f;
    float cx = rect.x + halfW, cy = rect.y + halfH;
    float r = std::min(float(style.radius), std::min(halfW, halfH));
    int spread = style.shadowSpread;

    if (spread > 0) {
      int minX = std::max(0, rect.x - spread);
      int maxX = std::min(width - 1, rect.x + rect.w + spread);
      int minY = std::max(0, rect.y - spread);
      int maxY = std::min(height - 1, rect.y + rect.h + spread + style.shadowOffsetY);
      float invSpread = 1.0f / float(spread);
      for (int y = minY; y <= maxY; ++y) {
        float psy = (y - style.shadowOffsetY) - cy;
        float py = y - cy;
        BakedPixel *row = &bakedLayout[size_t(y * width)];
        for (int x = minX; x <= maxX; ++x) {
          float px = x - cx;
          if (roundedBoxSdf(px, py, halfW, halfH, r) <= 0.0f)
            continue;
          float sd = roundedBoxSdf(px, psy, halfW, halfH, r);
          if (sd > 0.0f && sd < float(spread)) {
            float fall = 1.0f - sd * invSpread;
            unsigned char sa = toByte(fall * fall * 92.0f);
            if (sa > row[x].shadowA)
              row[x].shadowA = sa;
          }
        }
      }
    }

    int gx0 = std::max(0, rect.x - 1);
    int gx1 = std::min(width - 1, rect.x + rect.w + 1);
    int gy0 = std::max(0, rect.y - 1);
    int gy1 = std::min(height - 1, rect.y + rect.h + 1);
    for (int y = gy0; y <= gy1; ++y) {
      float py = y - cy;
      float normY = float(y - rect.y) / float(std::max(1, rect.h));
      BakedPixel *row = &bakedLayout[size_t(y * width)];
      for (int x = gx0; x <= gx1; ++x) {
        float sd = roundedBoxSdf(x - cx, py, halfW, halfH, r);
        if (sd > 0.75f)
          continue;
        unsigned char cov = toByte(clampf(0.5f - sd, 0.0f, 1.0f) * 255.0f);
        if (cov == 0)
          continue;
        unsigned char specA = 0;
        if (sd > -1.25f) {
          float edge = clampf(1.25f + sd, 0.0f, 1.0f);
          float light = clampf(1.0f - normY * 0.85f, 0.0f, 1.0f);
          float ba = style.borderBottomAlpha +
                     (style.borderTopAlpha - style.borderBottomAlpha) * light;
          specA = toByte(edge * ba);
        }
        unsigned char accM =
            style.accentGlow ? toByte(20.0f * (1.0f - normY)) : 0;
        row[x].glassCov = cov;
        row[x].darkMix = style.darkAlpha;
        row[x].frostMix = style.frostAlpha;
        row[x].specA = specA;
        row[x].accentMix = accM;
      }
    }
  }

  // Classify each 16x16 tile: 0 = pure ambient, 1 = solid interior glass, 2 = mixed/edge
  for (int gy = 0; gy < gridH; ++gy) {
    int yBase = gy << 4;
    for (int gx = 0; gx < gridW; ++gx) {
      int xBase = gx << 4;
      bool allAmbient = true;
      bool allSolidGlass = true;
      for (int ly = 0; ly < 16; ++ly) {
        const BakedPixel *mRow = &bakedLayout[size_t((yBase + ly) * width + xBase)];
        for (int lx = 0; lx < 16; ++lx) {
          const BakedPixel &m = mRow[lx];
          if (m.glassCov != 0 || m.shadowA != 0)
            allAmbient = false;
          if (m.glassCov != 255 || m.specA != 0)
            allSolidGlass = false;
        }
      }
      blockFlags[size_t(gy * gridW + gx)] =
          allAmbient ? 0 : (allSolidGlass ? 1 : 2);
    }
  }
  lastBackdropTime = -10.0f;
}

void GlassySurface::renderBackdropAndGlass(const ThemeColors &theme,
                                           float timeSec, float bassEnergy,
                                           const Cover *cover,
                                           unsigned coverVersion,
                                           Rect coverHint) {
  float accDiff = std::fabs(theme.accent.r - lastBackdropAccent.r) +
                  std::fabs(theme.accent.g - lastBackdropAccent.g) +
                  std::fabs(theme.accent.b - lastBackdropAccent.b);
  bool needRefresh = (lastBackdropTime < 0.0f) ||
                     (coverVersion != lastBackdropVersion) ||
                     (timeSec - lastBackdropTime >= 0.075f) ||
                     (accDiff > 2.0f && (timeSec - lastBackdropTime >= 0.032f));

  if (!needRefresh) {
    std::memcpy(pixels.data(), backdropCache.data(),
                pixels.size() * sizeof(unsigned int));
    return;
  }

  lastBackdropTime = timeSec;
  lastBackdropVersion = coverVersion;
  lastBackdropAccent = theme.accent;

  float t = timeSec * 0.35f;
  float bx[4] = {0.22f + 0.14f * std::sin(t * 0.71f),
                 0.78f + 0.13f * std::cos(t * 0.57f + 1.1f),
                 0.52f + 0.16f * std::sin(t * 0.43f + 2.4f),
                 0.32f + 0.18f * std::cos(t * 0.63f + 4.0f)};
  float by[4] = {0.28f + 0.15f * std::cos(t * 0.61f),
                 0.30f + 0.16f * std::sin(t * 0.49f + 0.8f),
                 0.76f + 0.12f * std::cos(t * 0.53f + 1.7f),
                 0.72f + 0.14f * std::sin(t * 0.67f + 3.2f)};
  float boost = 1.0f + clampf(bassEnergy, 0.0f, 1.0f) * 0.16f;
  ColorF cols[4] = {theme.c0, theme.c1, theme.c2, theme.c3};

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

      float vx = nx - 0.5f, vy = ny - 0.5f;
      float vig = clampf(1.0f - (vx * vx + vy * vy) * 0.65f, 0.58f, 1.0f);
      float k = contrastScale * vig;
      ambientGrid[size_t(y * gridW + x)] = {clampf(r * k + 6.0f, 0.0f, 255.0f),
                                            clampf(g * k + 8.0f, 0.0f, 255.0f),
                                            clampf(b * k + 14.0f, 0.0f, 255.0f)};
    }
  }

  frostedGrid = ambientGrid;
  if (cover && !cover->pixels.empty() && coverHint.w > 0 && coverHint.h > 0) {
    int gx0 = std::max(0, (coverHint.x - 48) >> 4);
    int gy0 = std::max(0, (coverHint.y - 48) >> 4);
    int gx1 = std::min(gridW - 1, (coverHint.x + coverHint.w + 48) >> 4);
    int gy1 = std::min(gridH - 1, (coverHint.y + coverHint.h + 48) >> 4);
    for (int gy = gy0; gy <= gy1; ++gy) {
      int sy = int(clampf(float((gy << 4) - coverHint.y) / float(coverHint.h),
                          0.0f, 0.999f) *
                   Cover::size);
      for (int gx = gx0; gx <= gx1; ++gx) {
        int sx = int(clampf(float((gx << 4) - coverHint.x) / float(coverHint.w),
                            0.0f, 0.999f) *
                     Cover::size);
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

  Pixel acc = toPixel(theme.accent);
  unsigned int accR = acc[0], accG = acc[1], accB = acc[2];
  unsigned int edgeAccR = 185u + ((accR * 69u) >> 8);
  unsigned int edgeAccG = 185u + ((accG * 69u) >> 8);
  unsigned int edgeAccB = 185u + ((accB * 69u) >> 8);

  // Single fused 16x16 pass into backdropCache (tiles classified at startup)
  for (int gy = 0; gy < gridH; ++gy) {
    int gy1 = gy + 1 < gridH ? gy + 1 : gridH - 1;
    int yBase = gy << 4;
    for (int gx = 0; gx < gridW; ++gx) {
      int gx1 = gx + 1 < gridW ? gx + 1 : gridW - 1;
      int xBase = gx << 4;
      unsigned char flag = blockFlags[size_t(gy * gridW + gx)];

      if (flag == 0) {
        // Pure ambient tile: no glass or shadow math needed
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
          int lr0 = (ar * iy + cr * ly) >> 4, lr1 = (br * iy + dr * ly) >> 4;
          int lg0 = (ag * iy + cg * ly) >> 4, lg1 = (bg * iy + dg * ly) >> 4;
          int lb0 = (ab * iy + cb * ly) >> 4, lb1 = (bb * iy + db * ly) >> 4;
          unsigned int *row = &backdropCache[size_t((yBase + ly) * width + xBase)];
          for (int lx = 0; lx < 16; ++lx) {
            int ix = 16 - lx;
            unsigned int r = (unsigned int)((lr0 * ix + lr1 * lx) >> 8);
            unsigned int g = (unsigned int)((lg0 * ix + lg1 * lx) >> 8);
            unsigned int bl = (unsigned int)((lb0 * ix + lb1 * lx) >> 8);
            row[lx] = (r << 16) | (g << 8) | bl;
          }
        }
      } else if (flag == 1) {
        // Solid opaque glass interior tile: skip ambient & border completely!
        const ColorF &fa = frostedGrid[size_t(gy * gridW + gx)];
        const ColorF &fb = frostedGrid[size_t(gy * gridW + gx1)];
        const ColorF &fc = frostedGrid[size_t(gy1 * gridW + gx)];
        const ColorF &fd = frostedGrid[size_t(gy1 * gridW + gx1)];
        int far_ = int(fa.r * 16.0f), fag = int(fa.g * 16.0f), fab = int(fa.b * 16.0f);
        int fbr = int(fb.r * 16.0f), fbg = int(fb.g * 16.0f), fbb = int(fb.b * 16.0f);
        int fcr = int(fc.r * 16.0f), fcg = int(fc.g * 16.0f), fcb = int(fc.b * 16.0f);
        int fdr = int(fd.r * 16.0f), fdg = int(fd.g * 16.0f), fdb = int(fd.b * 16.0f);
        for (int ly = 0; ly < 16; ++ly) {
          int iy = 16 - ly;
          int fr0 = (far_ * iy + fcr * ly) >> 4, fr1 = (fbr * iy + fdr * ly) >> 4;
          int fg0 = (fag * iy + fcg * ly) >> 4, fg1 = (fbg * iy + fdg * ly) >> 4;
          int fb0 = (fab * iy + fcb * ly) >> 4, fb1 = (fbb * iy + fdb * ly) >> 4;
          const BakedPixel &mRow0 = bakedLayout[size_t((yBase + ly) * width + xBase)];
          unsigned int dA = mRow0.darkMix, dInv = 256u - dA;
          unsigned int fA = mRow0.frostMix, fInv = 256u - fA;
          unsigned int aM = mRow0.accentMix, aInv = 256u - aM;
          unsigned int *row = &backdropCache[size_t((yBase + ly) * width + xBase)];
          for (int lx = 0; lx < 16; ++lx) {
            int ix = 16 - lx;
            unsigned int r = (((unsigned int)((fr0 * ix + fr1 * lx) >> 8)) * dInv + 14u * dA) >> 8;
            unsigned int g = (((unsigned int)((fg0 * ix + fg1 * lx) >> 8)) * dInv + 17u * dA) >> 8;
            unsigned int b = (((unsigned int)((fb0 * ix + fb1 * lx) >> 8)) * dInv + 25u * dA) >> 8;
            r = (r * fInv + 255u * fA) >> 8;
            g = (g * fInv + 255u * fA) >> 8;
            b = (b * fInv + 255u * fA) >> 8;
            if (aM) {
              r = (r * aInv + accR * aM) >> 8;
              g = (g * aInv + accG * aM) >> 8;
              b = (b * aInv + accB * aM) >> 8;
            }
            row[lx] = (r << 16) | (g << 8) | b;
          }
        }
      } else {
        // Mixed border / shadow / specular tile
        const ColorF &a = ambientGrid[size_t(gy * gridW + gx)];
        const ColorF &b = ambientGrid[size_t(gy * gridW + gx1)];
        const ColorF &c = ambientGrid[size_t(gy1 * gridW + gx)];
        const ColorF &d = ambientGrid[size_t(gy1 * gridW + gx1)];
        int ar = int(a.r * 16.0f), ag = int(a.g * 16.0f), ab = int(a.b * 16.0f);
        int br = int(b.r * 16.0f), bg = int(b.g * 16.0f), bb = int(b.b * 16.0f);
        int cr = int(c.r * 16.0f), cg = int(c.g * 16.0f), cb = int(c.b * 16.0f);
        int dr = int(d.r * 16.0f), dg = int(d.g * 16.0f), db = int(d.b * 16.0f);

        const ColorF &fa = frostedGrid[size_t(gy * gridW + gx)];
        const ColorF &fb = frostedGrid[size_t(gy * gridW + gx1)];
        const ColorF &fc = frostedGrid[size_t(gy1 * gridW + gx)];
        const ColorF &fd = frostedGrid[size_t(gy1 * gridW + gx1)];
        int far_ = int(fa.r * 16.0f), fag = int(fa.g * 16.0f), fab = int(fa.b * 16.0f);
        int fbr = int(fb.r * 16.0f), fbg = int(fb.g * 16.0f), fbb = int(fb.b * 16.0f);
        int fcr = int(fc.r * 16.0f), fcg = int(fc.g * 16.0f), fcb = int(fc.b * 16.0f);
        int fdr = int(fd.r * 16.0f), fdg = int(fd.g * 16.0f), fdb = int(fd.b * 16.0f);

        for (int ly = 0; ly < 16; ++ly) {
          int y = yBase + ly;
          int iy = 16 - ly;
          int lr0 = (ar * iy + cr * ly) >> 4, lr1 = (br * iy + dr * ly) >> 4;
          int lg0 = (ag * iy + cg * ly) >> 4, lg1 = (bg * iy + dg * ly) >> 4;
          int lb0 = (ab * iy + cb * ly) >> 4, lb1 = (bb * iy + db * ly) >> 4;
          int fr0 = (far_ * iy + fcr * ly) >> 4, fr1 = (fbr * iy + fdr * ly) >> 4;
          int fg0 = (fag * iy + fcg * ly) >> 4, fg1 = (fbg * iy + fdg * ly) >> 4;
          int fb0 = (fab * iy + fcb * ly) >> 4, fb1 = (fbb * iy + fdb * ly) >> 4;
          const BakedPixel *mRow = &bakedLayout[size_t(y * width + xBase)];
          unsigned int *pRow = &backdropCache[size_t(y * width + xBase)];
          for (int lx = 0; lx < 16; ++lx) {
            int ix = 16 - lx;
            const BakedPixel &m = mRow[lx];
            if (m.glassCov == 0) {
              unsigned int r = (unsigned int)((lr0 * ix + lr1 * lx) >> 8);
              unsigned int g = (unsigned int)((lg0 * ix + lg1 * lx) >> 8);
              unsigned int bl = (unsigned int)((lb0 * ix + lb1 * lx) >> 8);
              if (m.shadowA != 0) {
                unsigned int sa = m.shadowA, inv = 256u - sa;
                r = (4u * sa + r * inv) >> 8;
                g = (6u * sa + g * inv) >> 8;
                bl = (12u * sa + bl * inv) >> 8;
              }
              pRow[lx] = (r << 16) | (g << 8) | bl;
              continue;
            }
            unsigned int dA = m.darkMix, dInv = 256u - dA;
            unsigned int r = (((unsigned int)((fr0 * ix + fr1 * lx) >> 8)) * dInv + 14u * dA) >> 8;
            unsigned int g = (((unsigned int)((fg0 * ix + fg1 * lx) >> 8)) * dInv + 17u * dA) >> 8;
            unsigned int bl = (((unsigned int)((fb0 * ix + fb1 * lx) >> 8)) * dInv + 25u * dA) >> 8;
            unsigned int fA = m.frostMix, fInv = 256u - fA;
            r = (r * fInv + 255u * fA) >> 8;
            g = (g * fInv + 255u * fA) >> 8;
            bl = (bl * fInv + 255u * fA) >> 8;
            if (m.accentMix) {
              unsigned int aM = m.accentMix, aInv = 256u - aM;
              r = (r * aInv + accR * aM) >> 8;
              g = (g * aInv + accG * aM) >> 8;
              bl = (bl * aInv + accB * aM) >> 8;
            }
            if (m.specA) {
              unsigned int sA = m.specA, sInv = 256u - sA;
              unsigned int er = m.accentMix ? edgeAccR : 255u;
              unsigned int eg = m.accentMix ? edgeAccG : 255u;
              unsigned int eb = m.accentMix ? edgeAccB : 255u;
              r = (r * sInv + er * sA) >> 8;
              g = (g * sInv + eg * sA) >> 8;
              bl = (bl * sInv + eb * sA) >> 8;
            }
            if (m.glassCov < 255) {
              unsigned int cov = m.glassCov, inv = 256u - cov;
              unsigned int bgR = (unsigned int)((lr0 * ix + lr1 * lx) >> 8);
              unsigned int bgG = (unsigned int)((lg0 * ix + lg1 * lx) >> 8);
              unsigned int bgB = (unsigned int)((lb0 * ix + lb1 * lx) >> 8);
              r = (r * cov + bgR * inv) >> 8;
              g = (g * cov + bgG * inv) >> 8;
              bl = (bl * cov + bgB * inv) >> 8;
            }
            pRow[lx] = (r << 16) | (g << 8) | bl;
          }
        }
      }
    }
  }

  std::memcpy(pixels.data(), backdropCache.data(),
              pixels.size() * sizeof(unsigned int));
}

void GlassySurface::drawGlassPanel(Rect rect, const GlassStyle &style,
                                   const ThemeColors &theme) {
  drawRoundedFill(rect, style.radius, 16, 20, 30, style.darkAlpha);
  Pixel acc = toPixel(theme.accent);
  if (style.accentGlow)
    drawRoundedBorder(rect, style.radius, acc[0], acc[1], acc[2],
                      style.borderTopAlpha);
  else
    drawRoundedBorder(rect, style.radius, 255, 255, 255, style.borderTopAlpha);
}

void GlassySurface::drawRoundedFill(Rect rect, int radius, unsigned char r,
                                    unsigned char g, unsigned char b,
                                    unsigned char alpha) {
  if (rect.w <= 0 || rect.h <= 0 || alpha == 0)
    return;
  int rad = std::min(radius, std::min(rect.w / 2, rect.h / 2));
  int x0 = std::max(0, rect.x), x1 = std::min(width - 1, rect.x + rect.w - 1);
  int y0 = std::max(0, rect.y), y1 = std::min(height - 1, rect.y + rect.h - 1);
  int innerTop = rect.y + rad;
  int innerBot = rect.y + rect.h - 1 - rad;

  // Fast flat interior rows without SDF sqrt!
  unsigned int a = alpha, inv = 256u - a;
  unsigned int ra = r * a + 128u, ga = g * a + 128u, ba = b * a + 128u;
  float halfW = rect.w * 0.5f, halfH = rect.h * 0.5f;
  float cx = rect.x + halfW, cy = rect.y + halfH;

  for (int y = y0; y <= y1; ++y) {
    unsigned int *row = &pixels[size_t(y * width)];
    if (y >= innerTop && y <= innerBot) {
      if (alpha == 255) {
        unsigned int packed = (unsigned(r) << 16) | (unsigned(g) << 8) | b;
        for (int x = x0; x <= x1; ++x)
          row[x] = packed;
      } else {
        for (int x = x0; x <= x1; ++x) {
          unsigned int dst = row[x];
          unsigned int rr = (ra + ((dst >> 16) & 0xFFu) * inv) >> 8;
          unsigned int rg = (ga + ((dst >> 8) & 0xFFu) * inv) >> 8;
          unsigned int rb = (ba + (dst & 0xFFu) * inv) >> 8;
          row[x] = (rr << 16) | (rg << 8) | rb;
        }
      }
    } else {
      int midL = std::max(x0, rect.x + rad);
      int midR = std::min(x1, rect.x + rect.w - 1 - rad);
      float py = y - cy;
      for (int x = x0; x < midL; ++x) {
        float sd = roundedBoxSdf(x - cx, py, halfW, halfH, float(rad));
        if (sd >= 0.75f)
          continue;
        float cov = clampf(0.5f - sd, 0.0f, 1.0f);
        blendPixel(x, y, r, g, b, toByte(cov * alpha));
      }
      if (alpha == 255) {
        unsigned int packed = (unsigned(r) << 16) | (unsigned(g) << 8) | b;
        for (int x = midL; x <= midR; ++x)
          row[x] = packed;
      } else {
        for (int x = midL; x <= midR; ++x) {
          unsigned int dst = row[x];
          unsigned int rr = (ra + ((dst >> 16) & 0xFFu) * inv) >> 8;
          unsigned int rg = (ga + ((dst >> 8) & 0xFFu) * inv) >> 8;
          unsigned int rb = (ba + (dst & 0xFFu) * inv) >> 8;
          row[x] = (rr << 16) | (rg << 8) | rb;
        }
      }
      for (int x = std::max(midR + 1, midL); x <= x1; ++x) {
        float sd = roundedBoxSdf(x - cx, py, halfW, halfH, float(rad));
        if (sd >= 0.75f)
          continue;
        float cov = clampf(0.5f - sd, 0.0f, 1.0f);
        blendPixel(x, y, r, g, b, toByte(cov * alpha));
      }
    }
  }
}

void GlassySurface::drawRoundedBorder(Rect rect, int radius, unsigned char r,
                                      unsigned char g, unsigned char b,
                                      unsigned char alpha) {
  if (rect.w <= 0 || rect.h <= 0 || alpha == 0)
    return;
  int rad = std::min(radius, std::min(rect.w / 2, rect.h / 2));
  int x0 = std::max(0, rect.x), x1 = std::min(width - 1, rect.x + rect.w - 1);
  int y0 = std::max(0, rect.y), y1 = std::min(height - 1, rect.y + rect.h - 1);

  // Straight top & bottom edges
  for (int x = std::max(x0, rect.x + rad);
       x <= std::min(x1, rect.x + rect.w - 1 - rad); ++x) {
    blendPixel(x, rect.y, r, g, b, alpha);
    blendPixel(x, rect.y + rect.h - 1, r, g, b, alpha);
  }
  // Straight left & right edges
  for (int y = std::max(y0, rect.y + rad);
       y <= std::min(y1, rect.y + rect.h - 1 - rad); ++y) {
    blendPixel(rect.x, y, r, g, b, alpha);
    blendPixel(rect.x + rect.w - 1, y, r, g, b, alpha);
  }
  // Only evaluate SDF in the 4 tiny corner boxes!
  float halfW = rect.w * 0.5f, halfH = rect.h * 0.5f;
  float cx = rect.x + halfW, cy = rect.y + halfH;
  int corners[4][4] = {
      {rect.x - 1, rect.y - 1, rect.x + rad, rect.y + rad},
      {rect.x + rect.w - rad - 1, rect.y - 1, rect.x + rect.w, rect.y + rad},
      {rect.x - 1, rect.y + rect.h - rad - 1, rect.x + rad, rect.y + rect.h},
      {rect.x + rect.w - rad - 1, rect.y + rect.h - rad - 1, rect.x + rect.w,
       rect.y + rect.h}};
  for (int c = 0; c < 4; ++c) {
    int cx0 = std::max(0, corners[c][0]);
    int cy0 = std::max(0, corners[c][1]);
    int cx1 = std::min(width - 1, corners[c][2]);
    int cy1 = std::min(height - 1, corners[c][3]);
    for (int y = cy0; y <= cy1; ++y) {
      float py = y - cy;
      for (int x = cx0; x <= cx1; ++x) {
        if ((x >= rect.x + rad && x <= rect.x + rect.w - 1 - rad) ||
            (y >= rect.y + rad && y <= rect.y + rect.h - 1 - rad))
          continue;
        float sd = roundedBoxSdf(x - cx, py, halfW, halfH, float(rad));
        if (sd > 0.75f || sd < -1.25f)
          continue;
        float ring = 1.0f - std::fabs(sd + 0.25f);
        if (ring > 0.0f)
          blendPixel(x, y, r, g, b, toByte(ring * alpha));
      }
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
  float outer2 = (radius + 0.5f) * (radius + 0.5f);
  float inner = std::max(0.0f, radius - 0.5f);
  float inner2 = inner * inner;
  unsigned int packed = (unsigned(r) << 16) | (unsigned(g) << 8) | b;
  unsigned int a = alpha, inv = 256u - a;
  unsigned int ra = r * a + 128u, ga = g * a + 128u, ba = b * a + 128u;
  for (int y = y0; y <= y1; ++y) {
    float dy = y - cy;
    float dy2 = dy * dy;
    unsigned int *row = &pixels[size_t(y * width)];
    for (int x = x0; x <= x1; ++x) {
      float dx = x - cx;
      float d2 = dx * dx + dy2;
      if (d2 >= outer2)
        continue;
      if (d2 <= inner2) {
        if (alpha == 255) {
          row[x] = packed;
        } else {
          unsigned int dst = row[x];
          unsigned int rr = (ra + ((dst >> 16) & 0xFFu) * inv) >> 8;
          unsigned int rg = (ga + ((dst >> 8) & 0xFFu) * inv) >> 8;
          unsigned int rb = (ba + (dst & 0xFFu) * inv) >> 8;
          row[x] = (rr << 16) | (rg << 8) | rb;
        }
      } else {
        float cov = clampf(radius + 0.5f - std::sqrt(d2), 0.0f, 1.0f);
        blendPixel(x, y, r, g, b, toByte(cov * alpha));
      }
    }
  }
}

void GlassySurface::rebuildSprite(CachedSprite &sprite,
                                  const std::vector<Pixel> &img, int imgSide,
                                  unsigned version, Point center, double scale,
                                  int radius, bool withShadow) {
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

  int spread = withShadow ? 22 : 1;
  int offY = withShadow ? 12 : 0;
  int bx0 = std::max(0, tl.x - spread);
  int by0 = std::max(0, tl.y - spread);
  int bx1 = std::min(width - 1, br.x + spread);
  int by1 = std::min(height - 1, br.y + spread + offY);
  int bw = bx1 - bx0 + 1;
  int bh = by1 - by0 + 1;

  sprite.version = version;
  sprite.scale = scale;
  sprite.bounds = {bx0, by0, bw, bh};
  sprite.rgb.assign(size_t(bw * bh), 0x02040Au);
  sprite.alpha.assign(size_t(bw * bh), 0);

  for (int y = by0; y <= by1; ++y) {
    int sy = y - by0;
    float py = y - fcy;
    float psy = (y - offY) - fcy;
    float fy = (float(y - tl.y) + 0.5f) * float(imgSide) / float(h) - 0.5f;
    fy = clampf(fy, 0.0f, float(imgSide - 1));
    int iy0 = int(fy);
    int iy1 = std::min(imgSide - 1, iy0 + 1);
    float wy = fy - iy0;

    for (int x = bx0; x <= bx1; ++x) {
      int sx = x - bx0;
      float px = x - fcx;
      float sd = roundedBoxSdf(px, py, halfW, halfH, rad);
      size_t idx = size_t(sy * bw + sx);
      if (sd <= 0.75f) {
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
        if (sd > -1.15f) {
          float edge = clampf(1.15f + sd, 0.0f, 1.0f) * 0.14f;
          r = r * (1.0f - edge) + 255.0f * edge;
          g = g * (1.0f - edge) + 255.0f * edge;
          b = b * (1.0f - edge) + 255.0f * edge;
        }
        sprite.rgb[idx] = (unsigned(toByte(r)) << 16) |
                          (unsigned(toByte(g)) << 8) | unsigned(toByte(b));
        sprite.alpha[idx] = toByte(cov * 255.0f);
      } else if (withShadow) {
        float ssd = roundedBoxSdf(px, psy, halfW, halfH, rad);
        if (ssd > 0.0f && ssd < float(spread)) {
          float fall = 1.0f - ssd / float(spread);
          sprite.rgb[idx] = 0x02040Au;
          sprite.alpha[idx] = toByte(fall * fall * 135.0f);
        }
      }
    }
  }
}

void GlassySurface::blitSprite(const CachedSprite &sprite) {
  int bw = sprite.bounds.w, bh = sprite.bounds.h;
  for (int sy = 0; sy < bh; ++sy) {
    unsigned int *dstRow =
        &pixels[size_t((sprite.bounds.y + sy) * width + sprite.bounds.x)];
    const unsigned int *srcRgb = &sprite.rgb[size_t(sy * bw)];
    const unsigned char *srcA = &sprite.alpha[size_t(sy * bw)];
    for (int sx = 0; sx < bw; ++sx) {
      unsigned char a = srcA[sx];
      if (a == 0)
        continue;
      if (a == 255) {
        dstRow[sx] = srcRgb[sx];
      } else {
        unsigned int inv = 256u - a;
        unsigned int sc = srcRgb[sx];
        unsigned int dc = dstRow[sx];
        unsigned int r =
            (((sc >> 16) & 0xFFu) * a + ((dc >> 16) & 0xFFu) * inv) >> 8;
        unsigned int g =
            (((sc >> 8) & 0xFFu) * a + ((dc >> 8) & 0xFFu) * inv) >> 8;
        unsigned int b = ((sc & 0xFFu) * a + (dc & 0xFFu) * inv) >> 8;
        dstRow[sx] = (r << 16) | (g << 8) | b;
      }
    }
  }
}

void GlassySurface::drawRoundedImageCached(const std::vector<Pixel> &img,
                                           int imgSide, unsigned version,
                                           Point center, double scale,
                                           int radius, bool withShadow) {
  if (img.empty() || imgSide <= 0)
    return;
  if (coverCache.version != version ||
      std::fabs(coverCache.scale - scale) > 0.0015) {
    rebuildSprite(coverCache, img, imgSide, version, center, scale, radius,
                  withShadow);
  }
  blitSprite(coverCache);
}

void GlassySurface::drawRoundedImageMini(const std::vector<Pixel> &img,
                                         int imgSide, unsigned version,
                                         Point center, int targetSide,
                                         int radius) {
  if (img.empty() || imgSide <= 0)
    return;
  double scale = double(targetSide) / double(imgSide);
  if (miniCache.version != version) {
    rebuildSprite(miniCache, img, imgSide, version, center, scale, radius,
                  false);
  }
  blitSprite(miniCache);
}

void GlassySurface::drawContourBuffer(const unsigned int *buf, int bufSide,
                                      Rect dest, int radius,
                                      const ThemeColors &theme) {
  if (!buf || bufSide <= 0 || dest.w <= 0 || dest.h <= 0)
    return;
  int rad = std::min(radius, std::min(dest.w / 2, dest.h / 2));
  int innerTop = dest.y + rad, innerBot = dest.y + dest.h - 1 - rad;
  Pixel acc = toPixel(theme.accent);
  unsigned int br = 165u + (acc[0] * 90u >> 8);
  unsigned int bg = 165u + (acc[1] * 90u >> 8);
  unsigned int bb = 165u + (acc[2] * 90u >> 8);
  bool oneToOne = (dest.w == bufSide && dest.h == bufSide);

  if (oneToOne) {
    // Fast path for 300x300 direct copy with rounded corners
    for (int y = dest.y; y < dest.y + dest.h; ++y) {
      int sy = y - dest.y;
      if (y >= innerTop && y <= innerBot) {
        std::memcpy(&pixels[size_t(y * width + dest.x)],
                    &buf[size_t(sy * bufSide)], size_t(bufSide) * 4);
      } else {
        float halfW = dest.w * 0.5f, halfH = dest.h * 0.5f;
        float fcx = dest.x + halfW, fcy = dest.y + halfH;
        float py = y - fcy;
        for (int x = dest.x; x < dest.x + dest.w; ++x) {
          float sd = roundedBoxSdf(x - fcx, py, halfW, halfH, float(rad));
          if (sd > 0.75f)
            continue;
          unsigned int px = buf[size_t(sy * bufSide + (x - dest.x))];
          unsigned char cov = toByte(clampf(0.5f - sd, 0.0f, 1.0f) * 255.0f);
          blendPixel(x, y, (unsigned char)((px >> 16) & 0xFFu),
                     (unsigned char)((px >> 8) & 0xFFu),
                     (unsigned char)(px & 0xFFu), cov);
        }
      }
    }
    drawRoundedBorder(dest, rad, (unsigned char)br, (unsigned char)bg,
                      (unsigned char)bb, 64);
    return;
  }

  float halfW = dest.w * 0.5f, halfH = dest.h * 0.5f;
  float fcx = dest.x + halfW, fcy = dest.y + halfH;
  for (int y = dest.y; y < dest.y + dest.h; ++y) {
    int sy = (y - dest.y) * bufSide / dest.h;
    float py = y - fcy;
    for (int x = dest.x; x < dest.x + dest.w; ++x) {
      float sd = roundedBoxSdf(x - fcx, py, halfW, halfH, float(rad));
      if (sd > 0.75f)
        continue;
      int sx = (x - dest.x) * bufSide / dest.w;
      unsigned int px = buf[size_t(sy * bufSide + sx)];
      unsigned char cov = toByte(clampf(0.5f - sd, 0.0f, 1.0f) * 255.0f);
      blendPixel(x, y, (unsigned char)((px >> 16) & 0xFFu),
                 (unsigned char)((px >> 8) & 0xFFu),
                 (unsigned char)(px & 0xFFu), cov);
    }
  }
  drawRoundedBorder(dest, rad, (unsigned char)br, (unsigned char)bg,
                    (unsigned char)bb, 64);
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
