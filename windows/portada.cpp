#define _USE_MATH_DEFINES
#include "portada.h"
#include "libs/graphics.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <memory>

#define STBI_ONLY_JPEG
#define STBI_ONLY_PNG
#define STBI_ONLY_BMP
#define STBI_MAX_DIMENSIONS 8192
#define STB_IMAGE_IMPLEMENTATION
#include "libs/stb_image.h"

namespace {
const int side = Cover::size;
const int area = side * side;
const int neighbors[] = {1,  side + 1,  side,  side - 1,
                         -1, -side - 1, -side, 1 - side};
using Image = std::vector<Pixel>;

Image resize(const unsigned char *source, int width, int height) {
  double scale = double(side) / std::max(width, height);
  int w = std::max(1, (int)round(width * scale));
  int h = std::max(1, (int)round(height * scale));
  int offX = (side - w) / 2, offY = (side - h) / 2;
  Image image(area, Pixel{{18, 26, 39}});
  for (int y = 0; y < h; ++y) {
    for (int x = 0; x < w; ++x) {
      Pixel &pixel = image[(y + offY) * side + x + offX];
      if (width >= w && height >= h) {
        int left = x * width / w, top = y * height / h;
        int right = std::min(width, ((x + 1) * width + w - 1) / w);
        int bottom = std::min(height, ((y + 1) * height + h - 1) / h);
        if (right <= left)
          right = std::min(width, left + 1);
        if (bottom <= top)
          bottom = std::min(height, top + 1);
        int sum[3] = {};
        for (int row = top; row < bottom; ++row)
          for (int col = left; col < right; ++col)
            for (int c = 0; c < 3; ++c)
              sum[c] += source[3 * (row * width + col) + c];
        int count = std::max(1, (right - left) * (bottom - top));
        for (int c = 0; c < 3; ++c)
          pixel[c] = (unsigned char)(sum[c] / count);
      } else {
        double fx = (x + 0.5) * width / w - 0.5;
        double fy = (y + 0.5) * height / h - 0.5;
        if (fx < 0.0)
          fx = 0.0;
        if (fy < 0.0)
          fy = 0.0;
        int x0 = std::min(width - 1, (int)fx);
        int y0 = std::min(height - 1, (int)fy);
        int x1 = std::min(width - 1, x0 + 1);
        int y1 = std::min(height - 1, y0 + 1);
        double wx = fx - x0, wy = fy - y0;
        const unsigned char *p00 = &source[3 * (y0 * width + x0)];
        const unsigned char *p10 = &source[3 * (y0 * width + x1)];
        const unsigned char *p01 = &source[3 * (y1 * width + x0)];
        const unsigned char *p11 = &source[3 * (y1 * width + x1)];
        for (int c = 0; c < 3; ++c) {
          double value = (1.0 - wx) * (1.0 - wy) * p00[c] +
                         wx * (1.0 - wy) * p10[c] +
                         (1.0 - wx) * wy * p01[c] + wx * wy * p11[c];
          pixel[c] =
              (unsigned char)std::max(0, std::min(255, (int)round(value)));
        }
      }
    }
  }
  return image;
}

Image decodeMemoryImage(const unsigned char *data, size_t size) {
  static const size_t maxImageBytes = 16u * 1024u * 1024u;
  if (!data || size == 0 || size > maxImageBytes)
    return {};
  int width, height, channels;
  std::unique_ptr<unsigned char, decltype(&stbi_image_free)> pixels(
      stbi_load_from_memory(data, (int)size, &width, &height, &channels, 3),
      stbi_image_free);
  if (!pixels || width <= 0 || height <= 0)
    return {};
  return resize(pixels.get(), width, height);
}

unsigned readBE24(const unsigned char *p) {
  return (unsigned(p[0]) << 16) | (unsigned(p[1]) << 8) | unsigned(p[2]);
}

unsigned readBE32(const unsigned char *p) {
  return (unsigned(p[0]) << 24) | (unsigned(p[1]) << 16) |
         (unsigned(p[2]) << 8) | unsigned(p[3]);
}

unsigned readSynchsafe32(const unsigned char *p) {
  return ((unsigned(p[0]) & 0x7Fu) << 21) | ((unsigned(p[1]) & 0x7Fu) << 14) |
         ((unsigned(p[2]) & 0x7Fu) << 7) | (unsigned(p[3]) & 0x7Fu);
}

size_t skipTextField(const unsigned char *buf, size_t p, size_t end,
                     unsigned char encoding) {
  if (encoding == 1 || encoding == 2) {
    while (p + 1 < end && !(buf[p] == 0 && buf[p + 1] == 0))
      p += 2;
    return (p + 1 < end) ? p + 2 : end;
  }
  while (p < end && buf[p] != 0)
    ++p;
  return (p < end) ? p + 1 : end;
}

unsigned readLE32(const unsigned char *p) {
  return unsigned(p[0]) | (unsigned(p[1]) << 8) | (unsigned(p[2]) << 16) |
         (unsigned(p[3]) << 24);
}

std::wstring trimWide(const std::wstring &s) {
  size_t start = 0;
  while (start < s.size() && (s[start] == L' ' || s[start] == L'\t' ||
                              s[start] == L'\r' || s[start] == L'\n'))
    ++start;
  size_t end = s.size();
  while (end > start && (s[end - 1] == L' ' || s[end - 1] == L'\t' ||
                         s[end - 1] == L'\r' || s[end - 1] == L'\n'))
    --end;
  return s.substr(start, end - start);
}

std::wstring bytesToWide(const char *data, size_t len, unsigned codePage) {
  if (!data || len == 0)
    return {};
  DWORD flags = (codePage == CP_UTF8) ? MB_ERR_INVALID_CHARS : 0;
  int needed = MultiByteToWideChar(codePage, flags, data, (int)len, nullptr, 0);
  if (needed <= 0)
    return {};
  std::wstring out((size_t)needed, L'\0');
  MultiByteToWideChar(codePage, flags, data, (int)len, &out[0], needed);
  while (!out.empty() && out.back() == L'\0')
    out.pop_back();
  return out;
}

std::wstring decodeUtf8OrAnsi(const char *data, size_t len) {
  if (len >= 3 && (unsigned char)data[0] == 0xEF &&
      (unsigned char)data[1] == 0xBB && (unsigned char)data[2] == 0xBF) {
    data += 3;
    len -= 3;
  }
  std::wstring utf8 = bytesToWide(data, len, CP_UTF8);
  if (!utf8.empty())
    return utf8;
  return bytesToWide(data, len, CP_ACP);
}

std::wstring decodeId3Text(const unsigned char *data, size_t len,
                           unsigned char encoding) {
  if (!data || len == 0)
    return {};
  if (encoding == 3)
    return trimWide(decodeUtf8OrAnsi((const char *)data, len));
  if (encoding == 0)
    return trimWide(bytesToWide((const char *)data, len, CP_ACP));
  if (encoding == 1 || encoding == 2) {
    bool bigEndian = (encoding == 2);
    size_t offset = 0;
    if (encoding == 1 && len >= 2) {
      if (data[0] == 0xFE && data[1] == 0xFF) {
        bigEndian = true;
        offset = 2;
      } else if (data[0] == 0xFF && data[1] == 0xFE) {
        bigEndian = false;
        offset = 2;
      }
    }
    std::wstring out;
    for (size_t i = offset; i + 1 < len; i += 2) {
      wchar_t ch = bigEndian
                       ? (wchar_t)((unsigned(data[i]) << 8) | data[i + 1])
                       : (wchar_t)((unsigned(data[i + 1]) << 8) | data[i]);
      if (ch == 0)
        break;
      out.push_back(ch);
    }
    return trimWide(out);
  }
  return {};
}

bool parseLrcTimestamp(const std::wstring &s, size_t pos, size_t &nextPos,
                       float &seconds) {
  if (pos >= s.size() || s[pos] != L'[')
    return false;
  size_t close = s.find(L']', pos + 1);
  if (close == std::wstring::npos || close <= pos + 3)
    return false;
  std::wstring body = s.substr(pos + 1, close - pos - 1);
  size_t colon = body.find(L':');
  if (colon == std::wstring::npos || colon == 0)
    return false;
  for (size_t i = 0; i < colon; ++i)
    if (body[i] < L'0' || body[i] > L'9')
      return false;
  int minutes = 0;
  for (size_t i = 0; i < colon; ++i)
    minutes = minutes * 10 + (body[i] - L'0');

  size_t secStart = colon + 1;
  size_t dot = body.find_first_of(L".:", secStart);
  std::wstring secPart =
      (dot == std::wstring::npos) ? body.substr(secStart)
                                  : body.substr(secStart, dot - secStart);
  if (secPart.empty())
    return false;
  int secs = 0;
  for (wchar_t ch : secPart) {
    if (ch < L'0' || ch > L'9')
      return false;
    secs = secs * 10 + (ch - L'0');
  }
  float frac = 0.0f;
  if (dot != std::wstring::npos && dot + 1 < body.size()) {
    float div = 10.0f;
    for (size_t i = dot + 1; i < body.size(); ++i) {
      if (body[i] < L'0' || body[i] > L'9')
        return false;
      frac += float(body[i] - L'0') / div;
      div *= 10.0f;
    }
  }
  seconds = minutes * 60.0f + float(secs) + frac;
  nextPos = close + 1;
  return true;
}

void parseLyricsText(const std::wstring &content,
                     std::vector<LyricLine> &out) {
  out.clear();
  std::vector<LyricLine> plainLines;
  size_t pos = 0;
  while (pos < content.size()) {
    size_t eol = content.find(L'\n', pos);
    std::wstring line = (eol == std::wstring::npos)
                            ? content.substr(pos)
                            : content.substr(pos, eol - pos);
    pos = (eol == std::wstring::npos) ? content.size() : eol + 1;
    line = trimWide(line);
    if (line.empty())
      continue;

    std::vector<float> stamps;
    size_t cursor = 0;
    float ts = 0.0f;
    size_t nextCursor = 0;
    while (parseLrcTimestamp(line, cursor, nextCursor, ts)) {
      stamps.push_back(ts);
      cursor = nextCursor;
    }
    if (!stamps.empty()) {
      std::wstring text = trimWide(line.substr(cursor));
      if (text.empty())
        continue;
      bool bg = text.size() >= 2 && text.front() == L'(' && text.back() == L')';
      for (float t : stamps)
        out.push_back({t, text, bg});
    } else if (line.front() != L'[') {
      bool bg = line.size() >= 2 && line.front() == L'(' && line.back() == L')';
      plainLines.push_back({-1.0f, line, bg});
    }
  }
  if (!out.empty()) {
    std::sort(out.begin(), out.end(), [](const LyricLine &a, const LyricLine &b) {
      return a.time < b.time;
    });
  } else if (!plainLines.empty()) {
    out = std::move(plainLines);
  }
}

void loadLrcFile(const std::wstring &track, std::vector<LyricLine> &out) {
  size_t dot = track.find_last_of(L'.');
  size_t sep = track.find_last_of(L"\\/");
  if (dot == std::wstring::npos ||
      (sep != std::wstring::npos && dot < sep))
    return;
  std::wstring lrcPath = track.substr(0, dot) + L".lrc";
  FILE *file = _wfopen(lrcPath.c_str(), L"rb");
  if (!file)
    return;
  std::fseek(file, 0, SEEK_END);
  long sz = std::ftell(file);
  if (sz <= 0 || sz > 512 * 1024) {
    std::fclose(file);
    return;
  }
  std::fseek(file, 0, SEEK_SET);
  std::vector<char> raw((size_t)sz);
  size_t got = std::fread(raw.data(), 1, (size_t)sz, file);
  std::fclose(file);
  if (got == 0)
    return;
  std::wstring text = decodeUtf8OrAnsi(raw.data(), got);
  parseLyricsText(text, out);
}

Pixel boostColor(Pixel p, float minSat, float minVal, float maxVal) {
  float r = p[0] / 255.0f, g = p[1] / 255.0f, b = p[2] / 255.0f;
  float mx = std::max(r, std::max(g, b));
  float mn = std::min(r, std::min(g, b));
  float d = mx - mn;
  float h = 0.0f;
  if (d > 1e-4f) {
    if (mx == r)
      h = std::fmod((g - b) / d + 6.0f, 6.0f);
    else if (mx == g)
      h = (b - r) / d + 2.0f;
    else
      h = (r - g) / d + 4.0f;
  }
  float s = (mx > 1e-4f) ? (d / mx) : 0.0f;
  float v = mx;
  if (s > 0.08f && s < minSat)
    s = minSat;
  v = std::max(minVal, std::min(v, maxVal));
  float c = v * s;
  float x = c * (1.0f - std::fabs(std::fmod(h, 2.0f) - 1.0f));
  float m = v - c;
  float ro = 0, go = 0, bo = 0;
  int sector = int(h) % 6;
  if (sector == 0) { ro = c; go = x; }
  else if (sector == 1) { ro = x; go = c; }
  else if (sector == 2) { go = c; bo = x; }
  else if (sector == 3) { go = x; bo = c; }
  else if (sector == 4) { ro = x; bo = c; }
  else { ro = c; bo = x; }
  return {{(unsigned char)std::max(0, std::min(255, (int)round((ro + m) * 255.0f))),
           (unsigned char)std::max(0, std::min(255, (int)round((go + m) * 255.0f))),
           (unsigned char)std::max(0, std::min(255, (int)round((bo + m) * 255.0f)))}};
}

void extractPalette(Cover &cover) {
  struct Bucket {
    double w = 0.0, r = 0.0, g = 0.0, b = 0.0;
    int idx = 0;
  };
  Bucket buckets[12];
  for (int i = 0; i < 12; ++i)
    buckets[i].idx = i;

  double allW = 0.0, allR = 0.0, allG = 0.0, allB = 0.0;
  for (int y = 10; y < side - 10; y += 6) {
    for (int x = 10; x < side - 10; x += 6) {
      const Pixel &p = cover.pixels[y * side + x];
      if (std::abs(int(p[0]) - 18) <= 2 && std::abs(int(p[1]) - 26) <= 2 &&
          std::abs(int(p[2]) - 39) <= 2)
        continue;
      float r = p[0] / 255.0f, g = p[1] / 255.0f, b = p[2] / 255.0f;
      float mx = std::max(r, std::max(g, b));
      float mn = std::min(r, std::min(g, b));
      float d = mx - mn;
      float s = (mx > 1e-4f) ? (d / mx) : 0.0f;
      double lumW = 0.25 + 0.75 * double(mx);
      allW += lumW;
      allR += p[0] * lumW;
      allG += p[1] * lumW;
      allB += p[2] * lumW;

      if (s < 0.14f || mx < 0.12f)
        continue;
      float h = 0.0f;
      if (mx == r)
        h = std::fmod((g - b) / d + 6.0f, 6.0f);
      else if (mx == g)
        h = (b - r) / d + 2.0f;
      else
        h = (r - g) / d + 4.0f;
      int bin = int(h * 2.0f) % 12;
      if (bin < 0)
        bin += 12;
      double weight = (0.25 + 0.75 * double(s) * double(mx) * double(mx));
      buckets[bin].w += weight;
      buckets[bin].r += p[0] * weight;
      buckets[bin].g += p[1] * weight;
      buckets[bin].b += p[2] * weight;
    }
  }

  std::sort(buckets, buckets + 12,
            [](const Bucket &a, const Bucket &b) { return a.w > b.w; });

  std::vector<Pixel> chosen;
  std::vector<int> chosenBins;
  for (int pass = 0; pass < 2 && chosen.size() < 4; ++pass) {
    int minDist = (pass == 0) ? 2 : 1;
    for (int i = 0; i < 12 && chosen.size() < 4; ++i) {
      if (buckets[i].w < 0.8)
        break;
      bool dup = false;
      for (int cb : chosenBins) {
        int dist = std::abs(buckets[i].idx - cb);
        dist = std::min(dist, 12 - dist);
        if (dist < minDist) {
          dup = true;
          break;
        }
      }
      if (dup)
        continue;
      Pixel avg = {{(unsigned char)std::min(255.0, buckets[i].r / buckets[i].w),
                    (unsigned char)std::min(255.0, buckets[i].g / buckets[i].w),
                    (unsigned char)std::min(255.0, buckets[i].b / buckets[i].w)}};
      chosen.push_back(avg);
      chosenBins.push_back(buckets[i].idx);
    }
  }

  if (chosen.empty()) {
    Pixel base = allW > 0.0
                     ? Pixel{{(unsigned char)(allR / allW),
                              (unsigned char)(allG / allW),
                              (unsigned char)(allB / allW)}}
                     : Pixel{{88, 198, 212}};
    cover.palette[0] = boostColor(base, 0.35f, 0.76f, 0.94f);
    cover.palette[1] = {{98, 152, 238}};
    cover.palette[2] = {{36, 48, 86}};
    cover.palette[3] = {{146, 118, 218}};
  } else {
    cover.palette[0] = boostColor(chosen[0], 0.55f, 0.80f, 0.98f);
    Pixel second = chosen.size() > 1 ? chosen[1] : chosen[0];
    cover.palette[1] = boostColor(second, 0.50f, 0.68f, 0.92f);
    Pixel third = chosen.size() > 2 ? chosen[2] : second;
    cover.palette[2] = boostColor(third, 0.38f, 0.34f, 0.62f);
    Pixel fourth = chosen.size() > 3 ? chosen[3] : chosen[0];
    cover.palette[3] = boostColor(fourth, 0.44f, 0.46f, 0.78f);
  }
  cover.hasPalette = true;
}

Image embeddedTagData(const std::wstring &track, Cover &cover) {
  static const size_t maxTagBytes = 16u * 1024u * 1024u;
  FILE *file = _wfopen(track.c_str(), L"rb");
  if (!file)
    return {};

  unsigned char header[10] = {};
  size_t got = std::fread(header, 1, sizeof(header), file);
  Image result;
  std::wstring usltText;

  if (got == 10 && header[0] == 'I' && header[1] == 'D' && header[2] == '3' &&
      (header[3] == 2 || header[3] == 3 || header[3] == 4)) {
    unsigned char ver = header[3], flags = header[5];
    size_t tagSize = readSynchsafe32(header + 6);
    if (tagSize > 0 && tagSize <= maxTagBytes) {
      std::vector<unsigned char> tag(tagSize);
      if (std::fread(tag.data(), 1, tagSize, file) == tagSize) {
        size_t pos = 0;
        if ((ver == 3 || ver == 4) && (flags & 0x40) && pos + 4 <= tagSize) {
          size_t ext = (ver == 4) ? readSynchsafe32(&tag[pos])
                                  : readBE32(&tag[pos]) + 4;
          if (ver == 4 && ext < 4)
            ext = 4;
          if (ext <= tagSize - pos)
            pos += ext;
        }
        if (ver == 2) {
          while (pos + 6 <= tagSize && tag[pos] != 0) {
            const unsigned char *hdr = &tag[pos];
            size_t frameSize = readBE24(hdr + 3);
            pos += 6;
            if (frameSize == 0 || frameSize > tagSize - pos)
              break;
            if (hdr[0] == 'P' && hdr[1] == 'I' && hdr[2] == 'C' &&
                frameSize > 6 && result.empty()) {
              size_t end = pos + frameSize;
              unsigned char enc = tag[pos];
              size_t p = skipTextField(tag.data(), pos + 5, end, enc);
              if (p < end)
                result = decodeMemoryImage(&tag[p], end - p);
            } else if (hdr[0] == 'T' && hdr[1] == 'T' && hdr[2] == '2' &&
                       frameSize > 1 && cover.title.empty()) {
              cover.title = decodeId3Text(&tag[pos + 1], frameSize - 1, tag[pos]);
            } else if (hdr[0] == 'T' && hdr[1] == 'P' && hdr[2] == '1' &&
                       frameSize > 1 && cover.artist.empty()) {
              cover.artist = decodeId3Text(&tag[pos + 1], frameSize - 1, tag[pos]);
            }
            pos += frameSize;
          }
        } else {
          while (pos + 10 <= tagSize && tag[pos] != 0) {
            const unsigned char *hdr = &tag[pos];
            bool nonSync =
                (hdr[4] & 0x80) || (hdr[5] & 0x80) || (hdr[6] & 0x80) ||
                (hdr[7] & 0x80);
            size_t frameSize = (ver == 4 && !nonSync) ? readSynchsafe32(hdr + 4)
                                                      : readBE32(hdr + 4);
            unsigned char frameFlags2 = hdr[9];
            pos += 10;
            if (frameSize == 0 || frameSize > tagSize - pos)
              break;
            size_t p = pos, end = pos + frameSize;
            if (ver == 4 && (frameFlags2 & 0x01) && p + 4 <= end)
              p += 4;
            if (hdr[0] == 'A' && hdr[1] == 'P' && hdr[2] == 'I' &&
                hdr[3] == 'C' && result.empty()) {
              if (p < end) {
                unsigned char enc = tag[p++];
                while (p < end && tag[p] != 0)
                  ++p;
                if (p < end)
                  ++p;
                if (p < end)
                  ++p;
                p = skipTextField(tag.data(), p, end, enc);
                if (p < end)
                  result = decodeMemoryImage(&tag[p], end - p);
              }
            } else if (hdr[0] == 'T' && hdr[1] == 'I' && hdr[2] == 'T' &&
                       hdr[3] == '2' && p + 1 < end && cover.title.empty()) {
              cover.title = decodeId3Text(&tag[p + 1], end - p - 1, tag[p]);
            } else if (hdr[0] == 'T' && hdr[1] == 'P' && hdr[2] == 'E' &&
                       hdr[3] == '1' && p + 1 < end && cover.artist.empty()) {
              cover.artist = decodeId3Text(&tag[p + 1], end - p - 1, tag[p]);
            } else if (hdr[0] == 'U' && hdr[1] == 'S' && hdr[2] == 'L' &&
                       hdr[3] == 'T' && p + 4 < end && usltText.empty()) {
              unsigned char enc = tag[p];
              size_t lp = skipTextField(tag.data(), p + 4, end, enc);
              if (lp < end)
                usltText = decodeId3Text(&tag[lp], end - lp, enc);
            }
            pos += frameSize;
          }
        }
      }
    }
  } else if (got >= 4 && header[0] == 'f' && header[1] == 'L' &&
             header[2] == 'a' && header[3] == 'C') {
    if (std::fseek(file, 4, SEEK_SET) == 0) {
      for (;;) {
        unsigned char bh[4] = {};
        if (std::fread(bh, 1, 4, file) != 4)
          break;
        bool isLast = (bh[0] & 0x80) != 0;
        unsigned char type = bh[0] & 0x7F;
        size_t len = readBE24(bh + 1);
        if (type == 6 && len >= 32 && len <= maxTagBytes && result.empty()) {
          std::vector<unsigned char> block(len);
          if (std::fread(block.data(), 1, len, file) != len)
            break;
          size_t mimeLen = readBE32(&block[4]);
          if (mimeLen <= len - 8 && 8 + mimeLen + 4 <= len) {
            size_t descPos = 8 + mimeLen;
            size_t descLen = readBE32(&block[descPos]);
            if (descLen <= len - descPos - 4 &&
                descPos + 4 + descLen + 20 <= len) {
              size_t dataLenPos = descPos + 4 + descLen + 16;
              size_t dataLen = readBE32(&block[dataLenPos]);
              size_t dataPos = dataLenPos + 4;
              if (dataLen <= len - dataPos)
                result = decodeMemoryImage(&block[dataPos], dataLen);
            }
          }
        } else if (type == 4 && len >= 8 && len <= 2u * 1024u * 1024u) {
          std::vector<unsigned char> block(len);
          if (std::fread(block.data(), 1, len, file) != len)
            break;
          size_t vendorLen = readLE32(&block[0]);
          if (vendorLen <= len - 8) {
            size_t cpos = 4 + vendorLen;
            unsigned count = readLE32(&block[cpos]);
            cpos += 4;
            for (unsigned ci = 0; ci < count && cpos + 4 <= len; ++ci) {
              size_t clen = readLE32(&block[cpos]);
              cpos += 4;
              if (clen > len - cpos)
                break;
              std::string entry((const char *)&block[cpos], clen);
              cpos += clen;
              size_t eq = entry.find('=');
              if (eq == std::string::npos)
                continue;
              std::string key = entry.substr(0, eq);
              for (char &ch : key)
                if (ch >= 'a' && ch <= 'z')
                  ch = char(ch - 'a' + 'A');
              std::string val = entry.substr(eq + 1);
              if (key == "TITLE" && cover.title.empty())
                cover.title = trimWide(decodeUtf8OrAnsi(val.data(), val.size()));
              else if (key == "ARTIST" && cover.artist.empty())
                cover.artist = trimWide(decodeUtf8OrAnsi(val.data(), val.size()));
              else if (key == "LYRICS" && usltText.empty())
                usltText = decodeUtf8OrAnsi(val.data(), val.size());
            }
          }
        } else {
          if (std::fseek(file, (long)len, SEEK_CUR) != 0)
            break;
        }
        if (isLast)
          break;
      }
    }
  }

  std::fclose(file);
  loadLrcFile(track, cover.lyrics);
  if (cover.lyrics.empty() && !usltText.empty())
    parseLyricsText(usltText, cover.lyrics);
  return result;
}

Image readImage(const std::wstring &path) {
  FILE *file = _wfopen(path.c_str(), L"rb");
  if (!file)
    return {};
  int width, height, channels;
  std::unique_ptr<unsigned char, decltype(&stbi_image_free)> pixels(
      stbi_load_from_file(file, &width, &height, &channels, 3),
      stbi_image_free);
  std::fclose(file);
  if (!pixels || width <= 0 || height <= 0)
    return {};
  return resize(pixels.get(), width, height);
}

Image embeddedCover(const std::wstring &track) {
  wchar_t module[MAX_PATH], found[MAX_PATH], folder[MAX_PATH], file[MAX_PATH];
  std::wstring ffmpegPath;
  DWORD length = GetModuleFileNameW(nullptr, module, MAX_PATH);
  if (length > 0 && length < MAX_PATH) {
    std::wstring local(module);
    size_t sep = local.find_last_of(L"\\/");
    std::wstring candidate =
        (sep == std::wstring::npos ? L"" : local.substr(0, sep + 1)) +
        L"ffmpeg.exe";
    if (GetFileAttributesW(candidate.c_str()) != INVALID_FILE_ATTRIBUTES)
      ffmpegPath = candidate;
  }
  if (ffmpegPath.empty()) {
    DWORD searchLen =
        SearchPathW(nullptr, L"ffmpeg.exe", nullptr, MAX_PATH, found, nullptr);
    if (searchLen > 0 && searchLen < MAX_PATH)
      ffmpegPath = found;
  }
  if (ffmpegPath.empty())
    return {};
  length = GetTempPathW(MAX_PATH, folder);
  if (!length || length >= MAX_PATH ||
      !GetTempFileNameW(folder, L"aw", 0, file))
    return {};

  std::wstring pngFile = std::wstring(file) + L".png";
  std::wstring command =
      L"ffmpeg -nostdin -hide_banner -loglevel error -y -i \"" + track +
      L"\" -map 0:v:0 -frames:v 1 -an \"" + pngFile + L"\"";
  STARTUPINFOW startup = {};
  startup.cb = sizeof(startup);
  PROCESS_INFORMATION process = {};
  Image image;
  if (CreateProcessW(ffmpegPath.c_str(), &command[0], nullptr, nullptr, FALSE,
                     CREATE_NO_WINDOW, nullptr, nullptr, &startup, &process)) {
    if (WaitForSingleObject(process.hProcess, 8000) == WAIT_OBJECT_0) {
      DWORD status;
      if (GetExitCodeProcess(process.hProcess, &status) && status == 0)
        image = readImage(pngFile);
    } else {
      TerminateProcess(process.hProcess, 1);
      WaitForSingleObject(process.hProcess, 1000);
    }
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
  }
  DeleteFileW(pngFile.c_str());
  DeleteFileW(file);
  return image;
}

Image smooth(const Image &pixels) {
  Image result = pixels;
  for (int y = 1; y < side - 1; ++y) {
    for (int x = 1; x < side - 1; ++x) {
      int i = y * side + x;
      for (int c = 0; c < 3; ++c) {
        int corners = pixels[i - side - 1][c] + pixels[i - side + 1][c] +
                      pixels[i + side - 1][c] + pixels[i + side + 1][c];
        int cross = pixels[i - 1][c] + pixels[i + 1][c] + pixels[i - side][c] +
                    pixels[i + side][c];
        result[i][c] = (4 * pixels[i][c] + 2 * cross + corners) / 16;
      }
    }
  }
  return result;
}

int sobel(const Image &image, int i, int channel, int axis, int perpendicular) {
  int a = i - axis, b = i + axis;
  return image[b - perpendicular][channel] + 2 * image[b][channel] +
         image[b + perpendicular][channel] - image[a - perpendicular][channel] -
         2 * image[a][channel] - image[a + perpendicular][channel];
}

std::vector<int> localMaxima(const Image &image) {
  std::vector<int> magnitude(area), direction(area), peaks(area);
  for (int y = 1; y < side - 1; ++y) {
    for (int x = 1; x < side - 1; ++x) {
      int i = y * side + x;
      for (int c = 0; c < 3; ++c) {
        int gx = sobel(image, i, c, 1, side);
        int gy = sobel(image, i, c, side, 1);
        int ax = std::abs(gx), ay = std::abs(gy);
        if (ax + ay <= magnitude[i])
          continue;
        magnitude[i] = ax + ay;
        if (ay * 5 <= ax * 2)
          direction[i] = 1;
        else if (ax * 5 <= ay * 2)
          direction[i] = side;
        else
          direction[i] = gx * gy > 0 ? side + 1 : side - 1;
      }
    }
  }
  for (int y = 2; y < side - 2; ++y) {
    for (int x = 2; x < side - 2; ++x) {
      int i = y * side + x, d = direction[i];
      if (magnitude[i] >= magnitude[i - d] && magnitude[i] >= magnitude[i + d])
        peaks[i] = magnitude[i];
    }
  }
  return peaks;
}

std::vector<bool> hysteresis(const std::vector<int> &peaks) {
  int histogram[2048] = {}, count = 0;
  for (int peak : peaks) {
    if (peak == 0)
      continue;
    ++histogram[std::min(peak, 2047)];
    ++count;
  }
  int high = 0, target = count * 68 / 100;
  while (target > histogram[high])
    target -= histogram[high++];
  high = std::max(45, std::min(high, 200));
  int low = std::max(22, high * 40 / 100);
  std::vector<bool> edges(area);
  std::vector<int> queue;
  for (int i = 0; i < area; ++i) {
    if (peaks[i] >= high) {
      edges[i] = true;
      queue.push_back(i);
    }
  }
  for (size_t head = 0; head < queue.size(); ++head) {
    for (int offset : neighbors) {
      int next = queue[head] + offset;
      if (!edges[next] && peaks[next] >= low) {
        edges[next] = true;
        queue.push_back(next);
      }
    }
  }
  return edges;
}

Point coordinates(int index) { return {index % side, index / side}; }

bool fitsSegment(Point p, Point a, Point b) {
  double dx = b.x - a.x, dy = b.y - a.y;
  double len2 = dx * dx + dy * dy;
  if (len2 == 0.0) {
    double ex = p.x - a.x, ey = p.y - a.y;
    return ex * ex + ey * ey <= 1.0;
  }
  double t = ((p.x - a.x) * dx + (p.y - a.y) * dy) / len2;
  t = std::max(0.0, std::min(t, 1.0));
  double ex = p.x - a.x - t * dx, ey = p.y - a.y - t * dy;
  return ex * ex + ey * ey <= 1.0;
}

Pixel strokeColor(Pixel pixel) {
  int maximum = *std::max_element(pixel.begin(), pixel.end());
  if (!maximum)
    return {{145, 175, 200}};
  for (auto &channel : pixel)
    channel =
        maximum < 145 ? channel * 145 / maximum : channel + (255 - channel) / 8;
  return pixel;
}

void simplify(Cover &cover, const std::vector<int> &chain) {
  size_t start = 0;
  while (start < chain.size()) {
    Point a = coordinates(chain[start]);
    Pixel color = strokeColor(cover.pixels[chain[start]]);
    size_t end = start;
    while (end + 1 < chain.size()) {
      Pixel next = strokeColor(cover.pixels[chain[end + 1]]);
      int difference = 0;
      for (int c = 0; c < 3; ++c)
        difference += std::abs(color[c] - next[c]);
      if (difference > 55)
        break;
      Point b = coordinates(chain[end + 1]);
      size_t i = start + 1;
      while (i <= end && fitsSegment(coordinates(chain[i]), a, b))
        ++i;
      if (i <= end)
        break;
      ++end;
    }
    cover.segments.push_back(
        {a, coordinates(chain[end]), COLOR(color[0], color[1], color[2])});
    start = end + 1;
  }
}

void traceContours(Cover &cover) {
  auto edges = hysteresis(localMaxima(smooth(cover.pixels)));
  using Chain = std::vector<int>;
  std::vector<Chain> chains;
  for (int i = 0; i < area; ++i) {
    if (!edges[i])
      continue;
    chains.emplace_back();
    int current = i;
    while (current >= 0) {
      edges[current] = false;
      chains.back().push_back(current);
      int next = -1;
      for (int offset : neighbors) {
        if (edges[current + offset]) {
          next = current + offset;
          break;
        }
      }
      current = next;
    }
  }
  std::sort(chains.begin(), chains.end(),
            [](const Chain &a, const Chain &b) { return a.size() > b.size(); });
  for (const Chain &chain : chains)
    simplify(cover, chain);
}
}

Cover loadCover(const std::wstring &track) {
  Cover cover;
  cover.pixels = embeddedTagData(track, cover);
  if (cover.pixels.empty())
    cover.pixels = embeddedCover(track);
  size_t sep = track.find_last_of(L"\\/");
  std::wstring folder =
      (sep == std::wstring::npos) ? L"" : track.substr(0, sep + 1);
  for (auto name : {L"cover.jpg", L"cover.png", L"folder.jpg", L"folder.png",
                    L"front.jpg", L"front.png", L"cover.bmp"}) {
    if (!cover.pixels.empty())
      break;
    cover.pixels = readImage(folder + name);
  }
  if (!cover.pixels.empty()) {
    extractPalette(cover);
    traceContours(cover);
  }
  return cover;
}

void drawOriginal(const Cover &cover, Point origin) {
  for (int i = 0; i < area; ++i) {
    const Pixel &pixel = cover.pixels[i];
    putpixel(origin.x + i % side, origin.y + i / side,
             COLOR(pixel[0], pixel[1], pixel[2]));
  }
}

void drawContours(const Cover &cover, Point origin, size_t first, size_t end) {
  Matrix3 offset = translation(origin.x, origin.y);
  for (size_t i = first; i < end; ++i) {
    const Segment &segment = cover.segments[i];
    bresenham(transform(offset, segment.start.x, segment.start.y),
              transform(offset, segment.end.x, segment.end.y), segment.color);
  }
}
