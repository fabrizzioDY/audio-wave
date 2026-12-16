#define _USE_MATH_DEFINES
#include "audio.h"
#include "interfaz.h"
#include "portada.h"
#include "primitivas.h"
#include "libs/graphics.h"

#include <commdlg.h>
#include <shellapi.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace {
const int width = GlassySurface::width;
const int height = GlassySurface::height;

enum ViewMode { VIEW_STUDIO = 0, VIEW_COMPARE = 1, VIEW_LYRICS = 2 };

HWND bgiWindow = nullptr;
HICON appIconBig = nullptr;
HICON appIconSmall = nullptr;
WNDPROC originalWndProc = nullptr;
CRITICAL_SECTION dropLock;
bool dropLockReady = false;
std::wstring pendingDrop;
std::atomic<int> pendingWheel(0);
std::atomic<bool> windowClosing(false);

BOOL CALLBACK findBgiWindowProc(HWND hwnd, LPARAM lParam) {
  DWORD pid = 0;
  GetWindowThreadProcessId(hwnd, &pid);
  if (pid != GetCurrentProcessId() || !IsWindowVisible(hwnd))
    return TRUE;
  char title[64] = {};
  GetWindowTextA(hwnd, title, sizeof(title));
  if (std::strcmp(title, "AudioWave") == 0) {
    *reinterpret_cast<HWND *>(lParam) = hwnd;
    return FALSE;
  }
  return TRUE;
}

LRESULT CALLBACK audioWaveWndProc(HWND hwnd, UINT msg, WPARAM wParam,
                                  LPARAM lParam) {
  switch (msg) {
  case WM_DROPFILES: {
    HDROP drop = reinterpret_cast<HDROP>(wParam);
    wchar_t dropped[4096] = {};
    if (DragQueryFileW(drop, 0, dropped,
                       sizeof(dropped) / sizeof(dropped[0])) > 0) {
      EnterCriticalSection(&dropLock);
      pendingDrop = dropped;
      LeaveCriticalSection(&dropLock);
    }
    DragFinish(drop);
    return 0;
  }
  case WM_MOUSEWHEEL: {
    int steps = GET_WHEEL_DELTA_WPARAM(wParam) / WHEEL_DELTA;
    if (steps != 0)
      pendingWheel.fetch_add(steps * 5, std::memory_order_relaxed);
    return 0;
  }
  case WM_CLOSE:
    windowClosing.store(true, std::memory_order_release);
    return 0;
  default:
    return CallWindowProcA(originalWndProc, hwnd, msg, wParam, lParam);
  }
}

void attachWindowHooks() {
  InitializeCriticalSection(&dropLock);
  dropLockReady = true;
  EnumWindows(findBgiWindowProc, reinterpret_cast<LPARAM>(&bgiWindow));
  if (bgiWindow) {
    HINSTANCE mod = GetModuleHandleA(nullptr);
    int bigW = GetSystemMetrics(SM_CXICON), bigH = GetSystemMetrics(SM_CYICON);
    int smW = GetSystemMetrics(SM_CXSMICON), smH = GetSystemMetrics(SM_CYSMICON);
    appIconBig = reinterpret_cast<HICON>(
        LoadImageA(mod, MAKEINTRESOURCEA(101), IMAGE_ICON, bigW, bigH,
                   LR_DEFAULTCOLOR));
    appIconSmall = reinterpret_cast<HICON>(
        LoadImageA(mod, MAKEINTRESOURCEA(101), IMAGE_ICON, smW, smH,
                   LR_DEFAULTCOLOR));
    if (!appIconBig) {
      appIconBig = reinterpret_cast<HICON>(
          LoadImageA(nullptr, "assets\\audiowave.ico", IMAGE_ICON, bigW, bigH,
                     LR_LOADFROMFILE));
    }
    if (!appIconSmall) {
      appIconSmall = reinterpret_cast<HICON>(
          LoadImageA(nullptr, "assets\\audiowave.ico", IMAGE_ICON, smW, smH,
                     LR_LOADFROMFILE));
    }
    if (appIconBig)
      SendMessageA(bgiWindow, WM_SETICON, ICON_BIG,
                   reinterpret_cast<LPARAM>(appIconBig));
    if (appIconSmall)
      SendMessageA(bgiWindow, WM_SETICON, ICON_SMALL,
                   reinterpret_cast<LPARAM>(appIconSmall));

    DragAcceptFiles(bgiWindow, TRUE);
    originalWndProc = reinterpret_cast<WNDPROC>(SetWindowLongPtrA(
        bgiWindow, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(audioWaveWndProc)));
  }
}

void detachWindowHooks() {
  if (bgiWindow && originalWndProc) {
    SetWindowLongPtrA(bgiWindow, GWLP_WNDPROC,
                      reinterpret_cast<LONG_PTR>(originalWndProc));
    originalWndProc = nullptr;
  }
  if (appIconBig) {
    DestroyIcon(appIconBig);
    appIconBig = nullptr;
  }
  if (appIconSmall) {
    DestroyIcon(appIconSmall);
    appIconSmall = nullptr;
  }
  if (dropLockReady) {
    DeleteCriticalSection(&dropLock);
    dropLockReady = false;
  }
}

std::wstring takeDroppedFile() {
  if (!dropLockReady)
    return {};
  EnterCriticalSection(&dropLock);
  std::wstring path;
  if (!pendingDrop.empty())
    path.swap(pendingDrop);
  LeaveCriticalSection(&dropLock);
  return path;
}

struct LayoutRects {
  Rect btnOpen = {178, 16, 98, 36};
  Rect topPill = {294, 16, 540, 36};
  Rect modeBar = {856, 15, 396, 38};
  Rect tabStudio = {860, 18, 128, 32};
  Rect tabCompare = {990, 18, 128, 32};
  Rect tabLyrics = {1120, 18, 128, 32};

  Rect leftPanel = {28, 66, 424, 532};
  Rect rightPanel = {472, 66, 780, 532};
  Rect fullPanel = {28, 66, 1224, 532};

  Rect studioContour = {498, 90, 300, 300};
  Rect studioSpectrum = {824, 210, 404, 180};
  Rect studioWave = {498, 412, 730, 166};

  Rect compareLeft = {164, 84, 276, 276};
  Rect compareRight = {840, 84, 276, 276};
  Rect compareWave = {56, 416, 706, 160};
  Rect compareSpectrum = {788, 416, 436, 160};

  Rect lyricsViewport = {506, 94, 712, 464};
  Rect lyricsWave = {52, 458, 376, 118};

  Rect playerBar = {28, 612, 1224, 92};
  Rect btnRestart = {526, 622, 40, 40};
  Rect btnBack5 = {572, 622, 40, 40};
  Rect btnPlay = {618, 620, 44, 44};
  Rect btnFwd5 = {668, 622, 40, 40};
  Rect btnCompareMini = {714, 622, 40, 40};

  Rect scrubberHit = {446, 670, 388, 28};
  Rect btnMute = {920, 638, 40, 40};
  Rect btnVolMinus = {962, 640, 32, 36};
  Rect volHit = {998, 642, 112, 32};
  Rect btnVolPlus = {1114, 640, 32, 36};
  Rect btnLyricsMini = {1194, 638, 40, 40};
};

struct LyricDisplayItem {
  float time;
  std::wstring text;
  bool backgroundVocal;
};

struct Player {
  Cover cover;
  std::wstring title = L"Elige una canción para comenzar";
  std::wstring artist = L"Arrastra MP3, WAV o FLAC a la ventana o pulsa O";
  std::wstring formatBadge = L"LISTO";
  std::wstring statusText = L"Arrastra una canción o pulsa O para abrir";

  ViewMode view = VIEW_STUDIO;
  ThemeColors currentTheme = defaultTheme();
  ThemeColors targetTheme = defaultTheme();

  std::vector<unsigned int> contourCanvas;
  size_t drawnSegments = 0;

  std::array<float, audio::bandCount> smoothBands = {};
  std::array<float, audio::bandCount> peakBands = {};

  float elapsed = 0.0f;
  float coverScale = 0.95f;
  float vinylAngle = 0.0f;
  float vinylSpeed = 0.0f;
  float modePillX = 860.0f;
  float scrubHover = 0.0f;
  float volHover = 0.0f;
  float lyricScrollY = 0.0f;
  bool lyricScrollInit = false;

  int hoveredLyric = -1;
  int activeBtn = -1;
  int savedVolume = 100;
  bool draggingVolume = false;
  bool draggingSeek = false;
  float dragSeekFraction = 0.0f;

  Player() : contourCanvas(size_t(Cover::size * Cover::size), 0x0D121Cu) {}
};

void resetContourCanvas(Player &player) {
  std::fill(player.contourCanvas.begin(), player.contourCanvas.end(),
            0x0D121Cu);
  player.drawnSegments = 0;
}

std::wstring uppercaseExt(const std::wstring &path) {
  size_t dot = path.find_last_of(L'.');
  if (dot == std::wstring::npos || dot + 1 >= path.size())
    return L"AUDIO";
  std::wstring ext = path.substr(dot + 1);
  for (wchar_t &c : ext)
    if (c >= L'a' && c <= L'z')
      c = wchar_t(c - L'a' + L'A');
  return ext;
}

std::wstring stripExtension(const std::wstring &name) {
  size_t dot = name.find_last_of(L'.');
  return (dot == std::wstring::npos || dot == 0) ? name : name.substr(0, dot);
}

std::wstring asciiToWide(const char *s) {
  std::wstring out;
  for (; *s; ++s)
    out.push_back((wchar_t)(unsigned char)*s);
  return out;
}

std::wstring formatTime(int secs) {
  if (secs < 0)
    secs = 0;
  char buf[32];
  std::snprintf(buf, sizeof(buf), "%02d:%02d", secs / 60, secs % 60);
  return asciiToWide(buf);
}

std::wstring formatWithCommas(size_t value) {
  char buf[32];
  std::snprintf(buf, sizeof(buf), "%u", (unsigned)value);
  std::string raw(buf);
  std::wstring out;
  size_t len = raw.size();
  for (size_t i = 0; i < len; ++i) {
    if (i > 0 && (len - i) % 3 == 0)
      out.push_back(L',');
    out.push_back((wchar_t)raw[i]);
  }
  return out;
}

void openTrack(Player &player, const std::wstring &path) {
  if (!audio::open(path)) {
    player.statusText = L"No se pudo reproducir el archivo seleccionado";
    return;
  }
  size_t sep = path.find_last_of(L"\\/");
  std::wstring fileName =
      (sep == std::wstring::npos) ? path : path.substr(sep + 1);

  player.cover = loadCover(path);
  resetContourCanvas(player);
  player.lyricScrollInit = false;
  player.formatBadge = uppercaseExt(path);

  player.title =
      player.cover.title.empty() ? stripExtension(fileName) : player.cover.title;
  if (!player.cover.artist.empty()) {
    player.artist = player.cover.artist;
  } else if (!player.cover.pixels.empty()) {
    player.artist = player.formatBadge + L" · Portada detectada";
  } else {
    player.artist = player.formatBadge + L" · Sin portada (coloca cover.jpg)";
  }

  player.targetTheme = player.cover.hasPalette ? themeFromCover(player.cover)
                                               : defaultTheme();
  if (player.cover.pixels.empty()) {
    player.statusText =
        player.formatBadge + L" · Sin portada · Coloca cover.jpg junto al audio";
  } else if (player.cover.segments.empty()) {
    player.statusText =
        player.formatBadge + L" · Portada cargada sin contornos detectados";
  } else {
    player.statusText = player.formatBadge + L" · Sobel + Bresenham · " +
                        formatWithCommas(player.cover.segments.size()) +
                        L" trazos";
  }
}

void chooseTrack(Player &player) {
  wchar_t path[4096] = {};
  OPENFILENAMEW dialog = {};
  dialog.lStructSize = sizeof(dialog);
  dialog.hwndOwner = bgiWindow ? bgiWindow : GetForegroundWindow();
  dialog.lpstrTitle = L"AudioWave: abrir canción";
  dialog.lpstrFilter = L"Audio (MP3, WAV, FLAC)\0*.mp3;*.wav;*.flac\0";
  dialog.lpstrFile = path;
  dialog.nMaxFile = sizeof(path) / sizeof(path[0]);
  dialog.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;
  bool chosen = GetOpenFileNameW(&dialog) != 0;
  clearmouseclick(WM_LBUTTONDOWN);
  clearmouseclick(WM_LBUTTONUP);
  player.draggingVolume = false;
  player.draggingSeek = false;
  if (chosen)
    openTrack(player, path);
}

void toggleMute(Player &player) {
  if (audio::volume() > 0) {
    player.savedVolume = audio::volume();
    audio::setVolume(0);
  } else {
    audio::setVolume(player.savedVolume > 0 ? player.savedVolume : 80);
  }
}

std::vector<LyricDisplayItem> buildDisplayLyrics(const Player &player) {
  std::vector<LyricDisplayItem> items;
  float dur = audio::duration() > 0.0f ? audio::duration() : 180.0f;
  if (!player.cover.lyrics.empty()) {
    bool hasTimed = player.cover.lyrics.front().time >= 0.0f;
    size_t n = player.cover.lyrics.size();
    for (size_t i = 0; i < n; ++i) {
      float t = hasTimed ? player.cover.lyrics[i].time
                         : (n > 1 ? dur * float(i) / float(n) : 0.0f);
      items.push_back(
          {t, player.cover.lyrics[i].text, player.cover.lyrics[i].backgroundVocal});
    }
    return items;
  }

  // Fallback interactive GlassyFlow chapters synced to track & contour progress
  items.push_back({0.0f, L"Inicio de reproducción y análisis PCM", false});
  items.push_back({dur * 0.14f, L"Suavizado Gaussiano 3×3 por canal RGB", false});
  items.push_back(
      {dur * 0.28f, L"(Gradientes Sobel multicanal activos)", true});
  items.push_back(
      {dur * 0.42f, L"Supresión de no máximos e histéresis Canny", false});
  items.push_back(
      {dur * 0.58f, L"Trazado progresivo de contornos con Bresenham", false});
  items.push_back(
      {dur * 0.74f, L"(Onda DDA reflejada con matriz homogénea RefX)", true});
  items.push_back(
      {dur * 0.88f, L"Reconstrucción geométrica completada al 100%", false});
  return items;
}

int findActiveLyric(const std::vector<LyricDisplayItem> &items, float sec) {
  int active = 0;
  for (size_t i = 0; i < items.size(); ++i) {
    if (sec + 0.08f >= items[i].time)
      active = (int)i;
  }
  return active;
}

bool handleKeyboard(Player &player) {
  while (kbhit()) {
    int key = getch();
    if (key == 0 || key == 224) {
      int arrow = getch();
      if (arrow == KEY_UP)
        audio::setVolume(audio::volume() + 5);
      else if (arrow == KEY_DOWN)
        audio::setVolume(audio::volume() - 5);
      else if (arrow == KEY_LEFT)
        audio::seekSeconds(audio::position() - 5.0f);
      else if (arrow == KEY_RIGHT)
        audio::seekSeconds(audio::position() + 5.0f);
      continue;
    }
    switch (key) {
    case 27:
      return false;
    case 'o':
    case 'O':
      chooseTrack(player);
      break;
    case 'v':
    case 'V':
      player.view = (player.view == VIEW_COMPARE) ? VIEW_STUDIO : VIEW_COMPARE;
      break;
    case 'l':
    case 'L':
      player.view = (player.view == VIEW_LYRICS) ? VIEW_STUDIO : VIEW_LYRICS;
      break;
    case 'm':
    case 'M':
      toggleMute(player);
      break;
    case 'r':
    case 'R':
      audio::restart();
      resetContourCanvas(player);
      break;
    case ' ':
      audio::togglePlayback();
      break;
    case '+':
    case '=':
      audio::setVolume(audio::volume() + 5);
      break;
    case '-':
      audio::setVolume(audio::volume() - 5);
      break;
    }
  }
  return true;
}

void handleMouse(Player &player, const LayoutRects &ui,
                 const std::vector<LyricDisplayItem> &lyrics) {
  int mx = mousex(), my = mousey();
  bool lDown = (GetAsyncKeyState(VK_LBUTTON) & 0x8000) != 0;
  bool startedSeekThisFrame = false;

  // Hover detection for interactive GlassyFlow lyrics
  player.hoveredLyric = -1;
  if (player.view == VIEW_LYRICS && ui.lyricsViewport.contains(mx, my)) {
    const int spacing = 58;
    int baseY = ui.lyricsViewport.y + ui.lyricsViewport.h / 2 - 26;
    for (size_t i = 0; i < lyrics.size(); ++i) {
      int ly = baseY + int(i) * spacing - (int)round(player.lyricScrollY);
      if (my >= ly && my < ly + 48) {
        player.hoveredLyric = (int)i;
        break;
      }
    }
  }

  if (ismouseclick(WM_LBUTTONDOWN)) {
    int x, y;
    getmouseclick(WM_LBUTTONDOWN, x, y);
    if (ui.btnOpen.contains(x, y) || ui.topPill.contains(x, y)) {
      chooseTrack(player);
    } else if (ui.tabStudio.contains(x, y)) {
      player.view = VIEW_STUDIO;
    } else if (ui.tabCompare.contains(x, y)) {
      player.view = VIEW_COMPARE;
    } else if (ui.tabLyrics.contains(x, y)) {
      player.view = VIEW_LYRICS;
    } else if (ui.btnPlay.contains(x, y)) {
      if (audio::hasTrack())
        audio::togglePlayback();
      else
        chooseTrack(player);
    } else if (ui.btnRestart.contains(x, y)) {
      audio::restart();
      resetContourCanvas(player);
    } else if (ui.btnBack5.contains(x, y)) {
      audio::seekSeconds(audio::position() - 5.0f);
    } else if (ui.btnFwd5.contains(x, y)) {
      audio::seekSeconds(audio::position() + 5.0f);
    } else if (ui.btnCompareMini.contains(x, y)) {
      player.view = (player.view == VIEW_COMPARE) ? VIEW_STUDIO : VIEW_COMPARE;
    } else if (ui.btnLyricsMini.contains(x, y)) {
      player.view = (player.view == VIEW_LYRICS) ? VIEW_STUDIO : VIEW_LYRICS;
    } else if (ui.scrubberHit.contains(x, y) && audio::duration() > 0.0f) {
      player.draggingSeek = true;
      player.dragSeekFraction =
          std::max(0.0f, std::min(0.999f, float(x - 450) / 380.0f));
      startedSeekThisFrame = true;
    } else if (ui.btnMute.contains(x, y)) {
      toggleMute(player);
    } else if (ui.btnVolMinus.contains(x, y)) {
      audio::setVolume(audio::volume() - 5);
    } else if (ui.btnVolPlus.contains(x, y)) {
      audio::setVolume(audio::volume() + 5);
    } else if (ui.volHit.contains(x, y)) {
      player.draggingVolume = true;
      audio::setVolume((int)round(float(x - 1002) * 100.0f / 104.0f));
    } else if (player.view == VIEW_LYRICS && player.hoveredLyric >= 0 &&
               (size_t)player.hoveredLyric < lyrics.size() &&
               audio::duration() > 0.0f) {
      audio::seekSeconds(lyrics[(size_t)player.hoveredLyric].time);
    }
  }

  bool released = false;
  if (ismouseclick(WM_LBUTTONUP)) {
    clearmouseclick(WM_LBUTTONUP);
    released = true;
  }

  if (player.draggingVolume) {
    if (released || !lDown)
      player.draggingVolume = false;
    else
      audio::setVolume((int)round(float(mx - 1002) * 100.0f / 104.0f));
  }

  if (player.draggingSeek) {
    if (audio::duration() <= 0.0f) {
      player.draggingSeek = false;
    } else if (released || !lDown) {
      if (!startedSeekThisFrame) {
        player.dragSeekFraction =
            std::max(0.0f, std::min(0.999f, float(mx - 450) / 380.0f));
      }
      audio::seek(player.dragSeekFraction);
      player.draggingSeek = false;
    } else {
      player.dragSeekFraction =
          std::max(0.0f, std::min(0.999f, float(mx - 450) / 380.0f));
    }
  }
}

void drawThickLine(Point a, Point b, int color) {
  bresenham(a, b, color);
  bresenham({a.x + 1, a.y}, {b.x + 1, b.y}, color);
  bresenham({a.x, a.y + 1}, {b.x, b.y + 1}, color);
}

void drawVinylDisc(GlassySurface &surf, Point center, int radius, float angle,
                   const ThemeColors &theme) {
  // Soft shadow behind vinyl
  surf.drawSoftCircle(float(center.x), float(center.y + 8), float(radius + 6),
                      2, 4, 10, 120);
  // Vinyl dark body
  surf.drawSoftCircle(float(center.x), float(center.y), float(radius), 14, 16,
                      22, 245);
  surf.drawSoftCircle(float(center.x), float(center.y), float(radius - 2), 20,
                      23, 31, 255);

  bindCanvas(surf.pixels.data(), width, height);
  // Concentric grooves using midpointCircle
  setCanvasAlpha(42);
  int grooveCol = COLOR(255, 255, 255);
  for (int r = radius - 8; r > radius * 42 / 100; r -= 7)
    midpointCircle(center, r, grooveCol);

  // Outer specular rim
  setCanvasAlpha(95);
  midpointCircle(center, radius - 1, COLOR(255, 255, 255));

  // Elliptical vinyl light sheen using midpointEllipse (primitivas.md)
  setCanvasAlpha(38);
  midpointEllipse(center, radius - 12, radius / 3, toBgiColor(theme.accent));
  midpointEllipse(center, radius / 3, radius - 12, COLOR(255, 255, 255));

  // Rotating groove/label markers via 3x3 pivotRotation matrix (primitivas.md)
  Matrix3 rot = pivotRotation(center.x, center.y, angle);
  int innerR = radius * 38 / 100;
  int outerR = radius - 12;
  int accentCol = toBgiColor(theme.accent);
  int accent2Col = toBgiColor(theme.accent2);

  for (int i = 0; i < 6; ++i) {
    double rad = i * (M_PI / 3.0);
    double ca = std::cos(rad), sa = std::sin(rad);
    Point p0 = transform(rot, center.x + innerR * ca, center.y + innerR * sa);
    Point p1 = transform(rot, center.x + outerR * ca, center.y + outerR * sa);
    setCanvasAlpha(i % 2 == 0 ? 115 : 55);
    bresenham(p0, p1, i % 2 == 0 ? accentCol : COLOR(255, 255, 255));
  }

  // Center dynamic label + spindle hole
  Pixel acc = toPixel(theme.accent);
  Pixel acc2 = toPixel(theme.accent2);
  surf.drawSoftCircle(float(center.x), float(center.y), float(innerR), acc[0],
                      acc[1], acc[2], 215);
  surf.drawSoftCircle(float(center.x), float(center.y), float(innerR - 6),
                      acc2[0], acc2[1], acc2[2], 145);
  // Rotating indicator tick on the vinyl label
  Point l0 = transform(rot, center.x + 8, center.y);
  Point l1 = transform(rot, center.x + innerR - 5, center.y);
  setCanvasAlpha(230);
  bresenham(l0, l1, COLOR(255, 255, 255));
  midpointCircle(center, innerR, accent2Col);
  setCanvasAlpha(255);

  surf.drawSoftCircle(float(center.x), float(center.y),
                      float(std::max(5, radius / 12)), 10, 12, 18, 255);
  midpointCircle(center, std::max(5, radius / 12), COLOR(220, 228, 236));
}

void drawEmptyArtwork(GlassySurface &surf, Point center, int sideLen,
                      double scale, float timeSec, const ThemeColors &theme) {
  int sz = (int)round(sideLen * scale);
  Rect r = {center.x - sz / 2, center.y - sz / 2, sz, sz};
  GlassStyle st;
  st.radius = 16;
  st.frostAlpha = 22;
  st.darkAlpha = 130;
  st.borderTopAlpha = 60;
  st.borderBottomAlpha = 22;
  st.shadowOffsetY = 10;
  st.shadowSpread = 18;
  st.accentGlow = true;
  surf.drawGlassPanel(r, st, theme);

  bindCanvas(surf.pixels.data(), width, height);
  int acc = toBgiColor(theme.accent);
  int acc2 = toBgiColor(theme.accent2);
  // Concentric sonic rings + miniature animated DDA wave emblem
  setCanvasAlpha(75);
  midpointCircle(center, sz * 34 / 100, acc);
  setCanvasAlpha(45);
  midpointEllipse(center, sz * 38 / 100, sz * 18 / 100, acc2);
  setCanvasAlpha(210);
  int wHalf = sz * 26 / 100;
  Point prev = {center.x - wHalf, center.y};
  for (int i = 0; i <= 48; ++i) {
    double u = double(i) / 48.0;
    double env = std::sin(u * M_PI);
    double y = center.y -
               env * std::sin(u * 4.0 * M_PI + timeSec * 2.4) * (sz * 0.16);
    Point cur = {center.x - wHalf + (int)round(u * 2.0 * wHalf), (int)round(y)};
    if (i > 0)
      dda(prev, cur, acc);
    prev = cur;
  }
  setCanvasAlpha(255);
}

void drawMirroredWaveform(GlassySurface &surf, Rect area, float timeSec,
                          const ThemeColors &theme) {
  int midY = area.y + area.h / 2 + 6;
  int x0 = area.x + 12;
  int waveW = area.w - 24;
  float amp = float(area.h) * 0.34f;

  bindCanvas(surf.pixels.data(), width, height);
  // Subtle horizon axis via Bresenham
  setCanvasAlpha(42);
  bresenham({x0, midY}, {x0 + waveW, midY}, COLOR(255, 255, 255));

  auto samples = audio::waveform();
  bool active = audio::playing();
  size_t n = samples.size();
  int acc = toBgiColor(theme.accent);
  int acc2 = toBgiColor(theme.accent2);

  // Upper primary wave using 3x3 translation * scaling + DDA
  Matrix3 upperM = multiply(translation(x0, midY),
                            scaling(double(waveW) / double(n - 1), -amp));
  // Lower mirrored reflection using 3x3 translation * reflectionX * scaling + DDA
  Matrix3 lowerM = multiply(
      translation(x0, midY + 2),
      multiply(reflectionX(),
               scaling(double(waveW) / double(n - 1), -amp * 0.58)));

  Point prevU = {x0, midY};
  Point prevL = {x0, midY + 2};
  for (size_t i = 0; i < n; i += 2) {
    float v = samples[i];
    if (!active) {
      double u = double(i) / double(n - 1);
      v = float(0.08 * std::sin(u * 6.0 * M_PI + timeSec * 1.6) *
                std::sin(u * M_PI));
    }
    v = std::max(-1.0f, std::min(1.0f, v));
    float upperV = std::fabs(v) * 0.55f + v * 0.45f;
    Point curU = transform(upperM, double(i), upperV);
    Point curL = transform(lowerM, double(i), upperV);
    if (i > 0) {
      // Soft halo pass
      setCanvasAlpha(65);
      dda({prevU.x, prevU.y - 1}, {curU.x, curU.y - 1}, acc);
      // Primary crisp DDA wave
      setCanvasAlpha(240);
      dda(prevU, curU, acc);
      // Attenuated vertical RefX reflection
      setCanvasAlpha(88);
      dda(prevL, curL, acc2);
    }
    prevU = curU;
    prevL = curL;
  }
  setCanvasAlpha(255);
}

void drawSpectrumBars(GlassySurface &surf, Rect area, const Player &player,
                      const ThemeColors &theme) {
  bindCanvas(surf.pixels.data(), width, height);
  int n = (int)audio::bandCount;
  int gap = 4;
  int barW = std::max(5, (area.w - gap * (n - 1)) / n);
  int totalW = barW * n + gap * (n - 1);
  int startX = area.x + (area.w - totalW) / 2;
  int baseY = area.y + area.h - 4;
  int maxH = area.h - 14;

  for (int i = 0; i < n; ++i) {
    float t = float(i) / float(std::max(1, n - 1));
    ColorF col = {theme.accent.r + (theme.accent2.r - theme.accent.r) * t,
                  theme.accent.g + (theme.accent2.g - theme.accent.g) * t,
                  theme.accent.b + (theme.accent2.b - theme.accent.b) * t};
    int bgiCol = toBgiColor(col);
    int x = startX + i * (barW + gap);
    int h = std::max(3, (int)round(player.smoothBands[(size_t)i] * maxH));
    int topY = baseY - h;

    // Subtle track slot behind bar
    setCanvasAlpha(12);
    scanLine({{x, area.y + 8}, {x + barW, area.y + 8}, {x + barW, baseY},
              {x, baseY}},
             COLOR(255, 255, 255));

    // Reactive audio bar filled via Scan Line (primitivas.md)
    setCanvasAlpha(215);
    scanLine({{x, topY}, {x + barW, topY}, {x + barW, baseY}, {x, baseY}},
             bgiCol);

    // Floating bright peak cap
    int peakH = std::max(h, (int)round(player.peakBands[(size_t)i] * maxH));
    int peakY = baseY - peakH - 3;
    if (peakY >= area.y + 4) {
      setCanvasAlpha(220);
      bresenham({x, peakY}, {x + barW, peakY}, COLOR(255, 255, 255));
      bresenham({x, peakY + 1}, {x + barW, peakY + 1}, bgiCol);
    }
  }
  setCanvasAlpha(255);
}

void drawProgressiveContours(GlassySurface &surf, Player &player, Rect dest,
                             float progress, const ThemeColors &theme) {
  size_t total = player.cover.segments.size();
  size_t target = (size_t)round(double(total) * double(progress));
  if (target > total)
    target = total;
  if (target < player.drawnSegments)
    resetContourCanvas(player);

  if (target > player.drawnSegments && !player.cover.segments.empty()) {
    bindCanvas(player.contourCanvas.data(), Cover::size, Cover::size);
    setCanvasAlpha(255);
    for (size_t i = player.drawnSegments; i < target; ++i) {
      const Segment &seg = player.cover.segments[i];
      bresenham(seg.start, seg.end, seg.color);
    }
    player.drawnSegments = target;
  }

  // Blit cached contour canvas with rounded corners onto main Glassy surface
  surf.drawContourBuffer(player.contourCanvas.data(), Cover::size, dest, 14,
                         theme);

  // Laser trace glow on most recent Bresenham segments + bright tip halo
  if (target > 0 && !player.cover.segments.empty()) {
    bindCanvas(surf.pixels.data(), width, height);
    double sx = double(dest.w) / double(Cover::size);
    double sy = double(dest.h) / double(Cover::size);
    Matrix3 offset = multiply(translation(dest.x, dest.y), scaling(sx, sy));
    size_t trail = std::min<size_t>(target, 18);
    int accCol = toBgiColor(theme.accent);
    for (size_t k = 0; k < trail; ++k) {
      const Segment &seg = player.cover.segments[target - trail + k];
      float frac = float(k + 1) / float(trail);
      Point a = transform(offset, seg.start.x, seg.start.y);
      Point b = transform(offset, seg.end.x, seg.end.y);
      setCanvasAlpha(int(65 + frac * 175));
      bresenham(a, b, frac > 0.72f ? COLOR(255, 255, 255) : accCol);
    }
    if (target < total && audio::playing()) {
      const Segment &head = player.cover.segments[target - 1];
      Point tip = transform(offset, head.end.x, head.end.y);
      Pixel acc = toPixel(theme.accent);
      surf.drawSoftCircle(float(tip.x), float(tip.y), 9.0f, acc[0], acc[1],
                          acc[2], 70);
      surf.drawSoftCircle(float(tip.x), float(tip.y), 4.5f, 255, 255, 255, 210);
      setCanvasAlpha(220);
      midpointCircle(tip, 5, accCol);
    }
    setCanvasAlpha(255);
  }
}

void drawTransportIcons(GlassySurface &surf, const Player &player,
                        const LayoutRects &ui, int mx, int my, bool lDown,
                        const ThemeColors &theme) {
  bindCanvas(surf.pixels.data(), width, height);
  int white = COLOR(242, 246, 252);
  int muted = COLOR(180, 192, 208);
  int acc = toBgiColor(theme.accent);

  auto drawCircleHover = [&](Rect r, bool activeState) {
    bool hov = r.contains(mx, my);
    float sc = (hov && lDown) ? 0.94f : 1.0f;
    float rad = (r.w * 0.45f) * sc;
    float cx = r.x + r.w * 0.5f, cy = r.y + r.h * 0.5f;
    if (hov)
      surf.drawSoftCircle(cx, cy, rad, 255, 255, 255, 26);
    else if (activeState) {
      Pixel ap = toPixel(theme.accent);
      surf.drawSoftCircle(cx, cy, rad, ap[0], ap[1], ap[2], 42);
    }
  };

  // Restart |<
  drawCircleHover(ui.btnRestart, false);
  {
    int cx = ui.btnRestart.x + ui.btnRestart.w / 2;
    int cy = ui.btnRestart.y + ui.btnRestart.h / 2;
    int col = ui.btnRestart.contains(mx, my) ? white : muted;
    setCanvasAlpha(235);
    scanLine({{cx - 7, cy - 6}, {cx - 5, cy - 6}, {cx - 5, cy + 6},
              {cx - 7, cy + 6}},
             col);
    scanLine({{cx - 4, cy}, {cx + 6, cy - 6}, {cx + 6, cy + 6}}, col);
  }

  // Back -5s <<
  drawCircleHover(ui.btnBack5, false);
  {
    int cx = ui.btnBack5.x + ui.btnBack5.w / 2;
    int cy = ui.btnBack5.y + ui.btnBack5.h / 2;
    int col = ui.btnBack5.contains(mx, my) ? white : muted;
    setCanvasAlpha(235);
    scanLine({{cx - 8, cy}, {cx - 1, cy - 5}, {cx - 1, cy + 5}}, col);
    scanLine({{cx, cy}, {cx + 7, cy - 5}, {cx + 7, cy + 5}}, col);
  }

  // Play / Pause prominent circular button (scale 0.96 on press)
  {
    bool hov = ui.btnPlay.contains(mx, my);
    float sc = (hov && lDown) ? 0.96f : (hov ? 1.04f : 1.0f);
    float cx = ui.btnPlay.x + ui.btnPlay.w * 0.5f;
    float cy = ui.btnPlay.y + ui.btnPlay.h * 0.5f;
    Pixel ap = toPixel(theme.accent);
    surf.drawSoftCircle(cx, cy, 25.0f * sc, ap[0], ap[1], ap[2], hov ? 85 : 48);
    surf.drawSoftCircle(cx, cy, 20.5f * sc, 255, 255, 255, 255);
    setCanvasAlpha(255);
    int darkIcon = COLOR(14, 18, 28);
    int icx = (int)round(cx), icy = (int)round(cy);
    midpointCircle({icx, icy}, (int)round(21.0f * sc), acc);
    if (audio::playing()) {
      scanLine({{icx - 6, icy - 7}, {icx - 2, icy - 7}, {icx - 2, icy + 8},
                {icx - 6, icy + 8}},
               darkIcon);
      scanLine({{icx + 2, icy - 7}, {icx + 6, icy - 7}, {icx + 6, icy + 8},
                {icx + 2, icy + 8}},
               darkIcon);
    } else {
      // Optically centered play triangle (+2px X offset per craft principles)
      scanLine({{icx - 5, icy - 8}, {icx - 5, icy + 8}, {icx + 9, icy}},
               darkIcon);
    }
  }

  // Forward +5s >>
  drawCircleHover(ui.btnFwd5, false);
  {
    int cx = ui.btnFwd5.x + ui.btnFwd5.w / 2;
    int cy = ui.btnFwd5.y + ui.btnFwd5.h / 2;
    int col = ui.btnFwd5.contains(mx, my) ? white : muted;
    setCanvasAlpha(235);
    scanLine({{cx - 7, cy - 5}, {cx - 7, cy + 5}, {cx, cy}}, col);
    scanLine({{cx + 1, cy - 5}, {cx + 1, cy + 5}, {cx + 8, cy}}, col);
  }

  // Compare toggle icon (dual split panes)
  drawCircleHover(ui.btnCompareMini, player.view == VIEW_COMPARE);
  {
    int cx = ui.btnCompareMini.x + ui.btnCompareMini.w / 2;
    int cy = ui.btnCompareMini.y + ui.btnCompareMini.h / 2;
    int col = (player.view == VIEW_COMPARE)
                  ? acc
                  : (ui.btnCompareMini.contains(mx, my) ? white : muted);
    setCanvasAlpha(235);
    bresenham({cx - 8, cy - 6}, {cx + 8, cy - 6}, col);
    bresenham({cx + 8, cy - 6}, {cx + 8, cy + 6}, col);
    bresenham({cx + 8, cy + 6}, {cx - 8, cy + 6}, col);
    bresenham({cx - 8, cy + 6}, {cx - 8, cy - 6}, col);
    bresenham({cx, cy - 6}, {cx, cy + 6}, col);
    if (player.view == VIEW_COMPARE)
      scanLine({{cx - 7, cy - 5}, {cx - 1, cy - 5}, {cx - 1, cy + 5},
                {cx - 7, cy + 5}},
               col);
  }

  // Speaker / Mute icon
  drawCircleHover(ui.btnMute, audio::volume() == 0);
  {
    int cx = ui.btnMute.x + ui.btnMute.w / 2;
    int cy = ui.btnMute.y + ui.btnMute.h / 2;
    int vol = audio::volume();
    int col = vol == 0 ? acc : (ui.btnMute.contains(mx, my) ? white : muted);
    setCanvasAlpha(235);
    scanLine({{cx - 9, cy - 3}, {cx - 5, cy - 3}, {cx - 5, cy + 4},
              {cx - 9, cy + 4}},
             col);
    scanLine({{cx - 5, cy - 3}, {cx, cy - 7}, {cx, cy + 8}, {cx - 5, cy + 4}},
             col);
    if (vol == 0) {
      drawThickLine({cx + 3, cy - 4}, {cx + 9, cy + 4}, col);
      drawThickLine({cx + 9, cy - 4}, {cx + 3, cy + 4}, col);
    } else {
      bresenham({cx + 4, cy - 3}, {cx + 5, cy}, col);
      bresenham({cx + 5, cy}, {cx + 4, cy + 3}, col);
      if (vol >= 45) {
        bresenham({cx + 7, cy - 6}, {cx + 9, cy}, col);
        bresenham({cx + 9, cy}, {cx + 7, cy + 6}, col);
      }
    }
  }

  // Lyrics toggle icon (3 crisp horizontal bars)
  drawCircleHover(ui.btnLyricsMini, player.view == VIEW_LYRICS);
  {
    int cx = ui.btnLyricsMini.x + ui.btnLyricsMini.w / 2;
    int cy = ui.btnLyricsMini.y + ui.btnLyricsMini.h / 2;
    int col = (player.view == VIEW_LYRICS)
                  ? acc
                  : (ui.btnLyricsMini.contains(mx, my) ? white : muted);
    setCanvasAlpha(235);
    drawThickLine({cx - 8, cy - 5}, {cx + 8, cy - 5}, col);
    drawThickLine({cx - 8, cy}, {cx + 5, cy}, col);
    drawThickLine({cx - 8, cy + 5}, {cx + 2, cy + 5}, col);
  }
  setCanvasAlpha(255);
}

void renderFrame(GlassySurface &surf, Player &player, const LayoutRects &ui,
                 const std::vector<LyricDisplayItem> &lyrics, float dt) {
  int mx = mousex(), my = mousey();
  bool lDown = (GetAsyncKeyState(VK_LBUTTON) & 0x8000) != 0;

  // Update smooth exponential springs (interruptible, dt-driven)
  player.elapsed += dt;
  float themeAlpha = 1.0f - std::exp(-5.0f * dt);
  lerpTheme(player.currentTheme, player.targetTheme, themeAlpha);

  bool isPlaying = audio::playing();
  float targetCoverScale = isPlaying ? 1.0f : 0.95f;
  player.coverScale +=
      (targetCoverScale - player.coverScale) * (1.0f - std::exp(-11.0f * dt));

  float targetVinylSpeed = isPlaying ? 52.0f : 0.0f;
  player.vinylSpeed +=
      (targetVinylSpeed - player.vinylSpeed) * (1.0f - std::exp(-6.5f * dt));
  player.vinylAngle = std::fmod(player.vinylAngle + player.vinylSpeed * dt, 360.0f);

  float targetPillX = (player.view == VIEW_STUDIO)
                          ? float(ui.tabStudio.x)
                          : (player.view == VIEW_COMPARE
                                 ? float(ui.tabCompare.x)
                                 : float(ui.tabLyrics.x));
  player.modePillX +=
      (targetPillX - player.modePillX) * (1.0f - std::exp(-16.0f * dt));

  float targetScrubHov =
      (ui.scrubberHit.contains(mx, my) || player.draggingSeek) ? 1.0f : 0.0f;
  player.scrubHover +=
      (targetScrubHov - player.scrubHover) * (1.0f - std::exp(-16.0f * dt));

  float targetVolHov =
      (ui.volHit.contains(mx, my) || player.draggingVolume) ? 1.0f : 0.0f;
  player.volHover +=
      (targetVolHov - player.volHover) * (1.0f - std::exp(-16.0f * dt));

  // Audio spectrum smoothing
  auto rawSpec = audio::spectrum();
  float bassEnergy = 0.0f;
  float attack = 1.0f - std::exp(-22.0f * dt);
  float decay = 1.0f - std::exp(-7.5f * dt);
  float peakDecay = 0.35f * dt;
  for (size_t i = 0; i < audio::bandCount; ++i) {
    float target = rawSpec[i];
    float k = target > player.smoothBands[i] ? attack : decay;
    player.smoothBands[i] += (target - player.smoothBands[i]) * k;
    if (player.smoothBands[i] > player.peakBands[i])
      player.peakBands[i] = player.smoothBands[i];
    else
      player.peakBands[i] = std::max(0.0f, player.peakBands[i] - peakDecay);
    if (i < 5)
      bassEnergy += player.smoothBands[i];
  }
  bassEnergy /= 5.0f;

  // Timing & progress
  float dur = audio::duration();
  float sec = player.draggingSeek && dur > 0.0f
                  ? player.dragSeekFraction * dur
                  : audio::position();
  float progress = std::max(
      0.0f, std::min(1.0f, sec / (dur > 0.0f ? dur : 180.0f)));

  // GlassyFlow lyric scroll spring
  int activeLyric = findActiveLyric(lyrics, sec);
  const int lyricSpacing = 58;
  float targetScrollY = float(activeLyric * lyricSpacing);
  if (!player.lyricScrollInit) {
    player.lyricScrollY = targetScrollY;
    player.lyricScrollInit = true;
  } else {
    player.lyricScrollY +=
        (targetScrollY - player.lyricScrollY) * (1.0f - std::exp(-9.0f * dt));
  }

  const ThemeColors &theme = player.currentTheme;
  Pixel accPx = toPixel(theme.accent);
  Pixel acc2Px = toPixel(theme.accent2);

  // LAYER 0 + LAYER 1: Dynamic ambient shader + dark contrast overlay + frosted grid
  Rect coverHint = (player.view == VIEW_COMPARE) ? ui.compareLeft
                                                 : Rect{80, 108, 256, 256};
  surf.renderAmbientBackground(theme, player.elapsed, bassEnergy, &player.cover,
                               coverHint);

  // LAYER 4 (Top Custom Integrated Bar)
  // Brand wave emblem
  bindCanvas(surf.pixels.data(), width, height);
  setCanvasAlpha(245);
  int brandBarH[4] = {10, 18, 14, 8};
  for (int i = 0; i < 4; ++i) {
    int bh = brandBarH[i] +
             int(player.smoothBands[(size_t)(i * 3 + 1)] * 8.0f);
    int bx = 30 + i * 6;
    int by = 34 - bh / 2;
    scanLine({{bx, by}, {bx + 3, by}, {bx + 3, by + bh}, {bx, by + bh}},
             toBgiColor(theme.accent));
  }
  setCanvasAlpha(255);

  // Open pill button
  {
    bool hov = ui.btnOpen.contains(mx, my);
    Rect r = ui.btnOpen;
    if (hov && lDown)
      r = {r.x + 2, r.y + 1, r.w - 4, r.h - 2};
    surf.drawRoundedFill(r, 18, accPx[0], accPx[1], accPx[2], hov ? 85 : 52);
    surf.drawRoundedBorder(r, 18, 255, 255, 255, hov ? 95 : 52);
    // Small "+" icon drawn with Bresenham
    bindCanvas(surf.pixels.data(), width, height);
    setCanvasAlpha(245);
    int ix = r.x + 20, iy = r.y + r.h / 2;
    drawThickLine({ix - 5, iy}, {ix + 5, iy}, COLOR(255, 255, 255));
    drawThickLine({ix, iy - 5}, {ix, iy + 5}, COLOR(255, 255, 255));
    setCanvasAlpha(255);
  }

  // Center Glassy Pill Bar
  {
    bool hov = ui.topPill.contains(mx, my);
    surf.drawRoundedFill(ui.topPill, 18, 255, 255, 255, hov ? 32 : 20);
    surf.drawRoundedBorder(ui.topPill, 18, 255, 255, 255, hov ? 78 : 38);
    // Live status dot
    surf.drawSoftCircle(float(ui.topPill.x + 20),
                        float(ui.topPill.y + ui.topPill.h / 2), 4.2f,
                        accPx[0], accPx[1], accPx[2],
                        audio::playing() ? 245 : 140);
  }

  // Right Segmented Mode Switcher Pill
  {
    surf.drawRoundedFill(ui.modeBar, 19, 14, 18, 28, 128);
    surf.drawRoundedBorder(ui.modeBar, 19, 255, 255, 255, 36);
    Rect activePill = {(int)round(player.modePillX), ui.tabStudio.y,
                       ui.tabStudio.w, ui.tabStudio.h};
    surf.drawRoundedFill(activePill, 15, accPx[0], accPx[1], accPx[2], 78);
    surf.drawRoundedBorder(activePill, 15, 255, 255, 255, 76);
  }

  // LAYER 2 & LAYER 3: Main Glass Panels & Content
  GlassStyle panelStyle;
  panelStyle.radius = 16;
  panelStyle.frostAlpha = 18;
  panelStyle.darkAlpha = 104;
  panelStyle.borderTopAlpha = 48;
  panelStyle.borderBottomAlpha = 18;
  panelStyle.shadowOffsetY = 8;
  panelStyle.shadowSpread = 16;

  GlassStyle accentPanel = panelStyle;
  accentPanel.accentGlow = true;

  if (player.view == VIEW_STUDIO || player.view == VIEW_LYRICS) {
    surf.drawGlassPanel(ui.leftPanel, accentPanel, theme);
    surf.drawGlassPanel(ui.rightPanel, panelStyle, theme);

    // Left column: Spinning Vinyl + 0.95..1.00 Scaled Rounded Album Cover
    drawVinylDisc(surf, {282, 230}, 108, player.vinylAngle, theme);
    if (!player.cover.pixels.empty()) {
      surf.drawRoundedImage(player.cover.pixels, Cover::size, {202, 230},
                            0.82 * double(player.coverScale), 16, true);
    } else {
      drawEmptyArtwork(surf, {202, 230}, 246, double(player.coverScale),
                       player.elapsed, theme);
    }

    if (player.view == VIEW_STUDIO) {
      // Extracted Spotify-style dynamic 4-color palette swatches
      ColorF swatches[4] = {theme.c0, theme.c1, theme.c2, theme.c3};
      for (int i = 0; i < 4; ++i) {
        Pixel sp = toPixel(swatches[i]);
        float sx = 64.0f + i * 28.0f;
        surf.drawSoftCircle(sx, 480.0f, 9.0f, sp[0], sp[1], sp[2], 245);
        bindCanvas(surf.pixels.data(), width, height);
        setCanvasAlpha(110);
        midpointCircle({(int)sx, 480}, 9, COLOR(255, 255, 255));
        setCanvasAlpha(255);
      }

      // Subtle glass badge summarizing active geometric pipeline
      surf.drawRoundedFill({52, 514, 376, 54}, 12, 10, 14, 22, 84);
      surf.drawRoundedBorder({52, 514, 376, 54}, 12, 255, 255, 255, 24);

      // Right column: Progressive Contours + Laser Pulse + Spectrum + Mirrored DDA Wave
      drawProgressiveContours(surf, player, ui.studioContour, progress, theme);

      // Thin reconstruction progress meter inside telemetry area
      Rect recTrack = {824, 162, 404, 6};
      surf.drawRoundedFill(recTrack, 3, 255, 255, 255, 28);
      int fillW = (int)round(recTrack.w * progress);
      if (fillW > 0)
        surf.drawRoundedFill({recTrack.x, recTrack.y, fillW, recTrack.h}, 3,
                             accPx[0], accPx[1], accPx[2], 235);

      drawSpectrumBars(surf, ui.studioSpectrum, player, theme);

      // Subtle inner surface for mirrored waveform
      surf.drawRoundedFill(ui.studioWave, 12, 8, 12, 20, 102);
      surf.drawRoundedBorder(ui.studioWave, 12, 255, 255, 255, 26);
      drawMirroredWaveform(surf, ui.studioWave, player.elapsed, theme);
    } else {
      // VIEW_LYRICS: compact mirrored wave in left column + GlassyFlow blurred lyrics on right
      surf.drawRoundedFill(ui.lyricsWave, 12, 8, 12, 20, 102);
      surf.drawRoundedBorder(ui.lyricsWave, 12, 255, 255, 255, 26);
      drawMirroredWaveform(surf, ui.lyricsWave, player.elapsed, theme);

      // Render inactive blurred GlassyFlow lyrics directly into pixel buffer
      int baseY = ui.lyricsViewport.y + ui.lyricsViewport.h / 2 - 26;
      for (size_t i = 0; i < lyrics.size(); ++i) {
        int ly = baseY + int(i) * lyricSpacing - (int)round(player.lyricScrollY);
        Rect lineRect = {ui.lyricsViewport.x + 12, ly,
                         ui.lyricsViewport.w - 24, 52};
        if (lineRect.y + lineRect.h <= ui.lyricsViewport.y ||
            lineRect.y >= ui.lyricsViewport.y + ui.lyricsViewport.h)
          continue;

        int dist = std::abs((int)i - activeLyric);
        bool isHovered = ((int)i == player.hoveredLyric);
        if (isHovered && dist > 0) {
          surf.drawRoundedFill({lineRect.x - 10, lineRect.y + 4,
                                lineRect.w + 16, 42},
                               10, 255, 255, 255, 22);
        }
        if (dist == 0) {
          // Subtle Apple-Music-style ambient glow behind active lyric
          surf.drawRoundedFill({lineRect.x - 10, lineRect.y + 4,
                                lineRect.w + 12, 44},
                               12, accPx[0], accPx[1], accPx[2], 18);
          continue; // Drawn sharp with ClearType in text overlay
        }
        if (isHovered)
          continue; // Unblurred on hover, drawn crisp in text overlay

        int blurRad = std::min(4, dist);
        float opacity = std::max(0.18f, 0.48f - float(dist) * 0.08f);
        if (lyrics[i].backgroundVocal)
          opacity *= 0.78f;
        Pixel lineCol = lyrics[i].backgroundVocal
                            ? toPixel(theme.textSecondary)
                            : Pixel{{245, 248, 255}};
        HFONT bf = lyrics[i].backgroundVocal ? surf.fonts.lyricBlurSub
                                             : surf.fonts.lyricBlurInactive;
        Rect indented = lineRect;
        if (lyrics[i].backgroundVocal) {
          indented.x += 22;
          indented.w -= 22;
        }
        surf.drawBlurredText(bf, lyrics[i].text, indented, ui.lyricsViewport,
                             lineCol, opacity, blurRad);
      }
    }
  } else {
    // VIEW_COMPARE (Key V): Full-width side-by-side Original vs Progressive Contours
    surf.drawGlassPanel(ui.fullPanel, panelStyle, theme);

    if (!player.cover.pixels.empty()) {
      surf.drawRoundedImage(
          player.cover.pixels, Cover::size,
          {ui.compareLeft.x + ui.compareLeft.w / 2,
           ui.compareLeft.y + ui.compareLeft.h / 2},
          (double(ui.compareLeft.w) / double(Cover::size)) *
              double(player.coverScale),
          14, true);
    } else {
      drawEmptyArtwork(surf,
                       {ui.compareLeft.x + ui.compareLeft.w / 2,
                        ui.compareLeft.y + ui.compareLeft.h / 2},
                       ui.compareLeft.w, double(player.coverScale),
                       player.elapsed, theme);
    }

    // Center rotating vinyl hub + palette swatches
    drawVinylDisc(surf, {640, 152}, 52, player.vinylAngle, theme);
    ColorF swatches[4] = {theme.c0, theme.c1, theme.c2, theme.c3};
    for (int i = 0; i < 4; ++i) {
      Pixel sp = toPixel(swatches[i]);
      float sx = 598.0f + i * 28.0f;
      surf.drawSoftCircle(sx, 314.0f, 8.5f, sp[0], sp[1], sp[2], 245);
      bindCanvas(surf.pixels.data(), width, height);
      setCanvasAlpha(110);
      midpointCircle({(int)sx, 314}, 8, COLOR(255, 255, 255));
      setCanvasAlpha(255);
    }

    drawProgressiveContours(surf, player, ui.compareRight, progress, theme);

    // Bottom split reactive visualizer
    surf.drawRoundedFill(ui.compareWave, 12, 8, 12, 20, 102);
    surf.drawRoundedBorder(ui.compareWave, 12, 255, 255, 255, 26);
    drawMirroredWaveform(surf, ui.compareWave, player.elapsed, theme);

    surf.drawRoundedFill(ui.compareSpectrum, 12, 8, 12, 20, 102);
    surf.drawRoundedBorder(ui.compareSpectrum, 12, 255, 255, 255, 26);
    drawSpectrumBars(surf, {ui.compareSpectrum.x + 12, ui.compareSpectrum.y + 16,
                            ui.compareSpectrum.w - 24,
                            ui.compareSpectrum.h - 24},
                     player, theme);
  }

  // LAYER 4: Floating Denser Frosted Glass Player Bar
  GlassStyle barStyle;
  barStyle.radius = 20;
  barStyle.frostAlpha = 20;
  barStyle.darkAlpha = 148;
  barStyle.borderTopAlpha = 56;
  barStyle.borderBottomAlpha = 22;
  barStyle.shadowOffsetY = 8;
  barStyle.shadowSpread = 16;
  barStyle.accentGlow = true;
  surf.drawGlassPanel(ui.playerBar, barStyle, theme);

  // Mini cover thumbnail (concentric radius 10 inside bar radius 20)
  if (!player.cover.pixels.empty()) {
    surf.drawRoundedImage(player.cover.pixels, Cover::size, {73, 658},
                          54.0 / double(Cover::size), 10, false);
  } else {
    surf.drawRoundedFill({46, 631, 54, 54}, 10, accPx[0], accPx[1], accPx[2],
                         48);
    surf.drawRoundedBorder({46, 631, 54, 54}, 10, 255, 255, 255, 45);
    bindCanvas(surf.pixels.data(), width, height);
    setCanvasAlpha(210);
    midpointCircle({73, 658}, 14, toBgiColor(theme.accent));
    midpointCircle({73, 658}, 4, COLOR(255, 255, 255));
    setCanvasAlpha(255);
  }

  // Transport icons
  drawTransportIcons(surf, player, ui, mx, my, lDown, theme);

  // Interactive Scrubber (thickens smoothly 4px -> 7px + glowing thumb on hover)
  {
    int trackH = (int)round(4.0f + 3.0f * player.scrubHover);
    int trackY = 684 - trackH / 2;
    surf.drawRoundedFill({450, trackY, 380, trackH}, trackH / 2 + 1, 255, 255,
                         255, 42);
    int fillW = (int)round(380.0f * progress);
    if (fillW > 0) {
      surf.drawRoundedFill({450, trackY, fillW, trackH}, trackH / 2 + 1,
                           accPx[0], accPx[1], accPx[2], 245);
    }
    float thumbR = 3.5f + 3.0f * player.scrubHover;
    if (fillW > 0 || player.scrubHover > 0.05f) {
      float tx = 450.0f + float(fillW);
      if (player.scrubHover > 0.05f)
        surf.drawSoftCircle(tx, 684.0f, thumbR + 4.0f, accPx[0], accPx[1],
                            accPx[2], (unsigned char)(70 * player.scrubHover));
      surf.drawSoftCircle(tx, 684.0f, thumbR, 255, 255, 255, 255);
    }
  }

  // Interactive Volume Slider (thickens 4px -> 7px + thumb)
  {
    int vol = audio::volume();
    int vH = (int)round(4.0f + 3.0f * player.volHover);
    int vY = 658 - vH / 2;
    surf.drawRoundedFill({1002, vY, 104, vH}, vH / 2 + 1, 255, 255, 255, 42);
    int vW = (int)round(104.0f * vol / 100.0f);
    if (vW > 0)
      surf.drawRoundedFill({1002, vY, vW, vH}, vH / 2 + 1, acc2Px[0], acc2Px[1],
                           acc2Px[2], 245);
    float thumbR = 4.5f + 2.0f * player.volHover;
    surf.drawSoftCircle(1002.0f + float(vW), 658.0f, thumbR, 255, 255, 255,
                        255);
  }

  // Present composited 32-bit surface + crisp anti-aliased Unicode text to WinBGIm
  // Ensure accent text meets high contrast over dark frosted glass
  ColorF brightAccent = {std::min(255.0f, theme.accent.r * 0.78f + 62.0f),
                         std::min(255.0f, theme.accent.g * 0.78f + 62.0f),
                         std::min(255.0f, theme.accent.b * 0.78f + 62.0f)};
  COLORREF whiteRef = RGB(255, 255, 255);
  COLORREF secRef = toColorRef(theme.textSecondary);
  COLORREF accRef = toColorRef(brightAccent);
  double pct = progress * 100.0;
  char pctRaw[32];
  std::snprintf(pctRaw, sizeof(pctRaw), "%.1f%%", pct);
  std::wstring pctBuf = asciiToWide(pctRaw);
  std::wstring segInfo =
      formatWithCommas(player.drawnSegments) + L" / " +
      formatWithCommas(player.cover.segments.size()) + L" trazos";
  char volRaw[16];
  std::snprintf(volRaw, sizeof(volRaw), "%3d%%", audio::volume());
  std::wstring volBuf = asciiToWide(volRaw);

  surf.presentToBgi([&](HDC hdc) {
    // Top bar typography
    surf.drawText(hdc, surf.fonts.brand, L"AudioWave", {60, 18, 114, 32},
                  whiteRef, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    surf.drawText(hdc, surf.fonts.bodyBold, L"Abrir",
                  {ui.btnOpen.x + 28, ui.btnOpen.y, ui.btnOpen.w - 34,
                   ui.btnOpen.h},
                  whiteRef, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    surf.drawText(hdc, surf.fonts.body, player.statusText,
                  {ui.topPill.x + 34, ui.topPill.y, ui.topPill.w - 48,
                   ui.topPill.h},
                  secRef,
                  DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);

    surf.drawText(hdc, surf.fonts.bodyBold, L"Estudio", ui.tabStudio,
                  player.view == VIEW_STUDIO ? whiteRef : secRef,
                  DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    surf.drawText(hdc, surf.fonts.bodyBold, L"Comparar (V)", ui.tabCompare,
                  player.view == VIEW_COMPARE ? whiteRef : secRef,
                  DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    surf.drawText(hdc, surf.fonts.bodyBold, L"Letras (L)", ui.tabLyrics,
                  player.view == VIEW_LYRICS ? whiteRef : secRef,
                  DT_CENTER | DT_VCENTER | DT_SINGLELINE);

    if (player.view == VIEW_STUDIO || player.view == VIEW_LYRICS) {
      // Left showcase metadata
      surf.drawText(hdc, surf.fonts.titleLarge, player.title,
                    {52, 378, 376, 30}, whiteRef,
                    DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
      surf.drawText(hdc, surf.fonts.body, player.artist, {52, 410, 376, 22},
                    secRef,
                    DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);

      if (player.view == VIEW_STUDIO) {
        surf.drawText(hdc, surf.fonts.caption, L"Paleta dinámica de portada",
                      {178, 470, 240, 20}, secRef,
                      DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        surf.drawText(hdc, surf.fonts.bodyBold,
                      L"Matrices 3×3 y primitivas activas",
                      {66, 520, 348, 20}, whiteRef,
                      DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        surf.drawText(hdc, surf.fonts.caption,
                      L"Vinilo: rotacionPivote · Portada: escalamientoPuntoFijo",
                      {66, 541, 348, 20}, secRef,
                      DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);

        // Right column telemetry
        surf.drawText(hdc, surf.fonts.heading, L"Reconstrucción progresiva",
                      {824, 88, 404, 24}, whiteRef,
                      DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        surf.drawText(hdc, surf.fonts.tabularBig, pctBuf, {824, 114, 150, 34},
                      accRef, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        surf.drawText(hdc, surf.fonts.tabular, segInfo, {980, 124, 248, 22},
                      secRef, DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
        surf.drawText(hdc, surf.fonts.caption,
                      L"Gauss 3×3 · Sobel RGB · NMS · Histéresis · Bresenham",
                      {824, 174, 404, 20}, secRef,
                      DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        surf.drawText(hdc, surf.fonts.caption,
                      L"Espectro reactivo (28 bandas · Scan Line)",
                      {824, 194, 404, 18}, secRef,
                      DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        surf.drawText(hdc, surf.fonts.caption,
                      L"Señal PCM en tiempo real · DDA + Reflexión RefX",
                      {510, 418, 420, 20}, secRef,
                      DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        if (player.cover.segments.empty()) {
          surf.drawText(hdc, surf.fonts.body, L"Abre una canción con portada",
                        ui.studioContour, secRef,
                        DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        }
      } else {
        // VIEW_LYRICS: sharp active line + unblurred hovered line + caption
        surf.drawText(hdc, surf.fonts.caption,
                      L"Señal PCM · DDA + RefX", {64, 464, 260, 18}, secRef,
                      DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        int baseY = ui.lyricsViewport.y + ui.lyricsViewport.h / 2 - 26;
        for (size_t i = 0; i < lyrics.size(); ++i) {
          int ly =
              baseY + int(i) * lyricSpacing - (int)round(player.lyricScrollY);
          Rect lineRect = {ui.lyricsViewport.x + 12, ly,
                           ui.lyricsViewport.w - 24, 52};
          if (lineRect.y < ui.lyricsViewport.y - 4 ||
              lineRect.y + lineRect.h >
                  ui.lyricsViewport.y + ui.lyricsViewport.h + 4)
            continue;
          if ((int)i == activeLyric) {
            Rect indented = lineRect;
            if (lyrics[i].backgroundVocal) {
              indented.x += 22;
              indented.w -= 22;
            }
            surf.drawText(hdc,
                          lyrics[i].backgroundVocal ? surf.fonts.lyricInactive
                                                    : surf.fonts.lyricActive,
                          lyrics[i].text, indented, whiteRef,
                          DT_LEFT | DT_VCENTER | DT_SINGLELINE |
                              DT_END_ELLIPSIS);
          } else if ((int)i == player.hoveredLyric) {
            Rect indented = lineRect;
            if (lyrics[i].backgroundVocal) {
              indented.x += 22;
              indented.w -= 22;
            }
            surf.drawText(hdc,
                          lyrics[i].backgroundVocal ? surf.fonts.lyricSub
                                                    : surf.fonts.lyricInactive,
                          lyrics[i].text, indented, RGB(236, 240, 248),
                          DT_LEFT | DT_VCENTER | DT_SINGLELINE |
                              DT_END_ELLIPSIS);
          }
        }
        std::wstring lyricHint =
            player.cover.lyrics.empty()
                ? L"GlassyFlow · Coloca <cancion>.lrc junto al audio para letras sincronizadas · Clic para saltar"
                : L"GlassyFlow (.lrc) · Pasa el cursor para enfocar y haz clic para saltar al instante";
        surf.drawText(hdc, surf.fonts.caption, lyricHint,
                      {506, 566, 712, 22}, secRef,
                      DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
      }
    } else {
      // VIEW_COMPARE labels (generous spacing below 276x276 covers, zero clipping)
      surf.drawText(hdc, surf.fonts.bodyBold, L"Portada original",
                    {ui.compareLeft.x - 20, 374, ui.compareLeft.w + 40, 22},
                    whiteRef, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
      surf.drawText(hdc, surf.fonts.bodyBold, L"Contornos (Sobel + Bresenham)",
                    {ui.compareRight.x - 40, 374, ui.compareRight.w + 80, 22},
                    whiteRef, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
      surf.drawText(hdc, surf.fonts.tabularBig, pctBuf, {480, 220, 320, 34},
                    accRef, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
      surf.drawText(hdc, surf.fonts.tabular, segInfo, {480, 256, 320, 22},
                    secRef, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
      surf.drawText(hdc, surf.fonts.bodyBold, player.title, {480, 340, 320, 22},
                    whiteRef,
                    DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
      surf.drawText(hdc, surf.fonts.caption, player.artist, {480, 364, 320, 20},
                    secRef,
                    DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
      surf.drawText(hdc, surf.fonts.caption,
                    L"Onda PCM · DDA + Reflexión RefX", {68, 422, 300, 18},
                    secRef, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
      surf.drawText(hdc, surf.fonts.caption, L"Espectro reactivo · Scan Line",
                    {800, 422, 280, 18}, secRef,
                    DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    }

    // Bottom Floating Player Bar Typography
    surf.drawText(hdc, surf.fonts.bodyBold, player.title, {114, 634, 248, 22},
                  whiteRef,
                  DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    surf.drawText(hdc, surf.fonts.caption, player.artist, {114, 658, 248, 20},
                  secRef,
                  DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);

    surf.drawText(hdc, surf.fonts.tabular, formatTime(int(sec)),
                  {380, 675, 60, 20}, secRef,
                  DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
    surf.drawText(hdc, surf.fonts.tabular, formatTime(int(dur)),
                  {840, 675, 60, 20}, secRef,
                  DT_LEFT | DT_VCENTER | DT_SINGLELINE);

    surf.drawText(hdc, surf.fonts.bodyBold, L"-", ui.btnVolMinus, secRef,
                  DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    surf.drawText(hdc, surf.fonts.bodyBold, L"+", ui.btnVolPlus, secRef,
                  DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    surf.drawText(hdc, surf.fonts.tabular, volBuf, {1148, 648, 42, 20}, secRef,
                  DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
  });
}
}

int main() {
  if (!audio::initialize()) {
    MessageBoxA(nullptr, "No se pudo iniciar el dispositivo de audio.",
                "AudioWave", MB_ICONERROR);
    return 1;
  }

  int screenW = GetSystemMetrics(SM_CXSCREEN);
  int screenH = GetSystemMetrics(SM_CYSCREEN);
  int winLeft = std::max(0, (screenW - width) / 2);
  int winTop = std::max(0, (screenH - (height + 40)) / 2);
  initwindow(width, height, "AudioWave", winLeft, winTop, true, true);
  attachWindowHooks();

  GlassySurface surface;
  surface.init();
  LayoutRects ui;
  Player player;

  int count = 0;
  wchar_t **args = CommandLineToArgvW(GetCommandLineW(), &count);
  if (args && count > 1)
    openTrack(player, args[1]);
  if (args)
    LocalFree(args);

  LARGE_INTEGER freq = {}, lastTick = {};
  QueryPerformanceFrequency(&freq);
  QueryPerformanceCounter(&lastTick);

  while (!windowClosing.load(std::memory_order_acquire) &&
         handleKeyboard(player)) {
    LARGE_INTEGER now = {};
    QueryPerformanceCounter(&now);
    float dt = (freq.QuadPart > 0)
                   ? float(double(now.QuadPart - lastTick.QuadPart) /
                           double(freq.QuadPart))
                   : 0.016f;
    lastTick = now;
    dt = std::max(0.001f, std::min(dt, 0.05f));

    std::wstring dropped = takeDroppedFile();
    if (!dropped.empty())
      openTrack(player, dropped);
    int wheel = pendingWheel.exchange(0, std::memory_order_relaxed);
    if (wheel != 0)
      audio::setVolume(audio::volume() + wheel);

    auto lyrics = buildDisplayLyrics(player);
    handleMouse(player, ui, lyrics);
    renderFrame(surface, player, ui, lyrics, dt);

    LARGE_INTEGER after = {};
    QueryPerformanceCounter(&after);
    double elapsedMs = (freq.QuadPart > 0)
                           ? double(after.QuadPart - now.QuadPart) * 1000.0 /
                                 double(freq.QuadPart)
                           : 0.0;
    int sleepMs = int(16.0 - elapsedMs);
    if (sleepMs > 1)
      delay(sleepMs);
  }

  bindCanvas(nullptr, 0, 0);
  detachWindowHooks();
  surface.shutdown();
  audio::shutdown();
  closegraph();
  return 0;
}
