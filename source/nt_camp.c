#include "nt_camp.h"
#include <math.h>
#include <string.h>

static float roll(NtCamp *c, float range) /* GML random(range) */
{
    uint32_t x = c->rng ? c->rng : 0x9E3779B9u;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    c->rng = x;
    return (float)(x >> 8) * (1.0f / 16777216.0f) * range;
}

static void set_floor(NtCamp *c, int cx, int cy)
{
    if (cx >= 1 && cy >= 1 && cx < NT_CAMP_SIZE - 1 && cy < NT_CAMP_SIZE - 1)
        c->floor[cy * NT_CAMP_SIZE + cx] = 1u;
}

bool nt_camp_is_floor(const NtCamp *c, float x, float y)
{
    const int cx = (int)floorf(x / 32.0f), cy = (int)floorf(y / 32.0f);
    return c && cx >= 0 && cy >= 0 && cx < NT_CAMP_SIZE && cy < NT_CAMP_SIZE &&
        c->floor[cy * NT_CAMP_SIZE + cx] != 0u;
}

bool nt_camp_is_clear(const NtCamp *c, float x, float y)
{
    return nt_camp_is_floor(c, x, y) &&
        nt_camp_is_floor(c, x - 14.0f, y - 14.0f) && nt_camp_is_floor(c, x + 14.0f, y - 14.0f) &&
        nt_camp_is_floor(c, x - 14.0f, y + 20.0f) && nt_camp_is_floor(c, x + 14.0f, y + 20.0f);
}

static bool is_free(const NtCamp *c, unsigned placed, float x, float y, float gap)
{
    unsigned i;
    for (i = 0u; i < placed; ++i)
        if (hypotf(c->x[i] - x, c->y[i] - y) < gap) return false;
    return true;
}

static bool can_stand(const NtCamp *c, unsigned index, float x, float y, float gap)
{
    return nt_camp_is_clear(c, x, y) && is_free(c, index, x, y, gap) &&
        hypotf(x - c->fire_x, y - c->fire_y) >= 40.0f;
}

static void place(NtCamp *c, unsigned index, float x, float y)
{
    c->x[index] = floorf(x + 0.5f);
    c->y[index] = floorf(y + 0.5f);
}

static bool can_stand(const NtCamp *c, unsigned index, float x, float y, float gap);

/* Chicken needs room for the TV above them; nobody else may sit on it. */
static bool tv_fits(const NtCamp *c, unsigned index, float x, float y)
{
    if (index == NT_CAMP_CHICKEN) return can_stand(c, index, x, y - 32.0f, 28.0f);
    return index < NT_CAMP_CHICKEN || hypotf(x - c->tv_x, y - c->tv_y) >= 32.0f;
}

static void scatter(NtCamp *c, unsigned index)
{
    int it;
    for (it = 0; it < 300; ++it) {
        const float distance = 48.0f + (float)(it % 100) + roll(c, 32.0f) + roll(c, 64.0f) * roll(c, 1.0f);
        const float angle = roll(c, 6.28318530718f);
        const float dx = cosf(angle), dy = sinf(angle);
        float walked;
        for (walked = 4.0f; walked < distance; walked += 4.0f) /* move_contact_solid */
            if (!nt_camp_is_floor(c, c->fire_x + dx * walked, c->fire_y + dy * walked)) break;
        if (walked < distance) continue;
        {
            const float px = floorf(c->fire_x + dx * distance + 0.5f);
            const float py = floorf(c->fire_y + dy * distance + 0.5f);
            if (!can_stand(c, index, px, py, 44.0f) || !tv_fits(c, index, px, py)) continue;
            place(c, index, px, py);
        }
        return;
    }
    for (it = 0; it < 4000; ++it) { /* crowded map: any clear spot */
        const float x = roll(c, NT_CAMP_SIZE * 32.0f), y = roll(c, NT_CAMP_SIZE * 32.0f);
        if (!can_stand(c, index, floorf(x + 0.5f), floorf(y + 0.5f), 34.0f) ||
            !tv_fits(c, index, floorf(x + 0.5f), floorf(y + 0.5f))) continue;
        place(c, index, x, y);
        return;
    }
}

void nt_camp_generate(NtCamp *c, uint32_t seed)
{
    const int mid = (int)(NT_CAMP_FIRE_X / 32.0f);
    unsigned i, tries;
    int x, y, w, fx, fy;
    if (!c) return;
    memset(c, 0, sizeof(*c));
    c->rng = seed;
    fx = mid - 2 + (int)roll(c, 5.0f);
    fy = mid - 1 + (int)roll(c, 3.0f);
    c->fire_x = (float)(fx * 32);
    c->fire_y = (float)(fy * 32);
    for (x = -3; x <= 2; ++x)
        for (y = -3; y <= 2; ++y) set_floor(c, fx + x, fy + y);
    for (w = 0; w < 8; ++w) { /* FloorMakers starting at the fire */
        int cx = fx, cy = fy, dir = w & 3, step;
        for (step = 0; step < 14; ++step) {
            static const int dx[4] = {1, 0, -1, 0}, dy[4] = {0, 1, 0, -1};
            const float turn = roll(c, 8.0f);
            if (turn < 1.0f) dir = (dir + 1) & 3;
            else if (turn < 2.0f) dir = (dir + 3) & 3;
            cx += dx[dir];
            cy += dy[dir];
            if (cx < 2 || cy < 2 || cx > NT_CAMP_SIZE - 3 || cy > NT_CAMP_SIZE - 3) break;
            set_floor(c, cx, cy);
            if (turn > 6.5f) { /* occasional 2x2 room, so there is space to stand */
                set_floor(c, cx + 1, cy);
                set_floor(c, cx, cy + 1);
                set_floor(c, cx + 1, cy + 1);
            }
        }
    }
    /* Fish, Crystal, Eyes and Melting always sit around the fire (scrCampfireMenuCreate). */
    {
        static const float fixed_x[4] = {0.0f, 0.0f, 40.0f, -40.0f};
        static const float fixed_y[4] = {-32.0f, 32.0f, 0.0f, 0.0f};
        for (i = 0u; i < 4u; ++i) place(c, i, c->fire_x + fixed_x[i], c->fire_y + fixed_y[i]);
    }
    for (i = 4u; i < NT_CAMP_CHARS; ++i) {
        scatter(c, i);
        if (i == NT_CAMP_CHICKEN) {
            c->tv_x = c->x[i] + floorf(roll(c, 5.0f)) - 2.0f;
            c->tv_y = c->y[i] - 32.0f;
        }
    }
    for (tries = 0u; tries < 400u && c->cactus_count < NT_CAMP_CACTI; ++tries) {
        const float px = floorf(roll(c, NT_CAMP_SIZE * 32.0f));
        const float py = floorf(roll(c, NT_CAMP_SIZE * 32.0f));
        unsigned j;
        if (!nt_camp_is_clear(c, px, py) || hypotf(px - c->fire_x, py - c->fire_y) < 90.0f ||
            !is_free(c, NT_CAMP_CHARS, px, py, 32.0f) ||
            hypotf(px - c->tv_x, py - c->tv_y) < 32.0f) continue;
        for (j = 0u; j < c->cactus_count; ++j)
            if (hypotf(c->cactus[j].x - px, c->cactus[j].y - py) < 32.0f) break;
        if (j < c->cactus_count) continue;
        c->cactus[c->cactus_count].x = px;
        c->cactus[c->cactus_count].y = py;
        c->cactus[c->cactus_count].variant = (uint8_t)(c->cactus_count % 3u);
        ++c->cactus_count;
    }
    /* scrPopulate: bones on both sides of one-cell corridors. */
    for (y = 1; y < NT_CAMP_SIZE - 1; ++y) {
        for (x = 1; x < NT_CAMP_SIZE - 1; ++x) {
            const uint8_t *f = &c->floor[y * NT_CAMP_SIZE + x];
            if (!*f || f[-1] || f[1] || c->bones_count + 2u > NT_CAMP_BONES) continue;
            c->bones[c->bones_count].x = (float)(x * 32);
            c->bones[c->bones_count].y = (float)(y * 32);
            ++c->bones_count;
            c->bones[c->bones_count].x = (float)(x * 32 + 32);
            c->bones[c->bones_count].y = (float)(y * 32);
            c->bones[c->bones_count].variant = 1u;
            ++c->bones_count;
        }
    }
    nt_camp_focus(c, 0u);
}

void nt_camp_focus(NtCamp *c, unsigned index)
{
    if (!c || index >= NT_CAMP_CHARS) return;
    c->cam_x = c->x[index];
    c->cam_y = c->y[index];
}

void nt_camp_step(NtCamp *c, unsigned index)
{
    if (!c || index >= NT_CAMP_CHARS) return;
    c->cam_x += (c->x[index] - c->cam_x) * 0.1f;
    c->cam_y += (c->y[index] - c->cam_y) * 0.1f;
}
