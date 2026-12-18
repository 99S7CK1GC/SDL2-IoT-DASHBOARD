#include "DashboardUI.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <iostream>

namespace {

constexpr double PI = 3.14159265358979323846;

// ─── Design Tokens (Silver / Obsidian Instrument Palette) ─────────────────────
constexpr SDL_Color BG          = {  9,  12,  17, 255 }; // #090c11
constexpr SDL_Color HEADER_BG   = { 12,  16,  23, 255 }; // #0c1017
constexpr SDL_Color PANEL_BG    = { 14,  19,  28, 255 }; // #0e131c
constexpr SDL_Color PLOT_BG     = { 10,  14,  21, 255 }; // #0a0e15
constexpr SDL_Color BORDER      = { 34,  43,  58, 255 }; // #222b3a
constexpr SDL_Color BORDER_SOFT = { 24,  31,  44, 255 }; // #181f2c
constexpr SDL_Color HILITE      = {148, 163, 184,  22 }; // subtle top bevel

constexpr SDL_Color INK         = {241, 245, 249, 255 }; // #f1f5f9
constexpr SDL_Color BODY        = {203, 213, 225, 255 }; // #cbd5e1
constexpr SDL_Color MUTED       = {130, 145, 166, 255 }; // #8291a6
constexpr SDL_Color DIM         = { 86, 100, 120, 255 }; // #566478

// Single primary data accent + calm secondary tones (no neon slop)
constexpr SDL_Color ACCENT_BLUE   = { 96, 165, 250, 255 }; // #60a5fa
constexpr SDL_Color ACCENT_SILVER = {203, 213, 225, 255 }; // #cbd5e1
constexpr SDL_Color ACCENT_SLATE  = {148, 163, 184, 255 }; // #94a3b8

// Semantic status only
constexpr SDL_Color OK_COL      = { 52, 211, 153, 255 }; // #34d399
constexpr SDL_Color WARN_COL    = {245, 158,  11, 255 }; // #f59e0b
constexpr SDL_Color CRIT_COL    = {248, 113, 113, 255 }; // #f87171

// ─── Layout Metrics (1280x720) ────────────────────────────────────────────────
constexpr int PAD        = 14;
constexpr int GAP        = 10;
constexpr int HEADER_H   = 46;
constexpr int LEFT_W     = 244;
constexpr int RIGHT_W    = 304;
constexpr int CONSOLE_H  = 152;

// ─── Primitives ───────────────────────────────────────────────────────────────
void fill_rect(SDL_Renderer* r, int x, int y, int w, int h, SDL_Color c)
{
  SDL_SetRenderDrawColor(r, c.r, c.g, c.b, c.a);
  SDL_Rect rect = { x, y, w, h };
  SDL_RenderFillRect(r, &rect);
}

void draw_rect(SDL_Renderer* r, int x, int y, int w, int h, SDL_Color c)
{
  SDL_SetRenderDrawColor(r, c.r, c.g, c.b, c.a);
  SDL_Rect rect = { x, y, w, h };
  SDL_RenderDrawRect(r, &rect);
}

void draw_panel(SDL_Renderer* r, int x, int y, int w, int h, SDL_Color bg = PANEL_BG)
{
  fill_rect(r, x, y, w, h, bg);
  draw_rect(r, x, y, w, h, BORDER);
  SDL_SetRenderDrawColor(r, HILITE.r, HILITE.g, HILITE.b, HILITE.a);
  SDL_RenderDrawLine(r, x + 1, y + 1, x + w - 2, y + 1);
}

void fill_circle(SDL_Renderer* r, int cx, int cy, int radius, SDL_Color c)
{
  SDL_SetRenderDrawColor(r, c.r, c.g, c.b, c.a);
  for (int dy = -radius; dy <= radius; ++dy) {
    int dx = static_cast<int>(std::sqrt(static_cast<double>(radius * radius - dy * dy)));
    SDL_RenderDrawLine(r, cx - dx, cy + dy, cx + dx, cy + dy);
  }
}

void stroke_circle(SDL_Renderer* r, int cx, int cy, int radius, SDL_Color c, int segments = 72)
{
  SDL_SetRenderDrawColor(r, c.r, c.g, c.b, c.a);
  for (int i = 0; i < segments; ++i) {
    double a0 = (2.0 * PI * i) / segments;
    double a1 = (2.0 * PI * (i + 1)) / segments;
    int x0 = cx + static_cast<int>(std::round(std::cos(a0) * radius));
    int y0 = cy + static_cast<int>(std::round(std::sin(a0) * radius));
    int x1 = cx + static_cast<int>(std::round(std::cos(a1) * radius));
    int y1 = cy + static_cast<int>(std::round(std::sin(a1) * radius));
    SDL_RenderDrawLine(r, x0, y0, x1, y1);
  }
}

void draw_thick_line(SDL_Renderer* r, int x0, int y0, int x1, int y1, SDL_Color c)
{
  SDL_SetRenderDrawColor(r, c.r, c.g, c.b, c.a);
  SDL_RenderDrawLine(r, x0, y0, x1, y1);
  SDL_SetRenderDrawColor(r, c.r, c.g, c.b, static_cast<Uint8>(c.a * 0.55));
  SDL_RenderDrawLine(r, x0, y0 - 1, x1, y1 - 1);
  SDL_RenderDrawLine(r, x0, y0 + 1, x1, y1 + 1);
}

TTF_Font* open_first_font(const char* const* paths, size_t count, int size)
{
  for (size_t i = 0; i < count; ++i) {
    TTF_Font* f = TTF_OpenFont(paths[i], size);
    if (f) return f;
  }
  return nullptr;
}

SDL_Color status_color(SensorStatus s)
{
  if (s == SensorStatus::WARN) return WARN_COL;
  if (s == SensorStatus::CRIT) return CRIT_COL;
  return OK_COL;
}

const char* status_text(SensorStatus s)
{
  if (s == SensorStatus::WARN) return "WARN";
  if (s == SensorStatus::CRIT) return "CRIT";
  return "OK";
}

} // namespace

// ─── Constructor / Destructor ─────────────────────────────────────────────────
DashboardUI::DashboardUI(int w, int h) : win_w_(w), win_h_(h)
{
  window_ = SDL_CreateWindow(
    "IoT Telemetry Console",
    SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
    w, h,
    SDL_WINDOW_SHOWN
  );

  renderer_ = SDL_CreateRenderer(window_, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
  if (!renderer_)
    renderer_ = SDL_CreateRenderer(window_, -1, SDL_RENDERER_SOFTWARE);
  SDL_SetRenderDrawBlendMode(renderer_, SDL_BLENDMODE_BLEND);

  static const char* const mono_regular[] = {
    "/usr/share/fonts/TTF/CaskaydiaCoveNerdFontMono-Regular.ttf",
    "/usr/share/fonts/truetype/dejavu/DejaVuSansMono.ttf"
  };
  static const char* const mono_bold[] = {
    "/usr/share/fonts/TTF/CaskaydiaCoveNerdFontMono-Bold.ttf",
    "/usr/share/fonts/truetype/dejavu/DejaVuSansMono-Bold.ttf",
    "/usr/share/fonts/truetype/dejavu/DejaVuSansMono.ttf"
  };

  font_sm_   = open_first_font(mono_regular, 2, 11);
  font_md_   = open_first_font(mono_regular, 2, 12);
  font_lg_   = open_first_font(mono_bold,    3, 14);
  font_xl_   = open_first_font(mono_bold,    3, 25);
  font_bold_ = open_first_font(mono_bold,    3, 12);

  if (!font_md_)
    std::cerr << "Font Load Error: " << TTF_GetError() << "\n";
}

DashboardUI::~DashboardUI()
{
  auto close_if = [](TTF_Font*& f) {
    if (f) { TTF_CloseFont(f); f = nullptr; }
  };
  close_if(font_sm_);
  close_if(font_md_);
  close_if(font_lg_);
  close_if(font_xl_);
  close_if(font_bold_);
  if (renderer_) SDL_DestroyRenderer(renderer_);
  if (window_)   SDL_DestroyWindow(window_);
}

// ─── Events ───────────────────────────────────────────────────────────────────
bool DashboardUI::poll_events()
{
  SDL_Event e;
  while (SDL_PollEvent(&e)) {
    if (e.type == SDL_QUIT)
      running_ = false;
    else if (e.type == SDL_KEYDOWN && e.key.keysym.sym == SDLK_ESCAPE)
      running_ = false;
  }
  return running_;
}

// ─── Text helpers ─────────────────────────────────────────────────────────────
int DashboardUI::measure_text(const char* txt, TTF_Font* font) const
{
  if (!font || !txt || !txt[0]) return 0;
  int w = 0, h = 0;
  if (TTF_SizeUTF8(font, txt, &w, &h) != 0) return 0;
  return w;
}

int DashboardUI::draw_text(const char* txt, int x, int y, SDL_Color col, TTF_Font* font)
{
  if (!font || !txt || !txt[0]) return 0;
  SDL_Surface* surf = TTF_RenderUTF8_Blended(font, txt, col);
  if (!surf) return 0;
  SDL_Texture* tex = SDL_CreateTextureFromSurface(renderer_, surf);
  if (!tex) { SDL_FreeSurface(surf); return 0; }
  SDL_Rect dst = { x, y, surf->w, surf->h };
  SDL_RenderCopy(renderer_, tex, nullptr, &dst);
  int w = surf->w;
  SDL_FreeSurface(surf);
  SDL_DestroyTexture(tex);
  return w;
}

// ─── Background & Header ──────────────────────────────────────────────────────
void DashboardUI::draw_background()
{
  fill_rect(renderer_, 0, 0, win_w_, win_h_, BG);

  // Subtle architectural dot grid
  SDL_SetRenderDrawColor(renderer_, 148, 163, 184, 14);
  for (int y = HEADER_H + 20; y < win_h_; y += 28) {
    for (int x = 20; x < win_w_; x += 28) {
      SDL_RenderDrawPoint(renderer_, x, y);
    }
  }
}

void DashboardUI::draw_header(float fps)
{
  fill_rect(renderer_, 0, 0, win_w_, HEADER_H, HEADER_BG);
  SDL_SetRenderDrawColor(renderer_, BORDER.r, BORDER.g, BORDER.b, 255);
  SDL_RenderDrawLine(renderer_, 0, HEADER_H, win_w_, HEADER_H);

  // Left brand mark + title
  fill_rect(renderer_, PAD, 13, 3, 20, ACCENT_SILVER);
  int tx = PAD + 13;
  tx += draw_text("IOT TELEMETRY CONSOLE", tx, 14, INK, font_lg_);

  // Subtle stream pill
  int px = tx + 14;
  fill_rect(renderer_, px, 13, 118, 20, { 22, 29, 41, 255 });
  draw_rect(renderer_, px, 13, 118, 20, BORDER);
  draw_text("ESP32 · 350ms", px + 10, 16, MUTED, font_sm_);

  // Right status pill + real FPS
  int rx = win_w_ - PAD;
  int pill_w = 64;
  fill_rect(renderer_, rx - pill_w, 12, pill_w, 22, { 16, 40, 34, 255 });
  draw_rect(renderer_, rx - pill_w, 12, pill_w, 22, { 52, 211, 153, 110 });
  fill_circle(renderer_, rx - pill_w + 13, 23, 3, OK_COL);
  draw_text("LIVE", rx - pill_w + 22, 16, OK_COL, font_sm_);

  char fps_buf[32];
  if (fps > 0.5f)
    std::snprintf(fps_buf, sizeof(fps_buf), "%.0f FPS  ·  SDL2", fps);
  else
    std::snprintf(fps_buf, sizeof(fps_buf), "-- FPS  ·  SDL2");
  int fw = measure_text(fps_buf, font_sm_);
  draw_text(fps_buf, rx - pill_w - fw - 16, 16, MUTED, font_sm_);
}

// ─── Sensor Card ──────────────────────────────────────────────────────────────
void DashboardUI::draw_sensor_card(int x, int y, int w, int h,
                                   const char* label, float value, const char* unit,
                                   SensorStatus status, float lo, float hi, const char* sub)
{
  draw_panel(renderer_, x, y, w, h, PANEL_BG);

  SDL_Color sc = status_color(status);

  // Subtle warning/crit tint
  if (status != SensorStatus::OK) {
    fill_rect(renderer_, x + 1, y + 1, w - 2, h - 2, { sc.r, sc.g, sc.b, 12 });
  }

  // Crisp left indicator bar
  fill_rect(renderer_, x, y + 1, 3, h - 2, sc);

  // Top row: label + status badge
  draw_text(label, x + 14, y + 11, MUTED, font_sm_);
  const char* st = status_text(status);
  int st_w = measure_text(st, font_sm_);
  fill_circle(renderer_, x + w - st_w - 22, y + 17, 3, sc);
  draw_text(st, x + w - st_w - 14, y + 11, sc, font_sm_);

  // Big readout + exact-aligned unit
  char val_buf[32];
  std::snprintf(val_buf, sizeof(val_buf), "%.1f", value);
  int vw = draw_text(val_buf, x + 14, y + 32, INK, font_xl_);
  draw_text(unit, x + 14 + vw + 6, y + 43, MUTED, font_md_);

  // Bottom row: either inline sub text or range meter
  if (sub && sub[0]) {
    draw_text(sub, x + 14, y + h - 24, MUTED, font_sm_);
  } else {
    int bx = x + 14;
    int bw = w - 28;
    int by = y + h - 18;
    float norm = (hi - lo > 0.001f) ? std::clamp((value - lo) / (hi - lo), 0.0f, 1.0f) : 0.0f;
    fill_rect(renderer_, bx, by, bw, 4, { 26, 33, 46, 255 });
    fill_rect(renderer_, bx, by, static_cast<int>(bw * norm), 4, sc);
  }
}

// ─── Real-Time Oscilloscope Plot ──────────────────────────────────────────────
void DashboardUI::draw_graph(int x, int y, int w, int h,
                             const char* label, const char* unit,
                             const std::deque<float>& history,
                             SDL_Color col, float lo, float hi)
{
  draw_panel(renderer_, x, y, w, h, PLOT_BG);

  constexpr int top_pad = 30;
  constexpr int bot_pad = 14;
  constexpr int left_pad = 14;
  constexpr int right_pad = 48;

  int px = x + left_pad;
  int py = y + top_pad;
  int pw = w - left_pad - right_pad;
  int ph = h - top_pad - bot_pad;

  // Header strip inside plot
  fill_circle(renderer_, x + 16, y + 15, 3, col);
  int lx = x + 26;
  lx += draw_text(label, lx, y + 9, INK, font_bold_);
  draw_text(unit, lx + 6, y + 10, MUTED, font_sm_);

  // Gridlines + Y-axis labels on the right
  float range = (hi - lo < 0.001f) ? 1.0f : (hi - lo);
  for (int i = 0; i <= 2; ++i) {
    float frac = static_cast<float>(i) / 2.0f;
    int gy = py + static_cast<int>(ph * frac);
    SDL_SetRenderDrawColor(renderer_, 34, 43, 58, 170);
    SDL_RenderDrawLine(renderer_, px, gy, px + pw, gy);

    float tick = hi - range * frac;
    char tb[24];
    std::snprintf(tb, sizeof(tb), "%.0f", tick);
    draw_text(tb, px + pw + 8, gy - 6, DIM, font_sm_);
  }

  if (history.size() < 2) return;

  // Current value pill in top-right of header
  float last_val = history.back();
  char cur_buf[32];
  std::snprintf(cur_buf, sizeof(cur_buf), "NOW %.1f", last_val);
  int cw = measure_text(cur_buf, font_sm_);
  draw_text(cur_buf, px + pw - cw, y + 10, col, font_sm_);

  int n = static_cast<int>(history.size());
  auto pt_x = [&](int i) {
    return px + static_cast<int>((static_cast<float>(i) / (n - 1)) * pw);
  };
  auto pt_y = [&](float v) {
    float norm = std::clamp((v - lo) / range, 0.0f, 1.0f);
    return py + ph - static_cast<int>(norm * ph);
  };

  // Soft translucent area fill (one column per pixel — clean & fast)
  int base_y = py + ph;
  for (int i = 1; i < n; ++i) {
    int x0 = pt_x(i - 1), y0 = pt_y(history[i - 1]);
    int x1 = pt_x(i),     y1 = pt_y(history[i]);
    int dx = std::max(1, x1 - x0);
    for (int sx = x0; sx <= x1; ++sx) {
      float t = static_cast<float>(sx - x0) / dx;
      int sy = y0 + static_cast<int>((y1 - y0) * t);
      SDL_SetRenderDrawColor(renderer_, col.r, col.g, col.b, 20);
      SDL_RenderDrawLine(renderer_, sx, sy, sx, base_y);
    }
  }

  // Crisp 2px trace line
  for (int i = 1; i < n; ++i) {
    draw_thick_line(renderer_, pt_x(i - 1), pt_y(history[i - 1]),
                    pt_x(i), pt_y(history[i]), col);
  }

  // Live endpoint marker
  int ex = pt_x(n - 1);
  int ey = pt_y(last_val);
  fill_circle(renderer_, ex, ey, 6, { col.r, col.g, col.b, 55 });
  fill_circle(renderer_, ex, ey, 3, col);
}

// ─── IMU Tilt Panel ───────────────────────────────────────────────────────────
void DashboardUI::draw_imu_bubble(int cx, int cy, int radius, float ix, float iy)
{
  // Subtle dial background
  fill_circle(renderer_, cx, cy, radius, PLOT_BG);

  // Concentric rings
  stroke_circle(renderer_, cx, cy, radius, BORDER);
  stroke_circle(renderer_, cx, cy, (radius * 2) / 3, BORDER_SOFT);
  stroke_circle(renderer_, cx, cy, radius / 3, BORDER_SOFT);

  // Crosshair axes
  SDL_SetRenderDrawColor(renderer_, BORDER.r, BORDER.g, BORDER.b, 190);
  SDL_RenderDrawLine(renderer_, cx - radius, cy, cx + radius, cy);
  SDL_RenderDrawLine(renderer_, cx, cy - radius, cx, cy + radius);

  // Clamped vector inside dial
  float mag = std::sqrt(ix * ix + iy * iy);
  float cx_n = (mag > 1.0f) ? ix / mag : ix;
  float cy_n = (mag > 1.0f) ? iy / mag : iy;
  int max_r = radius - 10;
  int dot_x = cx + static_cast<int>(cx_n * max_r);
  int dot_y = cy - static_cast<int>(cy_n * max_r);

  // Vector line from center
  SDL_SetRenderDrawColor(renderer_, ACCENT_BLUE.r, ACCENT_BLUE.g, ACCENT_BLUE.b, 140);
  SDL_RenderDrawLine(renderer_, cx, cy, dot_x, dot_y);

  // Center reticle + smooth marker dot
  fill_circle(renderer_, cx, cy, 2, DIM);
  fill_circle(renderer_, dot_x, dot_y, 9, { ACCENT_BLUE.r, ACCENT_BLUE.g, ACCENT_BLUE.b, 48 });
  fill_circle(renderer_, dot_x, dot_y, 4, ACCENT_SILVER);
}

void DashboardUI::draw_imu_panel(int x, int y, int w, int h, const IMUdata& imu)
{
  draw_panel(renderer_, x, y, w, h, PANEL_BG);

  draw_text("IMU ATTITUDE", x + 14, y + 11, MUTED, font_sm_);
  const char* g_lbl = "ACCEL (g)";
  draw_text(g_lbl, x + w - measure_text(g_lbl, font_sm_) - 14, y + 11, DIM, font_sm_);

  int top_area = y + 32;
  int bot_area = y + h - 48;
  int dial_h = bot_area - top_area;
  int radius = std::max(36, std::min(w - 60, dial_h - 14) / 2);
  draw_imu_bubble(x + w / 2, top_area + dial_h / 2, radius, imu.x, imu.y);

  // 3-column axis readout strip
  int ry = y + h - 42;
  SDL_SetRenderDrawColor(renderer_, BORDER_SOFT.r, BORDER_SOFT.g, BORDER_SOFT.b, 255);
  SDL_RenderDrawLine(renderer_, x + 1, ry, x + w - 2, ry);

  int col_w = w / 3;
  const char* labels[3] = { "X", "Y", "Z" };
  float vals[3] = { imu.x, imu.y, imu.z };
  for (int i = 0; i < 3; ++i) {
    int cx = x + i * col_w;
    if (i > 0) SDL_RenderDrawLine(renderer_, cx, ry, cx, y + h - 1);
    char b[24];
    std::snprintf(b, sizeof(b), "%+.2f", vals[i]);
    draw_text(labels[i], cx + 14, ry + 8, DIM, font_sm_);
    draw_text(b, cx + 14, ry + 21, BODY, font_bold_);
  }
}

// ─── UART Packet Inspector ────────────────────────────────────────────────────
void DashboardUI::draw_packet_panel(int x, int y, int w, int h,
                                    const SensorData& data, const std::string& raw_pkt)
{
  draw_panel(renderer_, x, y, w, h, PANEL_BG);

  draw_text("UART FRAME", x + 14, y + 11, MUTED, font_sm_);
  const char* tag = "115200 8N1";
  draw_text(tag, x + w - measure_text(tag, font_sm_) - 14, y + 11, DIM, font_sm_);

  SDL_SetRenderDrawColor(renderer_, BORDER_SOFT.r, BORDER_SOFT.g, BORDER_SOFT.b, 255);
  SDL_RenderDrawLine(renderer_, x + 1, y + 32, x + w - 2, y + 32);

  struct Row { const char* k; char v[40]; SDL_Color c; };
  Row rows[4] = {
    { "TEMP", "", ACCENT_BLUE },
    { "HUM",  "", OK_COL },
    { "DIST", "", ACCENT_SILVER },
    { "IMU",  "", BODY }
  };
  std::snprintf(rows[0].v, sizeof(rows[0].v), "%.1f C", data.temperature);
  std::snprintf(rows[1].v, sizeof(rows[1].v), "%.1f %%", data.humidity);
  std::snprintf(rows[2].v, sizeof(rows[2].v), "%.0f cm", data.distance);
  std::snprintf(rows[3].v, sizeof(rows[3].v), "%+.2f, %+.2f, %+.2f", data.imu.x, data.imu.y, data.imu.z);

  int ry = y + 44;
  for (int i = 0; i < 4; ++i) {
    draw_text(rows[i].k, x + 14, ry, DIM, font_sm_);
    int vw = measure_text(rows[i].v, font_md_);
    draw_text(rows[i].v, x + w - vw - 14, ry - 1, rows[i].c, font_md_);
    ry += 25;
  }

  // Raw frame footer
  if (!raw_pkt.empty() && ry + 14 < y + h) {
    std::string clipped = raw_pkt;
    int max_w = w - 36;
    while (clipped.size() > 4 && measure_text(clipped.c_str(), font_sm_) > max_w) {
      clipped.pop_back();
    }
    if (clipped.size() < raw_pkt.size() && clipped.size() > 1) {
      clipped.pop_back();
      clipped += "…";
    }
    fill_rect(renderer_, x + 12, y + h - 30, w - 24, 20, PLOT_BG);
    draw_rect(renderer_, x + 12, y + h - 30, w - 24, 20, BORDER_SOFT);
    draw_text(clipped.c_str(), x + 18, y + h - 26, MUTED, font_sm_);
  }
}

// ─── Serial Console ───────────────────────────────────────────────────────────
void DashboardUI::draw_console(int x, int y, int w, int h, const Logger& log)
{
  draw_panel(renderer_, x, y, w, h, PLOT_BG);

  fill_rect(renderer_, x + 1, y + 1, w - 2, 26, HEADER_BG);
  SDL_SetRenderDrawColor(renderer_, BORDER_SOFT.r, BORDER_SOFT.g, BORDER_SOFT.b, 255);
  SDL_RenderDrawLine(renderer_, x + 1, y + 27, x + w - 2, y + 27);
  draw_text("SERIAL CONSOLE", x + 14, y + 7, MUTED, font_sm_);

  const auto& entries = log.entries();
  char cnt_buf[32];
  std::snprintf(cnt_buf, sizeof(cnt_buf), "%zu EVENTS", entries.size());
  draw_text(cnt_buf, x + w - measure_text(cnt_buf, font_sm_) - 14, y + 7, DIM, font_sm_);

  int line_y = y + h - 22;
  for (auto it = entries.rbegin(); it != entries.rend() && line_y >= y + 32; ++it) {
    const char* tag = "PKT ";
    SDL_Color tag_col = ACCENT_SLATE;
    SDL_Color msg_col = BODY;
    if (it->level == LogLevel::WARN) { tag = "WARN"; tag_col = WARN_COL; msg_col = { 253, 230, 138, 255 }; }
    else if (it->level == LogLevel::ERR) { tag = "ERR "; tag_col = CRIT_COL; msg_col = { 254, 202, 202, 255 }; }
    else if (it->level == LogLevel::OK)  { tag = "OK  "; tag_col = OK_COL;   msg_col = INK; }

    int lx = x + 14;
    lx += draw_text(it->timestamp.c_str(), lx, line_y, DIM, font_md_);
    lx += 10;
    lx += draw_text(tag, lx, line_y, tag_col, font_bold_);
    lx += 10;
    draw_text(it->message.c_str(), lx, line_y, msg_col, font_md_);
    line_y -= 19;
  }
}

// ─── Render ───────────────────────────────────────────────────────────────────
void DashboardUI::render(const SensorData& data, const Logger& log,
                         const std::string& last_packet, float fps)
{
  draw_background();
  draw_header(fps);

  const int content_y = HEADER_H + PAD;
  const int console_y = win_h_ - CONSOLE_H - PAD;
  const int content_h = console_y - content_y - GAP;

  // Left column — 4 balanced sensor cards
  const int card_h = (content_h - GAP * 3) / 4;
  int cy = content_y;

  draw_sensor_card(PAD, cy, LEFT_W, card_h,
                   "TEMPERATURE", data.temperature, "°C", data.temp_status, -10.0f, 80.0f);
  cy += card_h + GAP;

  draw_sensor_card(PAD, cy, LEFT_W, card_h,
                   "HUMIDITY", data.humidity, "%", data.hum_status, 0.0f, 100.0f);
  cy += card_h + GAP;

  draw_sensor_card(PAD, cy, LEFT_W, card_h,
                   "DISTANCE", data.distance, "cm", data.dist_status, 0.0f, 400.0f);
  cy += card_h + GAP;

  char imu_sub[48];
  std::snprintf(imu_sub, sizeof(imu_sub), "X %+.2f   Y %+.2f", data.imu.x, data.imu.y);
  draw_sensor_card(PAD, cy, LEFT_W, content_y + content_h - cy,
                   "IMU Z-AXIS", data.imu.z, "g", SensorStatus::OK, -2.0f, 2.0f, imu_sub);

  // Center column — 3 real-time plots
  const int graph_x = PAD + LEFT_W + GAP;
  const int right_x = win_w_ - PAD - RIGHT_W;
  const int graph_w = right_x - graph_x - GAP;
  const int g_h = (content_h - GAP * 2) / 3;
  int gy = content_y;

  draw_graph(graph_x, gy, graph_w, g_h,
             "TEMPERATURE", "°C", data.temp_history, ACCENT_BLUE, -10.0f, 80.0f);
  gy += g_h + GAP;

  draw_graph(graph_x, gy, graph_w, g_h,
             "HUMIDITY", "%", data.hum_history, OK_COL, 0.0f, 100.0f);
  gy += g_h + GAP;

  draw_graph(graph_x, gy, graph_w, content_y + content_h - gy,
             "DISTANCE", "cm", data.dist_history, ACCENT_SILVER, 0.0f, 400.0f);

  // Right column — IMU attitude dial + UART frame inspector
  const int imu_h = static_cast<int>(content_h * 0.56f);
  draw_imu_panel(right_x, content_y, RIGHT_W, imu_h, data.imu);
  draw_packet_panel(right_x, content_y + imu_h + GAP,
                    RIGHT_W, content_h - imu_h - GAP, data, last_packet);

  // Bottom — Serial console
  draw_console(PAD, console_y, win_w_ - PAD * 2, CONSOLE_H, log);

  SDL_RenderPresent(renderer_);
}
