#include "play.h"

/* Falling Star: catch stars with a left/right basket, lose after three misses.
 * Visuals are steady: no screen flashing, no strobe, only dirty-rect refreshes. */

#define HUD_H      28
#define GROUND_Y   220
#define STRIP_Y    222
#define BASKET_W   48
#define BASKET_H   14
#define BASKET_Y   204
#define MAX_STARS  3

#define C_SKY      RGB(10, 16, 38)
#define C_HUD      RGB(16, 24, 52)
#define C_STRIP    RGB(14, 20, 44)
#define C_LINE     RGB(56, 74, 116)
#define C_WHITE    RGB(235, 240, 255)
#define C_DIM      RGB(126, 146, 186)
#define C_AMBER    RGB(255, 205, 90)
#define C_STAR_OUT RGB(236, 160, 48)
#define C_BASKET   RGB(216, 142, 52)
#define C_BASKET_H RGB(255, 212, 114)
#define C_PANEL    RGB(18, 28, 60)

typedef struct {
    int x, y, speed, active, fraction;
} Star;

static const int bg_stars[][2] = {
    {18,44},{54,62},{92,38},{134,70},{176,46},{218,64},{262,40},{298,72},
    {32,96},{76,118},{118,92},{160,126},{204,100},{248,122},{290,94},
    {22,152},{64,172},{108,148},{150,180},{196,156},{238,176},{284,150},
    {44,196},{128,200},{212,194},{276,198}
};

static Star stars[MAX_STARS];
static uint32_t rng_state = 0x5eed1234u;
static uint32_t last_ms, spawn_acc, badge_ms;
static int basket_fraction, basket_x, score, misses, game_over;
static int badge_x, badge_y;
static int dx0, dy0, dx1, dy1;

static int rnd(int n) {
    rng_state = rng_state * 1664525u + 1013904223u;
    return (int)(rng_state % (uint32_t)n);
}

static void touch(int x, int y, int w, int h) {
    if (x < 0) { w += x; x = 0; }
    if (y < HUD_H) { h += y - HUD_H; y = HUD_H; }
    if (x + w > WIDTH) w = WIDTH - x;
    if (y + h > HEIGHT) h = HEIGHT - y;
    if (w <= 0 || h <= 0) return;
    if (!dx1) { dx0 = x; dy0 = y; dx1 = x + w; dy1 = y + h; return; }
    if (x < dx0) dx0 = x;
    if (y < dy0) dy0 = y;
    if (x + w > dx1) dx1 = x + w;
    if (y + h > dy1) dy1 = y + h;
}

static void digits(char *out, int value) {
    out[0] = '0' + (value / 100) % 10;
    out[1] = '0' + (value / 10) % 10;
    out[2] = '0' + value % 10;
    out[3] = '\0';
}

static void draw_hud(void) {
    char buf[8];
    rect(0, 0, WIDTH, HUD_H, C_HUD);
    digits(buf, score);
    text(8, 6, "SCORE ", C_WHITE, C_HUD);
    text(80, 6, buf, C_AMBER, C_HUD);
    text(184, 6, "MISS ", C_WHITE, C_HUD);
    buf[0] = '0' + (misses < 3 ? misses : 3);
    buf[1] = '/';
    buf[2] = '3';
    buf[3] = '\0';
    text(244, 6, buf, C_WHITE, C_HUD);
    rect(0, HUD_H - 1, WIDTH, 1, C_LINE);
}

static void draw_strip(void) {
    rect(0, STRIP_Y, WIDTH, HEIGHT - STRIP_Y, C_STRIP);
    text(40, STRIP_Y + 1, "< > MOVE   A RESTART", C_DIM, C_STRIP);
}

static void draw_sky_region(int x, int y, int w, int h) {
    int i;
    rect(x, y, w, h, C_SKY);
    for (i = 0; i < (int)(sizeof(bg_stars) / sizeof(bg_stars[0])); i++) {
        int sx = bg_stars[i][0], sy = bg_stars[i][1];
        if (sx >= x && sx + 2 <= x + w && sy >= y && sy + 2 <= y + h)
            rect(sx, sy, 2, 2, C_LINE);
    }
    if (y < GROUND_Y + 2 && y + h > GROUND_Y)
        rect(x, GROUND_Y, w, 2, C_LINE);
    if (y + h > STRIP_Y && y < HEIGHT)
        draw_strip();
}

static void draw_basket(void) {
    rect(basket_x, BASKET_Y, BASKET_W, BASKET_H, C_BASKET);
    rect(basket_x + 3, BASKET_Y, BASKET_W - 6, 9, C_SKY);
    rect(basket_x, BASKET_Y, BASKET_W, 3, C_BASKET_H);
    rect(basket_x + 5, BASKET_Y + BASKET_H - 2, BASKET_W - 10, 2, C_BASKET_H);
}

static void draw_star(const Star *s) {
    int x = s->x, y = s->y;
    rect(x - 1, y - 6, 3, 12, C_STAR_OUT);
    rect(x - 6, y - 1, 12, 3, C_STAR_OUT);
    rect(x - 3, y - 3, 7, 7, C_AMBER);
    rect(x - 1, y - 1, 3, 3, C_WHITE);
}

static void draw_game_over(void) {
    char buf[8];
    rect(40, 78, 240, 84, C_PANEL);
    rect(40, 78, 240, 2, C_BASKET_H);
    rect(40, 160, 240, 2, C_BASKET_H);
    rect(40, 78, 2, 84, C_BASKET_H);
    rect(278, 78, 2, 84, C_BASKET_H);
    text(106, 90, "GAME OVER", C_WHITE, C_PANEL);
    digits(buf, score);
    text(106, 114, "SCORE ", C_DIM, C_PANEL);
    text(178, 114, buf, C_AMBER, C_PANEL);
    text(52, 138, "PRESS A TO RESTART", C_WHITE, C_PANEL);
}

static void spawn_star(int initial) {
    int i;
    for (i = 0; i < MAX_STARS; i++) {
        if (!stars[i].active) {
            stars[i].x = 18 + rnd(WIDTH - 36);
            stars[i].y = initial ? HUD_H + 14 : HUD_H + 8;
            stars[i].fraction = 0;
            stars[i].speed = 58 + rnd(22) + (score < 24 ? score * 2 : 48);
            stars[i].active = 1;
            touch(stars[i].x - 7, stars[i].y - 7, 14, 14);
            return;
        }
    }
}

static void reset_game(uint32_t ms, int commit) {
    int i;
    rng_state = 0x5eed1234u ^ (ms * 2654435761u);
    for (i = 0; i < MAX_STARS; i++) stars[i].active = 0;
    basket_fraction = 0;
    basket_x = (WIDTH - BASKET_W) / 2;
    score = 0;
    misses = 0;
    game_over = 0;
    spawn_acc = 0;
    badge_ms = 0;
    last_ms = ms;
    dx1 = 0;
    draw_hud();
    draw_sky_region(0, HUD_H, WIDTH, HEIGHT - HUD_H);
    draw_basket();
    spawn_star(1);
    draw_star(&stars[0]);
    if (commit) present(0, 0, WIDTH, HEIGHT);
}

void play_init(void) {
    reset_game(0, 0);
}

void play_tick(uint32_t ms, unsigned held, unsigned pressed) {
    int dt, dir, i, hud_changed = 0, over_now = 0;

    if (pressed & KEY_A) {
        reset_game(ms, 1);
        return;
    }

    dx1 = 0;
    dt = (int)(ms - last_ms);
    if (dt < 0) dt = 0;
    if (dt > 100) dt = 100;
    last_ms = ms;

    if (game_over) {
        if (badge_ms > ms) {
            badge_ms = 0;
            touch(badge_x, badge_y, 26, 16);
        }
        if (dx1) {
            draw_sky_region(dx0, dy0, dx1 - dx0, dy1 - dy0);
            draw_basket();
            present(dx0, dy0, dx1 - dx0, dy1 - dy0);
        }
        return;
    }

    /* Basket: held left/right moves smoothly, clamped to the playfield. */
    dir = ((held & KEY_RIGHT) ? 1 : 0) - ((held & KEY_LEFT) ? 1 : 0);
    if (dir) {
        basket_fraction += dir * 170 * dt;
        int next = basket_x + basket_fraction / 1000;
        basket_fraction %= 1000;
        if (next < 4) next = 4;
        if (next > WIDTH - BASKET_W - 4) next = WIDTH - BASKET_W - 4;
        if (next != basket_x) {
            touch(basket_x, BASKET_Y, BASKET_W, BASKET_H);
            basket_x = next;
            touch(basket_x, BASKET_Y, BASKET_W, BASKET_H);
        }
    }

    /* Expire the small "+1" catch badge without touching the whole screen. */
    if (badge_ms && ms >= badge_ms) {
        badge_ms = 0;
        touch(badge_x, badge_y, 26, 16);
    }

    /* Spawn pacing tightens gently as the score rises. */
    spawn_acc += (uint32_t)dt;
    {
        int interval = 1250 - (score < 18 ? score * 25 : 450);
        int live = 0;
        for (i = 0; i < MAX_STARS; i++) if (stars[i].active) live++;
        if (spawn_acc >= (uint32_t)interval && live < MAX_STARS) {
            spawn_acc = 0;
            spawn_star(0);
        }
    }

    for (i = 0; i < MAX_STARS; i++) {
        Star *s = &stars[i];
        if (!s->active) continue;
        touch(s->x - 7, s->y - 7, 14, 14);
        s->fraction += s->speed * dt;
        s->y += s->fraction / 1000;
        s->fraction %= 1000;

        /* Catch: star enters the open basket mouth. */
        if (s->y + 6 >= BASKET_Y && s->y - 6 <= BASKET_Y + BASKET_H &&
            s->x >= basket_x - 2 && s->x <= basket_x + BASKET_W + 2) {
            s->active = 0;
            score++;
            hud_changed = 1;
            badge_x = s->x - 12;
            if (badge_x < 4) badge_x = 4;
            if (badge_x > WIDTH - 28) badge_x = WIDTH - 28;
            badge_y = BASKET_Y - 24;
            badge_ms = ms + 420;
            touch(badge_x, badge_y, 26, 16);
            tone(720);
            continue;
        }

        /* Miss: star fell past the ground line. */
        if (s->y + 6 >= GROUND_Y) {
            s->active = 0;
            misses++;
            hud_changed = 1;
            tone(190);
            if (misses >= 3) over_now = 1;
            continue;
        }
        touch(s->x - 7, s->y - 7, 14, 14);
    }

    if (dx1) {
        draw_sky_region(dx0, dy0, dx1 - dx0, dy1 - dy0);
        draw_basket();
        for (i = 0; i < MAX_STARS; i++)
            if (stars[i].active) draw_star(&stars[i]);
        if (badge_ms) text(badge_x, badge_y, "+1", C_AMBER, C_SKY);
        present(dx0, dy0, dx1 - dx0, dy1 - dy0);
    }
    if (hud_changed) {
        draw_hud();
        present(0, 0, WIDTH, HUD_H);
    }
    if (over_now) {
        game_over = 1;
        badge_ms = 0;
        tone(140);
        draw_game_over();
        present(40, 78, 240, 84);
    }
}
