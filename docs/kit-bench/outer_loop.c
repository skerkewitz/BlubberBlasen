/* Kit finding 20 (docs/kit-findings.md): with dampf 0.10.2, the field layout of a struct that
 * an inlined callee writes decides whether the caller's loop keeps its loop variables in X and Y.
 * Cut down from predict_dangers in the game's src/game/cpu.c.
 *
 *   dampf build --entry main -o split.sfc outer_loop.c              Danger { x[N], y[N] }
 *   dampf build --entry main -D ONE_ARRAY -o one.sfc outer_loop.c   Danger { xy[2 * N] }, y at [N + k]
 *
 * Both programs compute the same. Compare the enemy loop in predict, in split.s and one.s.
 * Without the call add_coming_shot(e) both layouts compile that loop alike. */
#include <stdint.h>

typedef int16_t fx8_8;
#define FX(i, f)    ((fx8_8)((i) * 256 + (f)))
#define PX(v)       ((uint8_t)((uint16_t)(v) >> 8))
#define N           5
#define SLOTS       8
#define MAX_D       32
#define NOT_YET     (-1000)
#define RECOVER     8

typedef struct {   /* 21 bytes, x at 17 and y at 19, as in the game */
    uint8_t  active, type, facing_left, moving_down, throw_timer, throw_pose;
    fx8_8    vy;
    uint8_t  angry, entering, spawn_delay, jump_left, gap_jump, walk_over_edge, tx, ty, stun;
    uint16_t x, y;
} Enemy;

#ifdef ONE_ARRAY
typedef struct { int16_t xy[2 * N]; uint8_t reach; } Danger;
#define DX(d, k) ((d)->xy[k])
#define DY(d, k) ((d)->xy[N + (k)])
#else
typedef struct { int16_t x[N], y[N]; uint8_t reach; } Danger;
#define DX(d, k) ((d)->x[k])
#define DY(d, k) ((d)->y[k])
#endif

Enemy    g_enemies[SLOTS];
uint8_t  g_freeze;
uint16_t prev_ex[SLOTS], prev_ey[SLOTS];
Danger   dangers[MAX_D];
uint8_t  danger_count;
static const uint8_t sample_t[N] = { 4, 8, 14, 20, 26 };

static int16_t signed_by(int8_t d, int16_t v)
{
    return (int16_t)(d < 0 ? -v : d > 0 ? v : 0);
}

uint8_t shot_in(const Enemy *e)
{
    if (!e->active || (e->type != 3 && (e->type & 0xFE) != 6) || e->throw_pose <= RECOVER) {
        return 0;
    }
    return (uint8_t)(e->throw_pose - RECOVER);
}

static void add_danger(uint16_t x, uint16_t y, fx8_8 vx, fx8_8 vy, uint8_t reach)
{
    if (danger_count >= MAX_D) {
        return;
    }
    if (vx > FX(3, 0) || vx < -FX(3, 0) || vy > FX(3, 0) || vy < -FX(3, 0)) {
        vx = 0;
        vy = 0;
    }
    Danger *d = &dangers[danger_count++];
    d->reach = reach;
    int16_t px = (int16_t)PX(x);
    int16_t py = (int16_t)PX(y);
#define AHEAD(v, t) ((int16_t)((v) * (t)) >> 8)
    DX(d, 0) = (int16_t)(px + AHEAD(vx, 4));
    DX(d, 1) = (int16_t)(px + AHEAD(vx, 8));
    DX(d, 2) = (int16_t)(px + AHEAD(vx, 14));
    DX(d, 3) = (int16_t)(px + AHEAD(vx, 20));
    DX(d, 4) = (int16_t)(px + AHEAD(vx, 26));
    DY(d, 0) = (int16_t)(py + AHEAD(vy, 4));
    DY(d, 1) = (int16_t)(py + AHEAD(vy, 8));
    DY(d, 2) = (int16_t)(py + AHEAD(vy, 14));
    DY(d, 3) = (int16_t)(py + AHEAD(vy, 20));
    DY(d, 4) = (int16_t)(py + AHEAD(vy, 26));
#undef AHEAD
}

static void add_coming_shot(const Enemy *e)
{
    uint8_t in = shot_in(e);
    int8_t dir = (int8_t)(e->facing_left ? -1 : 1);
    int16_t x0 = (int16_t)PX(e->x), y0 = (int16_t)PX(e->y);

    if (!in || danger_count >= MAX_D) {
        return;
    }
    if (e->type == 6) {
        x0 = (int16_t)(x0 + signed_by(dir, 6));
    } else if (e->type != 3) {
        y0 = (int16_t)(y0 + 8);
    }
    Danger *d = &dangers[danger_count++];
    d->reach = 0;
    for (uint8_t k = 0; k < N; k++) {
        int16_t t = (int16_t)sample_t[k] - in;
        if (t < 0) {
            DX(d, k) = NOT_YET;
            DY(d, k) = NOT_YET;
            continue;
        }
        switch (e->type) {
        case 3:
            DX(d, k) = (int16_t)(x0 + (signed_by(dir, (int16_t)(t * FX(2, 0))) >> 8));
            DY(d, k) = y0;
            break;
        case 6:
            DX(d, k) = (int16_t)(x0 + (signed_by(dir, (int16_t)(t * FX(2, 128))) >> 8));
            DY(d, k) = y0;
            break;
        default:
            DX(d, k) = x0;
            DY(d, k) = (int16_t)(y0 + ((int16_t)(t * FX(2, 128)) >> 8));
            break;
        }
    }
}

void predict(void)
{
    danger_count = 0;
    for (uint8_t i = 0; i < SLOTS; i++) {
        const Enemy *e = &g_enemies[i];
        if (e->active && !e->entering && !g_freeze) {
            add_danger(e->x, e->y, (fx8_8)(e->x - prev_ex[i]), (fx8_8)(e->y - prev_ey[i]), 0);
            add_coming_shot(e);
        }
        prev_ex[i] = e->x;
        prev_ey[i] = e->y;
    }
}

int main(void)
{
    for (;;) {
        predict();
    }
}
