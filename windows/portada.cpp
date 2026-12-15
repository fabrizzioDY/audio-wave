#define _USE_MATH_DEFINES
#include "portada.h"
#include "libs/graphics.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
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

Image embeddedTagCover(const std::wstring &track) {
  static const size_t maxTagBytes = 16u * 1024u * 1024u;
  FILE *file = _wfopen(track.c_str(), L"rb");
  if (!file)
    return {};

  unsigned char header[10] = {};
  size_t got = std::fread(header, 1, sizeof(header), file);
  Image result;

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
                frameSize > 6) {
              size_t end = pos + frameSize;
              unsigned char enc = tag[pos];
              size_t p = skipTextField(tag.data(), pos + 5, end, enc);
              if (p < end) {
                result = decodeMemoryImage(&tag[p], end - p);
                if (!result.empty())
                  break;
              }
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
            if (hdr[0] == 'A' && hdr[1] == 'P' && hdr[2] == 'I' &&
                hdr[3] == 'C') {
              size_t p = pos, end = pos + frameSize;
              if (ver == 4 && (frameFlags2 & 0x01) && p + 4 <= end)
                p += 4;
              if (p < end) {
                unsigned char enc = tag[p++];
                while (p < end && tag[p] != 0)
                  ++p;
                if (p < end)
                  ++p;
                if (p < end)
                  ++p;
                p = skipTextField(tag.data(), p, end, enc);
                if (p < end) {
                  result = decodeMemoryImage(&tag[p], end - p);
                  if (!result.empty())
                    break;
                }
              }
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
        if (type == 6 && len >= 32 && len <= maxTagBytes) {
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
              if (dataLen <= len - dataPos) {
                result = decodeMemoryImage(&block[dataPos], dataLen);
                if (!result.empty())
                  break;
              }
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
  cover.pixels = embeddedTagCover(track);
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
  if (!cover.pixels.empty())
    traceContours(cover);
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
