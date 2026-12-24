#ifndef NT_WEATHER_H
#define NT_WEATHER_H

/* Ambient particles of each area (objects/BackCont/Alarm_0.gml): desert wind glints,
   sewer drips, scrapyard rain, snow and cave sparkles. Portable, 30 Hz ticks. */
#include <stdbool.h>
#include <stdint.h>

#define NT_WEATHER_CAPACITY 96

typedef enum NtWeatherKind {
    NT_WEATHER_WIND, NT_WEATHER_WIND_NIGHT, NT_WEATHER_SNOW, NT_WEATHER_RAIN,
    NT_WEATHER_SPLASH, NT_WEATHER_DRIP, NT_WEATHER_CHEESE, NT_WEATHER_SPARKLE,
    NT_WEATHER_KIND_COUNT
} NtWeatherKind;

typedef struct NtWeatherParticle {
    float x, y;       /* world position */
    float dx, dy;     /* drawn at (x + dx, y - dy) */
    float wave, alpha, frame;
    uint8_t kind, active;
} NtWeatherParticle;

typedef struct NtWeather {
    NtWeatherParticle particles[NT_WEATHER_CAPACITY];
    uint32_t rng;
    uint16_t alarm;
    int area;
    bool drip_sound; /* a drop started falling in the last step */
} NtWeather;

typedef bool (*NtWeatherFloorFn)(void *context, float x, float y);

void nt_weather_init(NtWeather *weather, int area, uint32_t seed);
void nt_weather_step(NtWeather *weather, float view_x, float view_y, float view_w, float view_h,
    NtWeatherFloorFn is_floor, void *context);
/* Snow and rain fall over everything; the rest lies on the ground. */
bool nt_weather_is_sky(uint8_t kind);

#endif
