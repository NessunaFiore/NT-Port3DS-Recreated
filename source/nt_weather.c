#include "nt_weather.h"
#include <math.h>
#include <string.h>

static float roll(NtWeather *w, float range) /* GML random(range) */
{
    uint32_t x = w->rng ? w->rng : 0x9E3779B9u;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    w->rng = x;
    return (float)(x >> 8) * (1.0f / 16777216.0f) * range;
}

static NtWeatherParticle *spawn(NtWeather *w, NtWeatherKind kind, float x, float y)
{
    unsigned i;
    for (i = 0u; i < NT_WEATHER_CAPACITY; ++i) {
        NtWeatherParticle *p = &w->particles[i];
        if (p->active) continue;
        memset(p, 0, sizeof(*p));
        p->kind = (uint8_t)kind;
        p->active = 1u;
        p->alpha = 1.0f;
        p->x = x;
        p->y = y;
        return p;
    }
    return NULL;
}

/* instance_nearest(random point of the view, Floor): a few tries are enough. */
static bool random_floor(NtWeather *w, float vx, float vy, float vw, float vh,
    NtWeatherFloorFn is_floor, void *context, bool inner, float *x, float *y)
{
    int tries;
    for (tries = 0; tries < 8; ++tries) {
        const float cx = floorf((vx + roll(w, vw)) / 32.0f) * 32.0f;
        const float cy = floorf((vy + roll(w, vh)) / 32.0f) * 32.0f;
        if (!is_floor || !is_floor(context, cx + 16.0f, cy + 16.0f)) continue;
        if (inner && (!is_floor(context, cx - 16.0f, cy + 16.0f) || !is_floor(context, cx + 48.0f, cy + 16.0f) ||
            !is_floor(context, cx + 16.0f, cy - 16.0f) || !is_floor(context, cx + 16.0f, cy + 48.0f))) continue;
        *x = cx;
        *y = cy;
        return true;
    }
    return false;
}

void nt_weather_init(NtWeather *w, int area, uint32_t seed)
{
    if (!w) return;
    memset(w, 0, sizeof(*w));
    w->area = area;
    w->rng = seed;
    w->alarm = 1u;
}

static void spawn_for_area(NtWeather *w, float vx, float vy, float vw, float vh,
    NtWeatherFloorFn is_floor, void *context)
{
    float x, y;
    int i;
    w->alarm = (uint16_t)(5.0f + roll(w, 60.0f));
    switch (w->area) {
    case 0:
    case 1:
        if (random_floor(w, vx, vy, vw, vh, is_floor, context, true, &x, &y))
            (void)spawn(w, w->area == 0 ? NT_WEATHER_WIND_NIGHT : NT_WEATHER_WIND,
                x + roll(w, 32.0f), y + roll(w, 32.0f));
        break;
    case 2:
    case 102:
        w->alarm = (uint16_t)(1.0f + roll(w, 120.0f));
        if (random_floor(w, vx, vy, vw, vh, is_floor, context, false, &x, &y) &&
            spawn(w, w->area == 2 ? NT_WEATHER_DRIP : NT_WEATHER_CHEESE,
                x + 8.0f + roll(w, 24.0f), y + 8.0f + roll(w, 24.0f)))
            w->drip_sound = true;
        break;
    case 3:
        w->alarm = 1u;
        for (i = 0; i < 3; ++i) {
            NtWeatherParticle *p = spawn(w, NT_WEATHER_RAIN,
                vx + roll(w, vw * 2.0f) - vw / 2.0f, vy + roll(w, vh * 2.0f) - vh / 2.0f);
            if (p) p->dx = p->dy = 240.0f;
        }
        break;
    case 4:
    case 103:
    case 104:
        if (random_floor(w, vx, vy, vw, vh, is_floor, context, false, &x, &y))
            (void)spawn(w, NT_WEATHER_SPARKLE, x + 8.0f + roll(w, 24.0f), y + 8.0f + roll(w, 24.0f));
        break;
    case 5: {
        NtWeatherParticle *p = spawn(w, NT_WEATHER_SNOW,
            vx + roll(w, vw * 2.0f) - vw / 2.0f, vy + roll(w, vh * 2.0f) - vh / 2.0f);
        w->alarm = 5u;
        if (p) {
            p->dy = 320.0f;
            p->wave = roll(w, 6.28318530718f);
            p->frame = floorf(roll(w, 3.0f));
        }
        break;
    }
    default:
        break;
    }
}

void nt_weather_step(NtWeather *w, float vx, float vy, float vw, float vh,
    NtWeatherFloorFn is_floor, void *context)
{
    unsigned i;
    if (!w) return;
    w->drip_sound = false;
    if (!w->alarm || !--w->alarm) spawn_for_area(w, vx, vy, vw, vh, is_floor, context);
    for (i = 0u; i < NT_WEATHER_CAPACITY; ++i) {
        NtWeatherParticle *p = &w->particles[i];
        if (!p->active) continue;
        switch (p->kind) {
        case NT_WEATHER_SNOW: /* SnowFlake/Step_0 */
            if (p->dy > 0.0f) {
                p->dx -= sinf(p->wave / 5.0f);
                p->dy -= 1.0f - sinf(p->wave / 3.0f) / 2.0f;
                p->wave += 0.2f;
            } else {
                p->alpha -= 0.05f;
                if (p->alpha <= 0.0f) p->active = 0u;
            }
            break;
        case NT_WEATHER_RAIN: /* RainDrop/Step_0 */
            p->dx -= 12.0f;
            p->dy -= 12.0f;
            if (p->dx <= 0.0f) {
                if (is_floor && !is_floor(context, p->x, p->y)) p->y -= 8.0f;
                p->kind = NT_WEATHER_SPLASH;
                p->dx = p->dy = 0.0f;
            }
            break;
        default: { /* one-shot animations at image_speed 0.4 */
            const float frames = p->kind == NT_WEATHER_WIND || p->kind == NT_WEATHER_WIND_NIGHT ? 9.0f :
                (p->kind == NT_WEATHER_SPLASH ? 3.0f : 5.0f);
            p->frame += 0.4f;
            if (p->frame >= frames) p->active = 0u;
            break;
        }
        }
    }
}

bool nt_weather_is_sky(uint8_t kind)
{
    return kind == NT_WEATHER_SNOW || kind == NT_WEATHER_RAIN;
}
