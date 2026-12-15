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
  int w = std::max(1, int(std::lround(width * scale)));
  int h = std::max(1, int(std::lround(height * scale)));
  Image image(area, Pixel{{18, 26, 39}});
  for (int y = 0; y < h; ++y) {
    for (int x = 0; x < w; ++x) {
      int left = x * width / w, top = y * height / h;
      int right = ((x + 1) * width + w - 1) / w;
      int bottom = ((y + 1) * height + h - 1) / h;
      int sum[3] = {};
      for (int row = top; row < bottom; ++row)
        for (int col = left; col < right; ++col)
          for (int c = 0; c < 3; ++c)
            sum[c] += source[3 * (row * width + col) + c];
      Pixel &pixel = image[(y + (side - h) / 2) * side + x + (side - w) / 2];
      for (int c = 0; c < 3; ++c)
        pixel[c] = sum[c] / ((right - left) * (bottom - top));
    }
  }
  return image;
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
  if (!pixels)
    return {};
  return resize(pixels.get(), width, height);
}

Image embeddedCover(const std::wstring &track) {
  wchar_t module[MAX_PATH], folder[MAX_PATH], file[MAX_PATH];
  DWORD length = GetModuleFileNameW(nullptr, module, MAX_PATH);
  if (!length || length >= MAX_PATH)
    return {};
  std::wstring path(module);
  path = path.substr(0, path.find_last_of(L'\\') + 1) + L"ffmpeg.exe";
  if (GetFileAttributesW(path.c_str()) == INVALID_FILE_ATTRIBUTES)
    return {};
  length = GetTempPathW(MAX_PATH, folder);
  if (!length || length >= MAX_PATH ||
      !GetTempFileNameW(folder, L"aw", 0, file))
    return {};

  std::wstring command =
      L"ffmpeg -nostdin -loglevel error -y -i \"" + track +
      L"\" -map 0:v:0 -frames:v 1 -c:v png -f image2 -update 1 \"" + file +
      L"\"";
  STARTUPINFOW startup = {};
  startup.cb = sizeof(startup);
  PROCESS_INFORMATION process = {};
  Image image;
  if (CreateProcessW(path.c_str(), &command[0], nullptr, nullptr, FALSE,
                     CREATE_NO_WINDOW, nullptr, nullptr, &startup, &process)) {
    if (WaitForSingleObject(process.hProcess, 8000) == WAIT_OBJECT_0) {
      DWORD status;
      if (GetExitCodeProcess(process.hProcess, &status) && status == 0)
        image = readImage(file);
    } else {
      TerminateProcess(process.hProcess, 1);
      WaitForSingleObject(process.hProcess, 1000);
    }
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
  }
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
    ++histogram[peak];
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
  double t = ((p.x - a.x) * dx + (p.y - a.y) * dy) / (dx * dx + dy * dy);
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
  cover.pixels = embeddedCover(track);
  std::wstring folder = track.substr(0, track.find_last_of(L"\\/") + 1);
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
