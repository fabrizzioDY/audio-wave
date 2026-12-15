#include "audio.h"
#include "portada.h"
#include "libs/graphics.h"

#include <commdlg.h>
#include <shellapi.h>
#include <algorithm>
#include <atomic>
#include <cstdio>
#include <cstring>

namespace {
const int width = 1200, height = 800;
const int background = COLOR(10, 16, 29);
const int accent = COLOR(75, 225, 170);
const int label = COLOR(147, 210, 226);
const int textColor = COLOR(225, 232, 240);
const int border = COLOR(48, 65, 82);

HWND bgiWindow = nullptr;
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

struct Page {
  bool ready = false;
  size_t segments = 0;
  int progress = 0;
  int seconds = -1;
  int volume = -1;
  int playing = -1;
};

struct Player {
  Cover cover;
  std::string title = "Elige una cancion para comenzar";
  std::string message = "Presiona O para abrir un archivo MP3, WAV o FLAC.";
  bool compare = false;
  bool draggingVolume = false;
  Page pages[2];
};

void invalidate(Player &player) {
  for (Page &page : player.pages)
    page = Page();
}

void openTrack(Player &player, const std::wstring &path) {
  invalidate(player);
  if (!audio::open(path)) {
    player.message = "No se pudo reproducir el archivo seleccionado.";
    return;
  }
  size_t sep = path.find_last_of(L"\\/");
  std::wstring name =
      (sep == std::wstring::npos) ? path : path.substr(sep + 1);
  char title[512] = {};
  WideCharToMultiByte(CP_ACP, 0, name.substr(0, 70).c_str(), -1, title,
                      sizeof(title), nullptr, nullptr);
  player.title = title;
  player.cover = loadCover(path);
  if (player.cover.pixels.empty())
    player.message =
        "Sin portada. Coloca cover.jpg o cover.png junto a la cancion.";
  else if (player.cover.segments.empty())
    player.message = "No se detectaron contornos en la portada.";
  else
    player.message = "Reconstruccion progresiva: Sobel + Bresenham";
}

void chooseTrack(Player &player) {
  wchar_t path[4096] = {};
  OPENFILENAMEW dialog = {};
  dialog.lStructSize = sizeof(dialog);
  dialog.hwndOwner = bgiWindow ? bgiWindow : GetForegroundWindow();
  dialog.lpstrTitle = L"AudioWave: abrir cancion";
  dialog.lpstrFilter = L"Audio (MP3, WAV, FLAC)\0*.mp3;*.wav;*.flac\0";
  dialog.lpstrFile = path;
  dialog.nMaxFile = sizeof(path) / sizeof(path[0]);
  dialog.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;
  bool chosen = GetOpenFileNameW(&dialog) != 0;
  clearmouseclick(WM_LBUTTONDOWN);
  clearmouseclick(WM_LBUTTONUP);
  player.draggingVolume = false;
  if (chosen)
    openTrack(player, path);
}

void toggleCover(Player &player) {
  player.compare = !player.compare;
  invalidate(player);
}

bool handleKeyboard(Player &player) {
  while (kbhit()) {
    int key = getch();
    if (key == 0 || key == 224) {
      int arrow = getch();
      if (arrow == KEY_UP)
        audio::setVolume(audio::volume() + 5);
      if (arrow == KEY_DOWN)
        audio::setVolume(audio::volume() - 5);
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
      toggleCover(player);
      break;
    case 'r':
    case 'R':
      audio::restart();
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

void handleMouse(Player &player) {
  if (ismouseclick(WM_LBUTTONDOWN)) {
    int x, y;
    getmouseclick(WM_LBUTTONDOWN, x, y);
    if (y >= 26 && y <= 66) {
      if (x >= 465 && x <= 570)
        chooseTrack(player);
      else if (x >= 595 && x <= 800)
        toggleCover(player);
      else if (x >= 955 && x <= 985)
        audio::setVolume(audio::volume() - 5);
      else if (x >= 1110 && x <= 1140)
        audio::setVolume(audio::volume() + 5);
      else if (x >= 990 && x <= 1105) {
        player.draggingVolume = true;
        audio::setVolume(x - 998);
      }
    } else if ((x - 84) * (x - 84) + (y - 749) * (y - 749) <= 24 * 24) {
      audio::togglePlayback();
    } else if (x >= 130 && x <= 1140 && y >= 737 && y <= 761) {
      audio::seek((x - 130) / 1010.0f);
    }
  }
  if (ismouseclick(WM_LBUTTONUP)) {
    clearmouseclick(WM_LBUTTONUP);
    player.draggingVolume = false;
  }
  if (player.draggingVolume && (GetAsyncKeyState(VK_LBUTTON) & 0x8000) == 0)
    player.draggingVolume = false;
  if (player.draggingVolume)
    audio::setVolume(mousex() - 998);
}

void text(int x, int y, std::string value, int color = textColor) {
  if (value.empty())
    return;
  setcolor(color);
  outtextxy(x, y, &value[0]);
}

void clearRegion(int x1, int y1, int x2, int y2) {
  setviewport(x1, y1, x2, y2, 1);
  clearviewport();
  setviewport(0, 0, width - 1, height - 1, 1);
}

void frame(int x1, int y1, int x2, int y2) {
  bresenham({x1, y1}, {x2, y1}, border);
  bresenham({x2, y1}, {x2, y2}, border);
  bresenham({x2, y2}, {x1, y2}, border);
  bresenham({x1, y2}, {x1, y1}, border);
}

void fill(int x1, int y1, int x2, int y2, int color) {
  if (x1 <= x2)
    scanLine({{x1, y1}, {x2, y1}, {x2, y2}, {x1, y2}}, color);
}

void drawLayout(const Player &player) {
  setbkcolor(background);
  cleardevice();
  settextstyle(DEFAULT_FONT, HORIZ_DIR, 3);
  text(60, 34, "AudioWave", accent);
  settextstyle(DEFAULT_FONT, HORIZ_DIR, 1);
  frame(465, 26, 570, 66);
  text(495, 41, "Abrir");
  frame(595, 26, 800, 66);
  text(635, 41, player.compare ? "Ocultar portada" : "Ver portada");
  text(60, 84,
       "O abrir  |  Arrastra audio  |  ESPACIO pausa  |  R repetir  |  V "
       "portada  |  +/- volumen  |  ESC salir",
       label);
  text(60, 110, player.title);
  text(60, 134, player.message, label);
  if (player.compare) {
    frame(60, 164, 570, 549);
    text(80, 181, "PORTADA ORIGINAL", label);
    if (player.cover.pixels.empty())
      text(238, 358, "Sin portada");
    else
      drawOriginal(player.cover, {165, 217});
  }
  int left = player.compare ? 630 : 345;
  frame(left, 164, left + 510, 549);
  text(left + 20, 181, "CONTORNOS RECONSTRUIDOS", label);
  if (player.cover.segments.empty())
    text(left + 190, 358, "Sin contornos");
  frame(60, 570, 1140, 710);
  text(78, 584, "SENAL DE AUDIO EN TIEMPO REAL  /  DDA", label);
  fill(130, 746, 1140, 753, border);
  text(895, 772, "Contornos: Sobel + Bresenham", label);
}

void drawWaveform() {
  clearRegion(77, 602, 1123, 706);
  bresenham({78, 654}, {1122, 654}, border);
  auto samples = audio::waveform();
  Matrix3 screen = multiply(translation(78, 654),
                            scaling(1044.0 / (samples.size() - 1), -50));
  Point previous = transform(screen, 0, 0);
  for (size_t i = 0; i < samples.size(); ++i) {
    float value = std::max(-1.0f, std::min(1.0f, samples[i]));
    Point current = transform(screen, i, value);
    if (i > 0)
      dda(previous, current, accent);
    previous = current;
  }
}

void drawControls(Page &page, int seconds) {
  if (page.playing != audio::playing()) {
    page.playing = audio::playing();
    clearRegion(60, 725, 108, 773);
    midpointCircle({84, 749}, 22, accent);
    if (page.playing) {
      fill(77, 740, 81, 759, accent);
      fill(87, 740, 91, 759, accent);
    } else {
      scanLine({{78, 738}, {78, 760}, {96, 749}}, accent);
    }
  }
  if (page.volume != audio::volume()) {
    page.volume = audio::volume();
    clearRegion(840, 26, 1140, 66);
    char volume[20];
    std::snprintf(volume, sizeof(volume), "VOL %3d%%", page.volume);
    text(853, 41, volume, label);
    text(966, 41, "-");
    text(1121, 41, "+");
    int kx = 998 + page.volume;
    if (kx - 8 >= 998)
      fill(998, 44, kx - 8, 49, accent);
    if (kx + 8 <= 1098)
      fill(kx + 8, 44, 1098, 49, border);
    midpointCircle({kx, 46}, 7, accent);
  }
  if (page.seconds != seconds) {
    page.seconds = seconds;
    clearRegion(130, 768, 320, 792);
    int total = int(audio::duration());
    char time[64];
    std::snprintf(time, sizeof(time), "%02d:%02d / %02d:%02d", seconds / 60,
                  seconds % 60, total / 60, total % 60);
    text(130, 772, time);
  }
}

void render(Player &player, Page &page) {
  if (!page.ready) {
    drawLayout(player);
    page.ready = true;
  }
  float seconds = audio::position();
  float progress = std::max(
      0.0f, std::min(1.0f, seconds / (audio::duration() > 0 ? audio::duration()
                                                            : 180.0f)));
  size_t target = size_t(player.cover.segments.size() * progress);
  Point origin = {player.compare ? 735 : 450, 217};
  if (target < page.segments) {
    clearRegion(origin.x, origin.y, origin.x + Cover::size - 1,
                origin.y + Cover::size - 1);
    page.segments = 0;
  }
  drawContours(player.cover, origin, page.segments, target);
  page.segments = target;
  int progressWidth = int(progress * 1011);
  if (progressWidth < page.progress)
    fill(130 + progressWidth, 746, 129 + page.progress, 753, border);
  else if (progressWidth > page.progress)
    fill(130 + page.progress, 746, 129 + progressWidth, 753, accent);
  page.progress = progressWidth;
  drawControls(page, int(seconds));
  drawWaveform();
  swapbuffers();
}
}

int main() {
  if (!audio::initialize()) {
    MessageBoxA(nullptr, "No se pudo iniciar el dispositivo de audio.",
                "AudioWave", MB_ICONERROR);
    return 1;
  }
  initwindow(width, height, "AudioWave", 0, 0, true, true);
  attachWindowHooks();
  Player player;
  int count = 0;
  wchar_t **args = CommandLineToArgvW(GetCommandLineW(), &count);
  if (args && count > 1)
    openTrack(player, args[1]);
  if (args)
    LocalFree(args);
  int page = 0;
  while (!windowClosing.load(std::memory_order_acquire) &&
         handleKeyboard(player)) {
    std::wstring dropped = takeDroppedFile();
    if (!dropped.empty())
      openTrack(player, dropped);
    int wheel = pendingWheel.exchange(0, std::memory_order_relaxed);
    if (wheel != 0)
      audio::setVolume(audio::volume() + wheel);
    handleMouse(player);
    render(player, player.pages[page]);
    page = 1 - page;
    delay(16);
  }
  detachWindowHooks();
  audio::shutdown();
  closegraph();
  return 0;
}
