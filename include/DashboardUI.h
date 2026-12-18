#pragma once

#include "SensorData.h"
#include "Logger.h"
#include <SDL2/SDL.h>
#include <SDL2/SDL_ttf.h>
#include <deque>
#include <string>

class DashboardUI
{
public:
  DashboardUI(int w, int h);
  ~DashboardUI();

  bool poll_events();
  void render(const SensorData& data, const Logger& log,
              const std::string& last_packet = "", float fps = 0.0f);

private:
  void draw_background();
  void draw_header(float fps);
  void draw_sensor_card(int x, int y, int w, int h,
                        const char* label, float value,
                        const char* unit, SensorStatus status,
                        float lo, float hi, const char* sub = nullptr);
  void draw_graph(int x, int y, int w, int h,
                  const char* label, const char* unit,
                  const std::deque<float>& history,
                  SDL_Color color, float lo, float hi);
  void draw_imu_panel(int x, int y, int w, int h, const IMUdata& imu);
  void draw_imu_bubble(int cx, int cy, int radius, float ix, float iy);
  void draw_packet_panel(int x, int y, int w, int h,
                         const SensorData& data, const std::string& raw_pkt);
  void draw_console(int x, int y, int w, int h, const Logger& log);

  int draw_text(const char* txt, int x, int y, SDL_Color col, TTF_Font* font);
  int measure_text(const char* txt, TTF_Font* font) const;

  SDL_Window*   window_    = nullptr;
  SDL_Renderer* renderer_  = nullptr;
  TTF_Font*     font_sm_   = nullptr;
  TTF_Font*     font_md_   = nullptr;
  TTF_Font*     font_lg_   = nullptr;
  TTF_Font*     font_xl_   = nullptr;
  TTF_Font*     font_bold_ = nullptr;

  int  win_w_ = 1280;
  int  win_h_ = 720;
  bool running_ = true;
};
