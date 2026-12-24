#include "nt_spiral.h"
#include <math.h>
#include <string.h>

static float roll(NtSpiral *s, float range) /* GML random(range) */
{
    uint32_t x = s->rng ? s->rng : 0x9E3779B9u;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    s->rng = x;
    return (float)(x >> 8) * (1.0f / 16777216.0f) * range;
}

static void spawn_debris(NtSpiral *s, float x, float y)
{
    size_t i;
    for (i = 0u; i < NT_SPIRAL_DEBRIS_CAPACITY; ++i) {
        NtSpiralDebris *d = &s->debris[i];
        if (d->active) continue;
        memset(d, 0, sizeof(*d));
        d->start_x = d->x = x;
        d->start_y = d->y = y;
        d->dist = roll(s, 135.0f) + 10.0f;
        d->angle = roll(s, 360.0f);
        d->turn = roll(s, 8.0f) - 4.0f;
        d->spin = roll(s, 16.0f) - 8.0f;
        d->frame = roll(s, 4.0f);
        d->dust = roll(s, 2.0f) < 1.0f;
        d->active = true;
        return;
    }
}

/* SpiralDebris/Step_0.gml; the view is the 400x240 top screen around the centre. */
static void step_debris(NtSpiral *s)
{
    size_t i;
    for (i = 0u; i < NT_SPIRAL_DEBRIS_CAPACITY; ++i) {
        NtSpiralDebris *d = &s->debris[i];
        if (!d->active) continue;
        d->x = d->start_x + cosf(d->angle * 0.01745329252f) * d->dist * d->scale;
        d->y = d->start_y - sinf(d->angle * 0.01745329252f) * d->dist * d->scale;
        d->angle += d->turn;
        d->dist += d->grow;
        d->grow += 0.0005f;
        d->scale += d->grow / 1.5f;
        d->grow = (d->grow + 1.0f) * (1.0f + 0.001f * d->scale) - 1.0f;
        if (s->closing) d->grow *= 1.5f;
        else if (s->proto) d->grow *= d->scale * 0.1f + 1.0f;
        d->grow *= d->scale * 0.05f + 1.0f;
        if (d->scale > 1.3f && d->scale - d->grow / 1.5f <= 1.3f) s->debris_flyby = true;
        d->rotation += d->spin;
        if (d->x < -216.0f || d->x > 216.0f || d->y < -136.0f || d->y > 136.0f || d->scale > 8.0f)
            d->active = false;
    }
}

void nt_spiral_step(NtSpiral *s)
{
    size_t i;
    if (!s) return;
    s->lightning_started = false;
    s->debris_flyby = false;
    s->angle += (s->proto ? 10.0f : 8.0f) + sinf(s->angle / 300.0f) * (s->proto ? 2.0f : 1.0f);
    ++s->time;
    if (!s->closing) {
        NtSpiralLayer *l = &s->layers[s->next];
        memset(l, 0, sizeof(*l));
        if (!s->centred) { /* GML sin() takes radians */
            l->x = sinf(s->angle / 921.0f) * sinf(s->angle / 500.0f) * 80.0f;
            l->y = cosf(s->angle / 583.0f) * sinf(s->angle / 500.0f) * 50.0f;
        }
        l->angle = s->angle;
        l->active = true;
        l->lanim = -roll(s, 300.0f);
        l->langle = roll(s, 360.0f);
        /* GML: random(16) < 1 && random(3) < 1. Denser here: it was not visible on the console. */
        if (roll(s, 5.0f) < 1.0f) spawn_debris(s, l->x, l->y);
        s->next = (s->next + 1u) % NT_SPIRAL_CAPACITY;
    }
    for (i = 0u; i < NT_SPIRAL_CAPACITY; ++i) {
        NtSpiralLayer *l = &s->layers[i];
        if (!l->active) continue;
        l->grow += s->proto ? 0.0005f : 0.0002f;
        l->scale += l->grow;
        l->grow = (l->grow + 1.0f) * (1.0f + 0.0005f * l->scale) - 1.0f;
        if (s->closing) l->grow *= 1.5f; /* Spiral/Step_0.gml: !instance_exists(SpiralCont) */
        if (l->scale > (s->closing ? 3.0f : 2.5f) && (l->lanim < 0.0f || l->lanim > 6.0f))
            l->active = false;
        l->lanim += 0.2f + roll(s, 0.3f);
        if (!l->sounded && l->lanim > 0.0f && l->lanim < 6.0f) {
            l->sounded = true;
            s->lightning_started = true;
        }
    }
    step_debris(s);
}

void nt_spiral_init(NtSpiral *s, int area)
{
    int i;
    if (!s) return;
    memset(s, 0, sizeof(*s));
    s->proto = area == 100;
    s->centred = area == 106 || area == 107;
    for (i = 0; i < 150; ++i) nt_spiral_step(s);
    s->lightning_started = false;
    s->debris_flyby = false;
}

void nt_spiral_close(NtSpiral *s)
{
    size_t i;
    if (!s) return;
    s->closing = true;
    for (i = 0u; i < NT_SPIRAL_CAPACITY; ++i)
        if (s->layers[i].active && s->layers[i].scale < 0.01f) s->layers[i].round_hole = true;
}

bool nt_spiral_alive(const NtSpiral *s)
{
    size_t i;
    for (i = 0u; s && i < NT_SPIRAL_CAPACITY; ++i)
        if (s->layers[i].active) return true;
    return false;
}

float nt_spiral_shade(const NtSpiralLayer *layer)
{
    float shade;
    if (!layer) return 0.0f;
    shade = 0.8f - layer->scale;
    return shade < 0.0f ? 0.0f : (shade > 1.0f ? 1.0f : shade);
}
