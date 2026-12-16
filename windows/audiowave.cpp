#define _USE_MATH_DEFINES
#include "audio.h"
#include "interfaz.h"
#include "portada.h"
#include "primitivas.h"
#include "libs/graphics.h"

#include <commdlg.h>
#include <mmsystem.h>
#include <shellapi.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <string>
#include <vector>

namespace {
const int width = GlassySurface::width;
const int height = GlassySurface::height;

enum RepeatMode { REPEAT_NONE = 0, REPEAT_ALL = 1, REPEAT_ONE = 2 };

HWND bgiWindow = nullptr;
HICON appIconBig = nullptr;
HICON appIconSmall = nullptr;
WNDPROC originalWndProc = nullptr;
CRITICAL_SECTION dropLock;
bool dropLockReady = false;
std::vector<std::wstring> pendingDrops;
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
    UINT count = DragQueryFileW(drop, 0xFFFFFFFFu, nullptr, 0);
    std::vector<std::wstring> paths;
    wchar_t dropped[4096] = {};
    for (UINT i = 0; i < count; ++i) {
      if (DragQueryFileW(drop, i, dropped,
                         sizeof(dropped) / sizeof(dropped[0])) > 0) {
        paths.emplace_back(dropped);
      }
    }
    if (!paths.empty()) {
      EnterCriticalSection(&dropLock);
      pendingDrops.swap(paths);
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

std::vector<std::wstring> takeDroppedFiles() {
  if (!dropLockReady)
    return {};
  EnterCriticalSection(&dropLock);
  std::vector<std::wstring> paths;
  if (!pendingDrops.empty())
    paths.swap(pendingDrops);
  LeaveCriticalSection(&dropLock);
  return paths;
}

struct LayoutRects {
  Rect btnOpen = {178, 16, 102, 36};
  Rect topPill = {296, 16, 956, 36};

  Rect leftPanel = {28, 66, 424, 532};
  Rect rightPanel = {472, 66, 780, 532};

  Rect studioContour = {498, 90, 300, 300};
  Rect studioSpectrum = {824, 210, 404, 180};
  Rect studioWave = {498, 412, 730, 166};

  Rect playerBar = {28, 612, 1224, 92};
  // Exact requested transport order:
  // 1. Aleatorio | 2. Retroceder | 3. Pausa/Play | 4. Pasar | 5. Repetir
  Rect btnShuffle = {526, 622, 40, 40};
  Rect btnPrev = {572, 622, 40, 40};
  Rect btnPlay = {618, 620, 44, 44};
  Rect btnNext = {668, 622, 40, 40};
  Rect btnRepeat = {714, 622, 40, 40};

  Rect scrubberHit = {446, 670, 388, 28};
  Rect btnMute = {944, 638, 40, 40};
  Rect btnVolMinus = {988, 640, 32, 36};
  Rect volHit = {1024, 642, 112, 32};
  Rect btnVolPlus = {1140, 640, 32, 36};
};

struct Player {
  Cover cover;
  unsigned coverVersion = 0;
  std::wstring title = L"Elige una canción para comenzar";
  std::wstring artist = L"Arrastra MP3, WAV o FLAC a la ventana o pulsa O";
  std::wstring formatBadge = L"LISTO";

  std::vector<std::wstring> playlist;
  size_t playlistIndex = 0;
  bool shuffle = false;
  RepeatMode repeat = REPEAT_NONE;
  bool endHandled = false;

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
  float scrubHover = 0.0f;
  float volHover = 0.0f;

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

std::wstring toLowerWide(std::wstring s) {
  for (wchar_t &c : s)
    if (c >= L'A' && c <= L'Z')
      c = wchar_t(c - L'A' + L'a');
  return s;
}

bool isAudioFile(const std::wstring &path) {
  size_t dot = path.find_last_of(L'.');
  if (dot == std::wstring::npos)
    return false;
  std::wstring ext = toLowerWide(path.substr(dot));
  return ext == L".mp3" || ext == L".wav" || ext == L".flac";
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

void scanFolderPlaylist(Player &player, const std::wstring &selectedPath) {
  player.playlist.clear();
  player.playlistIndex = 0;
  wchar_t fullBuf[4096] = {};
  std::wstring normPath = selectedPath;
  DWORD fullLen = GetFullPathNameW(
      selectedPath.c_str(), sizeof(fullBuf) / sizeof(fullBuf[0]), fullBuf,
      nullptr);
  if (fullLen > 0 && fullLen < sizeof(fullBuf) / sizeof(fullBuf[0]))
    normPath.assign(fullBuf, fullLen);

  size_t sep = normPath.find_last_of(L"\\/");
  std::wstring folder =
      (sep == std::wstring::npos) ? L"" : normPath.substr(0, sep + 1);
  std::wstring pattern = folder + L"*.*";
  WIN32_FIND_DATAW fd = {};
  HANDLE hFind = FindFirstFileW(pattern.c_str(), &fd);
  if (hFind != INVALID_HANDLE_VALUE) {
    do {
      if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
        continue;
      std::wstring full = folder + fd.cFileName;
      if (isAudioFile(full))
        player.playlist.push_back(full);
    } while (FindNextFileW(hFind, &fd));
    FindClose(hFind);
  }
  std::sort(player.playlist.begin(), player.playlist.end(),
            [](const std::wstring &a, const std::wstring &b) {
              return toLowerWide(a) < toLowerWide(b);
            });
  std::wstring targetLow = toLowerWide(normPath);
  bool found = false;
  for (size_t i = 0; i < player.playlist.size(); ++i) {
    if (toLowerWide(player.playlist[i]) == targetLow) {
      player.playlistIndex = i;
      found = true;
      break;
    }
  }
  if (!found) {
    player.playlist.insert(player.playlist.begin(), normPath);
    player.playlistIndex = 0;
  }
}

bool loadTrackInternal(Player &player, const std::wstring &path) {
  if (!audio::open(path))
    return false;
  size_t sep = path.find_last_of(L"\\/");
  std::wstring fileName =
      (sep == std::wstring::npos) ? path : path.substr(sep + 1);

  player.cover = loadCover(path);
  ++player.coverVersion;
  resetContourCanvas(player);
  player.endHandled = false;
  player.formatBadge = uppercaseExt(path);

  player.title =
      player.cover.title.empty() ? stripExtension(fileName) : player.cover.title;
  if (!player.cover.artist.empty()) {
    player.artist = player.cover.artist;
  } else if (!player.cover.pixels.empty()) {
    player.artist = player.formatBadge + L" · Portada cargada";
  } else {
    player.artist = player.formatBadge + L" · Sin portada (coloca cover.jpg)";
  }

  player.targetTheme = player.cover.hasPalette ? themeFromCover(player.cover)
                                               : defaultTheme();
  return true;
}

void openTrack(Player &player, const std::wstring &path) {
  if (!loadTrackInternal(player, path)) {
    player.artist = L"No se pudo reproducir el archivo seleccionado";
    return;
  }
  scanFolderPlaylist(player, path);
}

void openDroppedList(Player &player, const std::vector<std::wstring> &paths) {
  std::vector<std::wstring> valid;
  for (const auto &p : paths)
    if (isAudioFile(p))
      valid.push_back(p);
  if (valid.empty())
    return;
  if (valid.size() == 1) {
    openTrack(player, valid[0]);
    return;
  }
  if (loadTrackInternal(player, valid[0])) {
    player.playlist = std::move(valid);
    player.playlistIndex = 0;
  }
}

size_t pickRandomIndex(size_t total, size_t current) {
  if (total <= 1)
    return 0;
  size_t next = (size_t)(std::rand() % (int)(total - 1));
  return next >= current ? next + 1 : next;
}

void playNextTrack(Player &player, bool userTriggered) {
  if (!audio::hasTrack())
    return;
  if (player.playlist.size() <= 1) {
    if (userTriggered || player.repeat != REPEAT_NONE) {
      audio::restart();
      resetContourCanvas(player);
      player.endHandled = false;
    }
    return;
  }
  size_t nextIdx = player.playlistIndex;
  if (player.shuffle) {
    nextIdx = pickRandomIndex(player.playlist.size(), player.playlistIndex);
  } else if (player.playlistIndex + 1 < player.playlist.size()) {
    nextIdx = player.playlistIndex + 1;
  } else if (userTriggered || player.repeat == REPEAT_ALL) {
    nextIdx = 0;
  } else {
    return;
  }
  player.playlistIndex = nextIdx;
  loadTrackInternal(player, player.playlist[nextIdx]);
}

void playPrevTrack(Player &player) {
  if (!audio::hasTrack())
    return;
  if (audio::position() > 3.0f || player.playlist.size() <= 1) {
    audio::restart();
    resetContourCanvas(player);
    player.endHandled = false;
    return;
  }
  size_t prevIdx = player.shuffle
                       ? pickRandomIndex(player.playlist.size(),
                                         player.playlistIndex)
                       : (player.playlistIndex == 0
                              ? player.playlist.size() - 1
                              : player.playlistIndex - 1);
  player.playlistIndex = prevIdx;
  loadTrackInternal(player, player.playlist[prevIdx]);
}

void cycleRepeatMode(Player &player) {
  player.repeat = static_cast<RepeatMode>((int(player.repeat) + 1) % 3);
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

std::wstring buildStatusLine(const Player &player) {
  if (!audio::hasTrack())
    return L"Arrastra MP3, WAV o FLAC a la ventana o pulsa O para abrir";
  std::wstring s = player.formatBadge;
  if (!player.cover.segments.empty()) {
    s += L" · Algoritmo de Bresenham · " +
         formatWithCommas(player.cover.segments.size()) + L" líneas";
  } else {
    s += L" · Sin portada (coloca cover.jpg junto al audio)";
  }
  if (player.playlist.size() > 1) {
    char buf[32];
    std::snprintf(buf, sizeof(buf), "%u/%u",
                  (unsigned)(player.playlistIndex + 1),
                  (unsigned)player.playlist.size());
    s += L" · Pista " + asciiToWide(buf);
  }
  if (player.shuffle)
    s += L" · Aleatorio";
  if (player.repeat == REPEAT_ALL)
    s += L" · Repetir todas";
  else if (player.repeat == REPEAT_ONE)
    s += L" · Repetir canción";
  return s;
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
      else if (arrow == KEY_PGUP)
        playPrevTrack(player);
      else if (arrow == KEY_PGDN)
        playNextTrack(player, true);
      continue;
    }
    switch (key) {
    case 27:
      return false;
    case 'o':
    case 'O':
      chooseTrack(player);
      break;
    case 's':
    case 'S':
      player.shuffle = !player.shuffle;
      break;
    case 'p':
    case 'P':
      playPrevTrack(player);
      break;
    case 'n':
    case 'N':
      playNextTrack(player, true);
      break;
    case 'r':
    case 'R':
      cycleRepeatMode(player);
      break;
    case 'm':
    case 'M':
      toggleMute(player);
      break;
    case ' ':
      if (audio::hasTrack())
        audio::togglePlayback();
      else
        chooseTrack(player);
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

void handleMouse(Player &player, const LayoutRects &ui) {
  int mx = mousex();
  bool lDown = (GetAsyncKeyState(VK_LBUTTON) & 0x8000) != 0;
  bool startedSeekThisFrame = false;

  if (ismouseclick(WM_LBUTTONDOWN)) {
    int x, y;
    getmouseclick(WM_LBUTTONDOWN, x, y);
    if (ui.btnOpen.contains(x, y) || ui.topPill.contains(x, y)) {
      chooseTrack(player);
    } else if (ui.btnShuffle.contains(x, y)) {
      player.shuffle = !player.shuffle;
    } else if (ui.btnPrev.contains(x, y)) {
      playPrevTrack(player);
    } else if (ui.btnPlay.contains(x, y)) {
      if (audio::hasTrack())
        audio::togglePlayback();
      else
        chooseTrack(player);
    } else if (ui.btnNext.contains(x, y)) {
      playNextTrack(player, true);
    } else if (ui.btnRepeat.contains(x, y)) {
      cycleRepeatMode(player);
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
      audio::setVolume((int)round(float(x - 1028) * 100.0f / 104.0f));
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
      audio::setVolume((int)round(float(mx - 1028) * 100.0f / 104.0f));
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
      player.endHandled = false;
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
  surf.drawSoftCircle(float(center.x), float(center.y + 8), float(radius + 5),
                      2, 4, 10, 115);
  surf.drawSoftCircle(float(center.x), float(center.y), float(radius), 14, 16,
                      22, 245);
  surf.drawSoftCircle(float(center.x), float(center.y), float(radius - 2), 20,
                      23, 31, 255);

  bindCanvas(surf.pixels.data(), width, height);
  setCanvasAlpha(42);
  int grooveCol = COLOR(255, 255, 255);
  for (int r = radius - 8; r > radius * 42 / 100; r -= 7)
    midpointCircle(center, r, grooveCol);

  setCanvasAlpha(95);
  midpointCircle(center, radius - 1, COLOR(255, 255, 255));

  // Elipse Punto Medio
  setCanvasAlpha(38);
  midpointEllipse(center, radius - 12, radius / 3, toBgiColor(theme.accent));
  midpointEllipse(center, radius / 3, radius - 12, COLOR(255, 255, 255));

  // Rotación respecto a pivote (Matriz homogénea 3x3)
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

  Pixel acc = toPixel(theme.accent);
  Pixel acc2 = toPixel(theme.accent2);
  surf.drawSoftCircle(float(center.x), float(center.y), float(innerR), acc[0],
                      acc[1], acc[2], 215);
  surf.drawSoftCircle(float(center.x), float(center.y), float(innerR - 6),
                      acc2[0], acc2[1], acc2[2], 145);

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
  surf.drawRoundedFill(r, 16, 20, 26, 38, 228);
  Pixel accP = toPixel(theme.accent);
  surf.drawRoundedBorder(r, 16, accP[0], accP[1], accP[2], 78);

  bindCanvas(surf.pixels.data(), width, height);
  int acc = toBgiColor(theme.accent);
  int acc2 = toBgiColor(theme.accent2);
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
  setCanvasAlpha(42);
  bresenham({x0, midY}, {x0 + waveW, midY}, COLOR(255, 255, 255));

  auto samples = audio::waveform();
  bool active = audio::playing();
  size_t n = samples.size();
  int acc = toBgiColor(theme.accent);
  int acc2 = toBgiColor(theme.accent2);

  // Transformación compuesta 3x3: Traslación * Escalamiento (onda principal DDA)
  Matrix3 upperM = multiply(translation(x0, midY),
                            scaling(double(waveW) / double(n - 1), -amp));
  // Transformación compuesta 3x3: Traslación * Reflexión RefX * Escalamiento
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
      setCanvasAlpha(65);
      dda({prevU.x, prevU.y - 1}, {curU.x, curU.y - 1}, acc);
      setCanvasAlpha(240);
      dda(prevU, curU, acc);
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

    setCanvasAlpha(12);
    scanLine({{x, area.y + 8}, {x + barW, area.y + 8}, {x + barW, baseY},
              {x, baseY}},
             COLOR(255, 255, 255));

    setCanvasAlpha(220);
    scanLine({{x, topY}, {x + barW, topY}, {x + barW, baseY}, {x, baseY}},
             bgiCol);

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

  surf.drawContourBuffer(player.contourCanvas.data(), Cover::size, dest, 14,
                         theme);

  if (target > 0 && !player.cover.segments.empty()) {
    bindCanvas(surf.pixels.data(), width, height);
    Matrix3 offset = translation(dest.x, dest.y);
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
  Pixel accP = toPixel(theme.accent);

  auto drawCircleHover = [&](Rect r, bool activeState) {
    bool hov = r.contains(mx, my);
    float sc = (hov && lDown) ? 0.94f : 1.0f;
    float rad = (r.w * 0.45f) * sc;
    float cx = r.x + r.w * 0.5f, cy = r.y + r.h * 0.5f;
    if (hov)
      surf.drawSoftCircle(cx, cy, rad, 255, 255, 255, 26);
    else if (activeState)
      surf.drawSoftCircle(cx, cy, rad, accP[0], accP[1], accP[2], 36);
  };

  // 1. Aleatorio (Shuffle)
  drawCircleHover(ui.btnShuffle, player.shuffle);
  {
    int cx = ui.btnShuffle.x + ui.btnShuffle.w / 2;
    int cy = ui.btnShuffle.y + ui.btnShuffle.h / 2;
    int col = player.shuffle
                  ? acc
                  : (ui.btnShuffle.contains(mx, my) ? white : muted);
    setCanvasAlpha(235);
    // Upper-left to lower-right crossing arrow
    drawThickLine({cx - 9, cy - 4}, {cx - 3, cy - 4}, col);
    drawThickLine({cx - 3, cy - 4}, {cx + 3, cy + 4}, col);
    drawThickLine({cx + 3, cy + 4}, {cx + 7, cy + 4}, col);
    scanLine({{cx + 5, cy + 1}, {cx + 10, cy + 4}, {cx + 5, cy + 8}}, col);
    // Lower-left to upper-right crossing arrow
    drawThickLine({cx - 9, cy + 4}, {cx - 3, cy + 4}, col);
    drawThickLine({cx - 3, cy + 4}, {cx + 3, cy - 4}, col);
    drawThickLine({cx + 3, cy - 4}, {cx + 7, cy - 4}, col);
    scanLine({{cx + 5, cy - 8}, {cx + 10, cy - 4}, {cx + 5, cy - 1}}, col);
    if (player.shuffle)
      surf.drawSoftCircle(float(cx), float(cy + 12), 2.1f, accP[0], accP[1],
                          accP[2], 245);
  }

  // 2. Retroceder canción (|<)
  drawCircleHover(ui.btnPrev, false);
  {
    int cx = ui.btnPrev.x + ui.btnPrev.w / 2;
    int cy = ui.btnPrev.y + ui.btnPrev.h / 2;
    int col = ui.btnPrev.contains(mx, my) ? white : muted;
    setCanvasAlpha(235);
    scanLine({{cx - 7, cy - 6}, {cx - 5, cy - 6}, {cx - 5, cy + 7},
              {cx - 7, cy + 7}},
             col);
    scanLine({{cx - 4, cy}, {cx + 7, cy - 6}, {cx + 7, cy + 7}}, col);
  }

  // 3. Reproducir / Pausa (Play / Pause)
  {
    bool hov = ui.btnPlay.contains(mx, my);
    float sc = (hov && lDown) ? 0.96f : (hov ? 1.04f : 1.0f);
    float cx = ui.btnPlay.x + ui.btnPlay.w * 0.5f;
    float cy = ui.btnPlay.y + ui.btnPlay.h * 0.5f;
    surf.drawSoftCircle(cx, cy, 25.0f * sc, accP[0], accP[1], accP[2],
                        hov ? 85 : 48);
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
      scanLine({{icx - 5, icy - 8}, {icx - 5, icy + 8}, {icx + 9, icy}},
               darkIcon);
    }
  }

  // 4. Pasar canción (>|)
  drawCircleHover(ui.btnNext, false);
  {
    int cx = ui.btnNext.x + ui.btnNext.w / 2;
    int cy = ui.btnNext.y + ui.btnNext.h / 2;
    int col = ui.btnNext.contains(mx, my) ? white : muted;
    setCanvasAlpha(235);
    scanLine({{cx - 7, cy - 6}, {cx - 7, cy + 7}, {cx + 4, cy}}, col);
    scanLine({{cx + 5, cy - 6}, {cx + 7, cy - 6}, {cx + 7, cy + 7},
              {cx + 5, cy + 7}},
             col);
  }

  // 5. Repetir (No repetir / Repetir todas / Repetir canción [1])
  bool repActive = (player.repeat != REPEAT_NONE);
  drawCircleHover(ui.btnRepeat, repActive);
  {
    int cx = ui.btnRepeat.x + ui.btnRepeat.w / 2;
    int cy = ui.btnRepeat.y + ui.btnRepeat.h / 2;
    int col = repActive ? acc
                        : (ui.btnRepeat.contains(mx, my) ? white : muted);
    setCanvasAlpha(235);
    // Top right-pointing loop segment
    drawThickLine({cx - 7, cy - 1}, {cx - 7, cy - 5}, col);
    drawThickLine({cx - 7, cy - 5}, {cx + 5, cy - 5}, col);
    scanLine({{cx + 4, cy - 8}, {cx + 9, cy - 5}, {cx + 4, cy - 1}}, col);
    // Bottom left-pointing loop segment
    drawThickLine({cx + 7, cy + 1}, {cx + 7, cy + 5}, col);
    drawThickLine({cx + 7, cy + 5}, {cx - 5, cy + 5}, col);
    scanLine({{cx - 4, cy + 1}, {cx - 9, cy + 5}, {cx - 4, cy + 9}}, col);
    if (repActive)
      surf.drawSoftCircle(float(cx), float(cy + 12), 2.1f, accP[0], accP[1],
                          accP[2], 245);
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
  setCanvasAlpha(255);
}

void renderFrame(GlassySurface &surf, Player &player, const LayoutRects &ui,
                 float dt) {
  int mx = mousex(), my = mousey();
  bool lDown = (GetAsyncKeyState(VK_LBUTTON) & 0x8000) != 0;

  // Handle natural track end according to Repeat / Shuffle mode
  if (audio::finished() && !player.draggingSeek) {
    if (!player.endHandled) {
      player.endHandled = true;
      if (player.repeat == REPEAT_ONE) {
        audio::restart();
        resetContourCanvas(player);
        player.endHandled = false;
      } else if (player.repeat == REPEAT_ALL || player.shuffle ||
                 player.playlistIndex + 1 < player.playlist.size()) {
        playNextTrack(player, false);
      }
    }
  } else if (audio::playing()) {
    player.endHandled = false;
  }

  // Smooth dt-driven exponential springs (natural motion at 60 FPS)
  player.elapsed += dt;
  lerpTheme(player.currentTheme, player.targetTheme,
            1.0f - std::exp(-5.0f * dt));

  bool isPlaying = audio::playing();
  float targetCoverScale = isPlaying ? 1.0f : 0.95f;
  player.coverScale +=
      (targetCoverScale - player.coverScale) * (1.0f - std::exp(-11.0f * dt));

  float targetVinylSpeed = isPlaying ? 52.0f : 0.0f;
  player.vinylSpeed +=
      (targetVinylSpeed - player.vinylSpeed) * (1.0f - std::exp(-6.5f * dt));
  player.vinylAngle =
      std::fmod(player.vinylAngle + player.vinylSpeed * dt, 360.0f);

  float targetScrubHov =
      (ui.scrubberHit.contains(mx, my) || player.draggingSeek) ? 1.0f : 0.0f;
  player.scrubHover +=
      (targetScrubHov - player.scrubHover) * (1.0f - std::exp(-16.0f * dt));

  float targetVolHov =
      (ui.volHit.contains(mx, my) || player.draggingVolume) ? 1.0f : 0.0f;
  player.volHover +=
      (targetVolHov - player.volHover) * (1.0f - std::exp(-16.0f * dt));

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

  float dur = audio::duration();
  float sec = player.draggingSeek && dur > 0.0f
                  ? player.dragSeekFraction * dur
                  : audio::position();
  float progress = std::max(
      0.0f, std::min(1.0f, sec / (dur > 0.0f ? dur : 180.0f)));

  const ThemeColors &theme = player.currentTheme;
  Pixel accPx = toPixel(theme.accent);
  Pixel acc2Px = toPixel(theme.accent2);

  // ALGORITMO DEL PINTOR: Fondo dinámico -> Paneles de vidrio -> Vinilo/Portada -> Primitivas -> Controles
  surf.renderBackdropAndGlass(theme, player.elapsed, bassEnergy, &player.cover,
                              player.coverVersion, Rect{80, 108, 256, 256});

  // Top bar emblem + Abrir pill + wide translucent status pill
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

  {
    bool hov = ui.btnOpen.contains(mx, my);
    Rect r = ui.btnOpen;
    if (hov && lDown)
      r = {r.x + 2, r.y + 1, r.w - 4, r.h - 2};
    surf.drawRoundedFill(r, 18, accPx[0], accPx[1], accPx[2], hov ? 88 : 54);
    surf.drawRoundedBorder(r, 18, 255, 255, 255, hov ? 95 : 52);
    bindCanvas(surf.pixels.data(), width, height);
    setCanvasAlpha(245);
    int ix = r.x + 20, iy = r.y + r.h / 2;
    drawThickLine({ix - 5, iy}, {ix + 5, iy}, COLOR(255, 255, 255));
    drawThickLine({ix, iy - 5}, {ix, iy + 5}, COLOR(255, 255, 255));
    setCanvasAlpha(255);
  }

  {
    bool hov = ui.topPill.contains(mx, my);
    surf.drawRoundedFill(ui.topPill, 18, 255, 255, 255, hov ? 32 : 20);
    surf.drawRoundedBorder(ui.topPill, 18, 255, 255, 255, hov ? 78 : 38);
    surf.drawSoftCircle(float(ui.topPill.x + 20),
                        float(ui.topPill.y + ui.topPill.h / 2), 4.2f, accPx[0],
                        accPx[1], accPx[2], audio::playing() ? 245 : 140);
  }

  // Left Glass Panel content: Spinning Vinyl + Cached Scaled Cover + Swatches
  drawVinylDisc(surf, {282, 230}, 108, player.vinylAngle, theme);
  if (!player.cover.pixels.empty()) {
    surf.drawRoundedImageCached(player.cover.pixels, Cover::size,
                                player.coverVersion, {202, 230},
                                0.82 * double(player.coverScale), 16, true);
  } else {
    drawEmptyArtwork(surf, {202, 230}, 246, double(player.coverScale),
                     player.elapsed, theme);
  }

  ColorF swatches[4] = {theme.c0, theme.c1, theme.c2, theme.c3};
  for (int i = 0; i < 4; ++i) {
    Pixel sp = toPixel(swatches[i]);
    float sx = 64.0f + i * 28.0f;
    surf.drawSoftCircle(sx, 476.0f, 9.0f, sp[0], sp[1], sp[2], 245);
    bindCanvas(surf.pixels.data(), width, height);
    setCanvasAlpha(110);
    midpointCircle({(int)sx, 476}, 9, COLOR(255, 255, 255));
    setCanvasAlpha(255);
  }

  surf.drawRoundedFill({52, 512, 376, 56}, 12, 10, 14, 22, 86);
  surf.drawRoundedBorder({52, 512, 376, 56}, 12, 255, 255, 255, 26);

  // Right Glass Panel content: Progressive Contours + Bars + Mirrored DDA Wave
  drawProgressiveContours(surf, player, ui.studioContour, progress, theme);

  Rect recTrack = {824, 162, 404, 6};
  surf.drawRoundedFill(recTrack, 3, 255, 255, 255, 28);
  int recFillW = (int)round(recTrack.w * progress);
  if (recFillW > 0)
    surf.drawRoundedFill({recTrack.x, recTrack.y, recFillW, recTrack.h}, 3,
                         accPx[0], accPx[1], accPx[2], 235);

  drawSpectrumBars(surf, ui.studioSpectrum, player, theme);

  surf.drawRoundedFill(ui.studioWave, 12, 8, 12, 20, 102);
  surf.drawRoundedBorder(ui.studioWave, 12, 255, 255, 255, 26);
  drawMirroredWaveform(surf, ui.studioWave, player.elapsed, theme);

  // Bottom Floating Player Bar content: Mini cover, 5 transport buttons, Scrubber, Volume
  if (!player.cover.pixels.empty()) {
    surf.drawRoundedImageMini(player.cover.pixels, Cover::size,
                              player.coverVersion, {73, 658}, 54, 10);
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

  drawTransportIcons(surf, player, ui, mx, my, lDown, theme);

  {
    int trackH = (int)round(4.0f + 3.0f * player.scrubHover);
    int trackY = 684 - trackH / 2;
    surf.drawRoundedFill({450, trackY, 380, trackH}, trackH / 2 + 1, 255, 255,
                         255, 42);
    int fillW = (int)round(380.0f * progress);
    if (fillW > 0)
      surf.drawRoundedFill({450, trackY, fillW, trackH}, trackH / 2 + 1,
                           accPx[0], accPx[1], accPx[2], 245);
    float thumbR = 3.5f + 3.0f * player.scrubHover;
    if (fillW > 0 || player.scrubHover > 0.05f) {
      float tx = 450.0f + float(fillW);
      if (player.scrubHover > 0.05f)
        surf.drawSoftCircle(tx, 684.0f, thumbR + 4.0f, accPx[0], accPx[1],
                            accPx[2], (unsigned char)(70 * player.scrubHover));
      surf.drawSoftCircle(tx, 684.0f, thumbR, 255, 255, 255, 255);
    }
  }

  {
    int vol = audio::volume();
    int vH = (int)round(4.0f + 3.0f * player.volHover);
    int vY = 658 - vH / 2;
    surf.drawRoundedFill({1028, vY, 104, vH}, vH / 2 + 1, 255, 255, 255, 42);
    int vW = (int)round(104.0f * vol / 100.0f);
    if (vW > 0)
      surf.drawRoundedFill({1028, vY, vW, vH}, vH / 2 + 1, acc2Px[0], acc2Px[1],
                           acc2Px[2], 245);
    float thumbR = 4.5f + 2.0f * player.volHover;
    surf.drawSoftCircle(1028.0f + float(vW), 658.0f, thumbR, 255, 255, 255,
                        255);
  }

  // High-contrast typography (strictly syllabus techniques on screen)
  ColorF brightAccent = {std::min(255.0f, theme.accent.r * 0.78f + 62.0f),
                         std::min(255.0f, theme.accent.g * 0.78f + 62.0f),
                         std::min(255.0f, theme.accent.b * 0.78f + 62.0f)};
  COLORREF whiteRef = RGB(255, 255, 255);
  COLORREF secRef = toColorRef(theme.textSecondary);
  COLORREF accRef = toColorRef(brightAccent);

  char pctRaw[32];
  std::snprintf(pctRaw, sizeof(pctRaw), "%.1f%%", progress * 100.0);
  std::wstring pctBuf = asciiToWide(pctRaw);
  std::wstring segInfo =
      formatWithCommas(player.drawnSegments) + L" / " +
      formatWithCommas(player.cover.segments.size()) + L" líneas";
  char volRaw[16];
  std::snprintf(volRaw, sizeof(volRaw), "%3d%%", audio::volume());
  std::wstring volBuf = asciiToWide(volRaw);
  std::wstring statusText = buildStatusLine(player);

  surf.presentToBgi([&](HDC hdc) {
    surf.drawText(hdc, surf.fonts.brand, L"AudioWave", {60, 18, 114, 32},
                  whiteRef, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    surf.drawText(hdc, surf.fonts.bodyBold, L"Abrir",
                  {ui.btnOpen.x + 28, ui.btnOpen.y, ui.btnOpen.w - 34,
                   ui.btnOpen.h},
                  whiteRef, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    surf.drawText(hdc, surf.fonts.body, statusText,
                  {ui.topPill.x + 34, ui.topPill.y, ui.topPill.w - 48,
                   ui.topPill.h},
                  secRef,
                  DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);

    // Left panel metadata + syllabus summary
    surf.drawText(hdc, surf.fonts.titleLarge, player.title, {52, 378, 376, 30},
                  whiteRef,
                  DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    surf.drawText(hdc, surf.fonts.body, player.artist, {52, 410, 376, 22},
                  secRef,
                  DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    surf.drawText(hdc, surf.fonts.caption, L"Paleta dinámica de la portada",
                  {178, 466, 240, 20}, secRef,
                  DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    surf.drawText(hdc, surf.fonts.bodyBold,
                  L"Transformaciones 2D (Matrices 3×3)", {66, 518, 348, 20},
                  whiteRef, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    surf.drawText(
        hdc, surf.fonts.caption,
        L"Rotación pivote · Escalamiento punto fijo · Pintor",
        {66, 540, 348, 20}, secRef,
        DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);

    // Right panel telemetry (strictly syllabus concepts)
    surf.drawText(hdc, surf.fonts.heading, L"Trazado progresivo de contornos",
                  {824, 88, 404, 24}, whiteRef,
                  DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    surf.drawText(hdc, surf.fonts.tabularBig, pctBuf, {824, 114, 150, 34},
                  accRef, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    surf.drawText(hdc, surf.fonts.tabular, segInfo, {980, 124, 248, 22},
                  secRef, DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
    surf.drawText(hdc, surf.fonts.caption,
                  L"Algoritmo de Bresenham · Circunferencia Punto Medio",
                  {824, 174, 404, 20}, secRef,
                  DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    surf.drawText(hdc, surf.fonts.caption,
                  L"Barras reactivas · Relleno de polígonos (Scan Line)",
                  {824, 194, 404, 18}, secRef,
                  DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    surf.drawText(
        hdc, surf.fonts.caption,
        L"Onda de audio · Algoritmo DDA + Reflexión 2D (Matrices 3×3)",
        {510, 418, 520, 20}, secRef, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    if (player.cover.segments.empty()) {
      surf.drawText(hdc, surf.fonts.body, L"Abre una canción con portada",
                    ui.studioContour, secRef,
                    DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    }

    // Repeat-One "1" badge inside repeat loop
    if (player.repeat == REPEAT_ONE) {
      surf.drawText(hdc, surf.fonts.badgeSmall, L"1",
                    {ui.btnRepeat.x + 13, ui.btnRepeat.y + 13, 14, 14}, accRef,
                    DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    }

    // Bottom floating player bar typography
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
    surf.drawText(hdc, surf.fonts.tabular, volBuf, {1176, 648, 52, 20}, secRef,
                  DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
  });
}
}

int main() {
  std::srand((unsigned)std::time(nullptr));
  if (!audio::initialize()) {
    MessageBoxA(nullptr, "No se pudo iniciar el dispositivo de audio.",
                "AudioWave", MB_ICONERROR);
    return 1;
  }

  // 1 ms Windows multimedia timer precision for smooth 60 FPS frame pacing
  timeBeginPeriod(1);

  int screenW = GetSystemMetrics(SM_CXSCREEN);
  int screenH = GetSystemMetrics(SM_CYSCREEN);
  int winLeft = std::max(0, (screenW - width) / 2);
  int winTop = std::max(0, (screenH - (height + 40)) / 2);
  initwindow(width, height, "AudioWave", winLeft, winTop, true, true);
  attachWindowHooks();

  GlassySurface surface;
  surface.init();
  LayoutRects ui;

  // Pre-bake static 1280x720 glass panels, shadows & specular edges once!
  GlassStyle leftStyle;
  leftStyle.radius = 16;
  leftStyle.frostAlpha = 18;
  leftStyle.darkAlpha = 104;
  leftStyle.borderTopAlpha = 48;
  leftStyle.borderBottomAlpha = 18;
  leftStyle.shadowOffsetY = 8;
  leftStyle.shadowSpread = 16;
  leftStyle.accentGlow = true;

  GlassStyle rightStyle = leftStyle;
  rightStyle.accentGlow = false;

  GlassStyle barStyle;
  barStyle.radius = 20;
  barStyle.frostAlpha = 20;
  barStyle.darkAlpha = 148;
  barStyle.borderTopAlpha = 56;
  barStyle.borderBottomAlpha = 22;
  barStyle.shadowOffsetY = 8;
  barStyle.shadowSpread = 16;
  barStyle.accentGlow = true;

  surface.bakeStaticLayout({{ui.leftPanel, leftStyle},
                            {ui.rightPanel, rightStyle},
                            {ui.playerBar, barStyle}});

  Player player;
  int count = 0;
  wchar_t **args = CommandLineToArgvW(GetCommandLineW(), &count);
  if (args && count > 1) {
    std::vector<std::wstring> initial;
    for (int i = 1; i < count; ++i)
      initial.emplace_back(args[i]);
    openDroppedList(player, initial);
  }
  if (args)
    LocalFree(args);

  using Clock = std::chrono::high_resolution_clock;
  auto lastTick = Clock::now();

  while (!windowClosing.load(std::memory_order_acquire) &&
         handleKeyboard(player)) {
    auto frameStart = Clock::now();
    float dt = std::chrono::duration<float>(frameStart - lastTick).count();
    lastTick = frameStart;
    dt = std::max(0.001f, std::min(dt, 0.05f));

    auto dropped = takeDroppedFiles();
    if (!dropped.empty())
      openDroppedList(player, dropped);
    int wheel = pendingWheel.exchange(0, std::memory_order_relaxed);
    if (wheel != 0)
      audio::setVolume(audio::volume() + wheel);

    handleMouse(player, ui);
    renderFrame(surface, player, ui, dt);

    auto frameEnd = Clock::now();
    double elapsedMs =
        std::chrono::duration<double, std::milli>(frameEnd - frameStart).count();
    int sleepMs = int(16.6 - elapsedMs);
    if (sleepMs >= 1)
      Sleep((DWORD)sleepMs);
  }

  bindCanvas(nullptr, 0, 0);
  detachWindowHooks();
  surface.shutdown();
  audio::shutdown();
  closegraph();
  timeEndPeriod(1);
  return 0;
}
