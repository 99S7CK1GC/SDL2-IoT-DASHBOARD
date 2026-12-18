#include "SensorData.h"
#include "SensorSimulator.h"
#include "Parser.h"
#include "DashboardUI.h"
#include "Logger.h"
#include <SDL2/SDL.h>
#include <SDL2/SDL_ttf.h>

int main()
{
  if (SDL_Init(SDL_INIT_VIDEO) != 0)
    return 1;
  if (TTF_Init() == -1) {
    SDL_Quit();
    return 1;
  }

  {
    SensorData      data{};
    SensorSimulator sim;
    Parser          parser;
    Logger          logger;
    DashboardUI     ui(1280, 720);

    data.temperature = 24.0f;
    data.humidity    = 58.0f;
    data.distance    = 120.0f;
    data.imu         = { 0.0f, 0.0f, -1.0f };

    // Seed initial history so plots render smoothly on startup
    std::string last_pkt;
    for (int i = 0; i < 6; ++i) {
      sim.update(data);
      last_pkt = parser.encode(data);
      logger.log_packet(last_pkt);
    }

    const int    TARGET_FPS = 60;
    const Uint32 SENSOR_MS  = 350;
    const Uint32 FRAME_MS   = 1000 / TARGET_FPS;

    Uint32 last_sensor_time = SDL_GetTicks();
    Uint32 fps_window_start = SDL_GetTicks();
    int    fps_frames       = 0;
    float  measured_fps     = 0.0f;

    while (ui.poll_events()) {
      Uint32 frame_start = SDL_GetTicks();

      if (frame_start - last_sensor_time >= SENSOR_MS) {
        sim.update(data);

        last_pkt = parser.encode(data);
        while (!last_pkt.empty() && (last_pkt.back() == '\n' || last_pkt.back() == '\r'))
          last_pkt.pop_back();
        logger.log_packet(last_pkt);

        if (data.temp_status == SensorStatus::WARN)
          logger.log(LogLevel::WARN, "Temperature out of range");

        if (data.dist_status == SensorStatus::WARN)
          logger.log(LogLevel::WARN, "Distance spike detected");

        last_sensor_time = frame_start;
      }

      ui.render(data, logger, last_pkt, measured_fps);

      ++fps_frames;
      Uint32 now = SDL_GetTicks();
      if (now - fps_window_start >= 500) {
        measured_fps = (fps_frames * 1000.0f) / static_cast<float>(now - fps_window_start);
        fps_frames = 0;
        fps_window_start = now;
      }

      Uint32 elapsed = SDL_GetTicks() - frame_start;
      if (elapsed < FRAME_MS)
        SDL_Delay(FRAME_MS - elapsed);
    }
  }

  TTF_Quit();
  SDL_Quit();
  return 0;
}
