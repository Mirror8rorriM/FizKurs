#define NOMINMAX
#include <windows.h>
#include <windowsx.h>

#include <algorithm>
#include <chrono>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <string>

#include "Rope.h"

const int WIDTH = 1090, HEIGHT = 720;
const int GROUND = 650, OFFSET = 35, SCALE = 85;
Rope rope;
Vec2 target = rope.anchor;
bool paused = false, dragging = false;
double accumulator = 0;
auto previous = std::chrono::steady_clock::now();

int sx(double x) { return OFFSET + int(x * SCALE); }
int sy(double y) { return GROUND - int(y * SCALE); }

std::wstring number(double x, int precision = 2) {
  std::wostringstream s;
  s << std::fixed << std::setprecision(precision) << x;
  return s.str();
}

void label(HDC dc, int x, int y, const std::wstring& text,
           COLORREF color = RGB(35, 44, 58)) {
  SetTextColor(dc, color);
  TextOutW(dc, x, y, text.c_str(), int(text.size()));
}
void fill(HDC dc, int l, int t, int r, int b, COLORREF color) {
  RECT rect{l, t, r, b};
  HBRUSH brush = CreateSolidBrush(color);
  FillRect(dc, &rect, brush);
  DeleteObject(brush);
}
void line(HDC dc, int x1, int y1, int x2, int y2, int width, COLORREF color) {
  HPEN pen = CreatePen(PS_SOLID, width, color);
  HGDIOBJ old = SelectObject(dc, pen);
  MoveToEx(dc, x1, y1, nullptr);
  LineTo(dc, x2, y2);
  SelectObject(dc, old);
  DeleteObject(pen);
}
void circle(HDC dc, int x, int y, int r, COLORREF color) {
  HBRUSH brush = CreateSolidBrush(color);
  HGDIOBJ oldBrush = SelectObject(dc, brush);
  HGDIOBJ oldPen = SelectObject(dc, GetStockObject(NULL_PEN));
  Ellipse(dc, x - r, y - r, x + r + 1, y + r + 1);
  SelectObject(dc, oldPen);
  SelectObject(dc, oldBrush);
  DeleteObject(brush);
}

void draw(HDC dc, const Rope& r, bool isPaused) {
  fill(dc, 0, 0, WIDTH, HEIGHT, RGB(245, 248, 251));
  fill(dc, 780, 0, WIDTH, HEIGHT, RGB(230, 237, 244));
  SetBkMode(dc, TRANSPARENT);
  HFONT font = CreateFontW(-19, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0,
                           0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
  HFONT title = CreateFontW(-26, 0, 0, 0, FW_BOLD, 0, 0, 0, DEFAULT_CHARSET, 0,
                            0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
  HGDIOBJ old = SelectObject(dc, title);
  label(dc, 24, 15, L"Верёвка и груз");
  label(dc, 800, 20, L"Параметры");
  SelectObject(dc, font);
  label(dc, 24, 51, L"Модель PBD  /  30 сегментов  /  1 клетка = 1 м");
  for (int i = 0; i <= 8; i++) {
    line(dc, sx(i), 85, sx(i), GROUND, 1, RGB(221, 229, 236));
  }
  for (int i = 1; i <= 6; i++) {
    line(dc, 35, sy(i), 760, sy(i), 1, RGB(221, 229, 236));
    label(dc, 10, sy(i) - 10, number(i, 0));
  }
  fill(dc, 0, GROUND, 780, HEIGHT, RGB(205, 217, 225));
  line(dc, 0, GROUND, 780, GROUND, 3, RGB(80, 98, 110));
  for (int i = 0; i <= 8; i++) label(dc, sx(i) + 3, 655, number(i, 0));
  label(dc, 20, 681, L"Пол: y = 0 м");
  for (int i = 0; i < SEGMENTS; i++) {
    Vec2 a = r.points[i].pos, b = r.points[i + 1].pos;
    line(dc, sx(a.x), sy(a.y), sx(b.x), sy(b.y), 4, RGB(41, 118, 144));
  }
  for (int i = 1; i <= SEGMENTS; i++)
    circle(dc, sx(r.points[i].pos.x), sy(r.points[i].pos.y), 3,
           RGB(28, 82, 107));
  Vec2 end = r.points[SEGMENTS].pos;
  if (r.loaded) {
    circle(dc, sx(end.x), sy(end.y), int(LOAD_RADIUS * SCALE),
           RGB(204, 96, 47));
    label(dc, sx(end.x) + 24, sy(end.y) - 10, number(r.loadMass, 1) + L" кг");
  }
  circle(dc, sx(r.anchor.x), sy(r.anchor.y), 9, RGB(40, 53, 65));
  label(dc, sx(r.anchor.x) + 13, sy(r.anchor.y) - 28, L"Крепление");

  int y = 73;
  label(dc, 800, y, r.loaded ? L"Режим: с грузом" : L"Режим: свободный конец");
  y += 34;
  label(dc, 800, y, L"Масса груза: " + number(r.loadMass, 1) + L" кг");
  y += 34;
  label(dc, 800, y, L"Итераций: " + number(r.iterations, 0));
  y += 34;
  label(dc, 800, y, L"Шаг: 1/240 с");
  y += 34;
  label(dc, 800, y, L"Время: " + number(r.time) + L" с");
  y += 42;
  label(dc, 800, y, L"Ошибка сегмента: " + number(r.error(), 3) + L" %");
  y += 34;
  label(dc, 800, y, L"Максимум: " + number(r.peakError, 3) + L" %");
  y += 40;
  line(dc, 800, y, 1070, y, 1, RGB(170, 190, 204));
  y += 16;
  SelectObject(dc, title);
  label(dc, 800, y, L"Управление");
  y += 39;
  SelectObject(dc, font);
  label(dc, 800, y, L"ЛКМ: двигать крепление");
  y += 32;
  label(dc, 800, y, L"1 / 2: без груза / груз");
  y += 32;
  label(dc, 800, y, L"+ / -: масса груза");
  y += 32;
  label(dc, 800, y, L"↑ / ↓: число итераций");
  y += 32;
  label(dc, 800, y, L"T: столкновение с полом");
  y += 32;
  label(dc, 800, y, L"R: сброс сцены");
  y += 32;
  label(dc, 800, y, L"Пробел: пауза");
  y += 32;
  label(dc, 800, y, isPaused ? L"ПАУЗА" : L"СИМУЛЯЦИЯ", RGB(24, 105, 87));
  SelectObject(dc, old);
  DeleteObject(font);
  DeleteObject(title);
}

// Same renderer as the actual window, used for report frames.
void saveFrame(const Rope& r, const char* filename) {
  HDC screen = GetDC(nullptr);
  HDC dc = CreateCompatibleDC(screen);
  BITMAPINFO info{};
  info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
  info.bmiHeader.biWidth = WIDTH;
  info.bmiHeader.biHeight = HEIGHT;
  info.bmiHeader.biPlanes = 1;
  info.bmiHeader.biBitCount = 32;
  info.bmiHeader.biCompression = BI_RGB;
  void* pixels = nullptr;
  HBITMAP bmp =
      CreateDIBSection(dc, &info, DIB_RGB_COLORS, &pixels, nullptr, 0);
  HGDIOBJ old = SelectObject(dc, bmp);
  draw(dc, r, true);
  GdiFlush();
  BITMAPFILEHEADER header{};
  header.bfType = 0x4D42;
  header.bfOffBits = sizeof(header) + sizeof(BITMAPINFOHEADER);
  header.bfSize = header.bfOffBits + WIDTH * HEIGHT * 4;
  std::ofstream out(filename, std::ios::binary);
  out.write(reinterpret_cast<char*>(&header), sizeof(header));
  out.write(reinterpret_cast<char*>(&info.bmiHeader), sizeof(BITMAPINFOHEADER));
  out.write(static_cast<char*>(pixels), WIDTH * HEIGHT * 4);
  SelectObject(dc, old);
  DeleteObject(bmp);
  DeleteDC(dc);
  ReleaseDC(nullptr, screen);
}

void runTests() {
  std::ofstream out("results.csv");
  out << std::fixed << std::setprecision(8);
  out << "series,iterations,mass_kg,peak_error_pct,final_error_pct,mean_step_"
         "us,end_x_1s,end_y_1s,end_x_6s,end_y_6s,anchor_error_m,min_clearance_"
         "m\n";
  auto experiment = [&](const char* name, int it, double mass, Vec2 start,
                        double g, bool move) {
    Rope r;
    r.iterations = it;
    r.loaded = mass > 0;
    r.loadMass = mass;
    r.reset(start);
    double anchorError = 0, clearance = 100;
    Vec2 end1{};
    double elapsed = 0;
    for (int step = 0; step < 1440; step++) {
      if (move) r.anchor.x = start.x + 0.4 * sin(2 * r.time);
      auto before = std::chrono::steady_clock::now();
      r.step(g);
      elapsed += std::chrono::duration<double, std::micro>(
                     std::chrono::steady_clock::now() - before)
                     .count();
      Vec2 a = r.points[0].pos - r.anchor;
      anchorError = std::max(anchorError, sqrt(a.x * a.x + a.y * a.y));
      for (int i = 1; i <= SEGMENTS; i++)
        clearance = std::min(clearance, r.points[i].pos.y - r.radius(i));
      if (step == 239) end1 = r.points[SEGMENTS].pos;
      if (step == 239 && it == 40 && mass == 1 && !move && g != 0 &&
          start.y > 4)
        saveFrame(r, "swing.bmp");
      if (step == 479 && start.y < 3) saveFrame(r, "floor.bmp");
      if (step == 239 && mass == 0) saveFrame(r, "free.bmp");
    }
    Vec2 end = r.points[SEGMENTS].pos;
    out << name << ',' << it << ',' << mass << ',' << r.peakError << ','
        << r.error() << ',' << elapsed / 1440 << ',' << end1.x << ',' << end1.y
        << ',' << end.x << ',' << end.y << ',' << anchorError << ','
        << clearance << '\n';
  };
  for (int it : {5, 10, 20, 40, 80})
    experiment("iterations", it, 1, {3.2, 4.4}, GRAVITY, false);
  for (double mass : {0.0, 0.5, 2.0})
    experiment("mass", 40, mass, {3.2, 4.4}, GRAVITY, false);
  experiment("floor", 40, 1, {3.2, 2.0}, GRAVITY, false);
  experiment("moving_anchor", 40, 1, {3.2, 4.4}, GRAVITY, true);
  experiment("zero_gravity", 40, 1, {3.2, 4.4}, 0, false);
}

void resetScene(double height) {
  rope.reset({3.2, height});
  target = rope.anchor;
}

LRESULT CALLBACK WindowProc(HWND hwnd, UINT msg, WPARAM w, LPARAM l) {
  switch (msg) {
    case WM_TIMER: {
      auto now = std::chrono::steady_clock::now();
      double elapsed = std::chrono::duration<double>(now - previous).count();
      previous = now;
      if (!paused) {
        accumulator += std::min(elapsed, 0.1);
        while (accumulator >= DT) {
          Vec2 d = target - rope.anchor;
          double n = sqrt(d.x * d.x + d.y * d.y);
          // Limit the speed of the dragged anchor to 3 m/s.
          if (n > 3 * DT) d = d * (3 * DT / n);
          rope.anchor = rope.anchor + d;
          rope.step();
          accumulator -= DT;
        }
      }
      InvalidateRect(hwnd, nullptr, FALSE);
      return 0;
    }
    case WM_PAINT: {
      PAINTSTRUCT ps;
      HDC dc = BeginPaint(hwnd, &ps);
      HDC mem = CreateCompatibleDC(dc);
      HBITMAP bmp = CreateCompatibleBitmap(dc, WIDTH, HEIGHT);
      HGDIOBJ old = SelectObject(mem, bmp);
      draw(mem, rope, paused);
      BitBlt(dc, 0, 0, WIDTH, HEIGHT, mem, 0, 0, SRCCOPY);
      SelectObject(mem, old);
      DeleteObject(bmp);
      DeleteDC(mem);
      EndPaint(hwnd, &ps);
      return 0;
    }
    case WM_LBUTTONDOWN:
      if (abs(GET_X_LPARAM(l) - sx(rope.anchor.x)) < 22 &&
          abs(GET_Y_LPARAM(l) - sy(rope.anchor.y)) < 22) {
        dragging = true;
        SetCapture(hwnd);
      }
      return 0;
    case WM_MOUSEMOVE:
      if (dragging) {
        target.x =
            std::clamp((GET_X_LPARAM(l) - OFFSET) / double(SCALE), 3.15, 5.3);
        target.y =
            std::clamp((GROUND - GET_Y_LPARAM(l)) / double(SCALE), 0.6, 6.0);
      }
      return 0;
    case WM_LBUTTONUP:
      if (dragging) {
        dragging = false;
        ReleaseCapture();
      }
      return 0;
    case WM_CAPTURECHANGED:
      dragging = false;
      return 0;
    case WM_KEYDOWN:
      if (w == '1' || w == '2') {
        rope.loaded = w == '2';
        rope.updateMass();
        rope.peakError = 0;
      }
      if (w == VK_OEM_PLUS || w == VK_ADD) {
        rope.loadMass = std::min(5.0, rope.loadMass + 0.5);
        rope.updateMass();
        rope.peakError = 0;
      }
      if (w == VK_OEM_MINUS || w == VK_SUBTRACT) {
        rope.loadMass = std::max(0.5, rope.loadMass - 0.5);
        rope.updateMass();
        rope.peakError = 0;
      }
      if (w == VK_UP) {
        rope.iterations = std::min(80, rope.iterations + 5);
        rope.peakError = 0;
      }
      if (w == VK_DOWN) {
        rope.iterations = std::max(5, rope.iterations - 5);
        rope.peakError = 0;
      }
      if (w == 'R') resetScene(4.4);
      if (w == 'T') resetScene(2.0);
      if (w == VK_SPACE && !(l & (1LL << 30))) paused = !paused;
      return 0;
    case WM_DESTROY:
      KillTimer(hwnd, 1);
      PostQuitMessage(0);
      return 0;
  }
  return DefWindowProcW(hwnd, msg, w, l);
}

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR command, int show) {
  if (std::wstring(command).find(L"--test") != std::wstring::npos) {
    runTests();
    return 0;
  }
  resetScene(4.4);
  WNDCLASSW wc{};
  wc.lpfnWndProc = WindowProc;
  wc.hInstance = instance;
  wc.lpszClassName = L"RopeSimulation";
  wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
  RegisterClassW(&wc);
  DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
  RECT rect{0, 0, WIDTH, HEIGHT};
  AdjustWindowRect(&rect, style, FALSE);
  HWND hwnd = CreateWindowW(wc.lpszClassName, L"Моделирование верёвки", style,
                            CW_USEDEFAULT, CW_USEDEFAULT,
                            rect.right - rect.left, rect.bottom - rect.top,
                            nullptr, nullptr, instance, nullptr);
  if (!hwnd) return 1;
  ShowWindow(hwnd, show);
  previous = std::chrono::steady_clock::now();
  SetTimer(hwnd, 1, 16, nullptr);
  MSG msg;
  while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
    TranslateMessage(&msg);
    DispatchMessageW(&msg);
  }
  return 0;
}
