/* Original counter UI and input adapter; the external SDK supplies boot and device code. */
#include <string.h>
#include "counter_core.h"

/* Stateless pilot: preserve existing shared profiles on exit. */
bool __wrap_game_profile_commit(void) { return true; }

static void draw(const counter_state_t *state)
{
    const uint16_t bg = state->color ? game_color565(237, 235, 226) : game_color565(245, 244, 238);
    const uint16_t ink = game_color565(20, 20, 19);
    game_display_clear(bg);
    game_display_text(16, 16, "PLAY // COUNTER", ink, bg);
    char count[16];
    snprintf(count, sizeof(count), "%d", state->count);
    int length = (int)strlen(count);
    /* Large digits by rendering seven segments into the native RGB565 buffer. */
    static const unsigned char segments[] = {0x3f, 0x06, 0x5b, 0x4f, 0x66, 0x6d, 0x7d, 0x07, 0x7f, 0x6f};
    static const int rects[7][4] = {{6,0,24,5},{30,6,5,26},{30,34,5,26},{6,60,24,5},{0,34,5,26},{0,6,5,26},{6,30,24,5}};
    for (int n=0; n<length; ++n) {
        unsigned char mask=segments[count[n]-'0'];
        int x = (320-length*42)/2 + n*42;
        for (int i=0; i<7; ++i) {
            if (mask & (1<<i)) {
                const int *r=rects[i];
                game_display_fill_rect(x+r[0], 83+r[1], r[2], r[3], ink);
            }
        }
    }
    char controls[40];
    snprintf(controls, sizeof(controls), "A +%d   B RESET   X COLOR", COUNTER_INCREMENT);
    game_display_text(16, 178, controls, ink, bg);
    game_display_text(16, 210, "X+Y EXIT", ink, bg);
    game_display_flush();
}

static void game0_run(void)
{
    counter_state_t state = {0};
    draw(&state);
    launcher_lcd_display_on();
    for (;;) {
        game_keys_poll();
        if (game_keys_down(GAME_KEY_F1) && game_keys_down(GAME_KEY_F2)) return;
        int key = -1;
        if (game_keys_pressed(GAME_KEY_F4)) key = COUNTER_A;
        else if (game_keys_pressed(GAME_KEY_F3)) key = COUNTER_B;
        else if (game_keys_pressed(GAME_KEY_F1)) key = COUNTER_AUX;
        if (key >= 0) {
            counter_press(&state, (enum counter_key)key);
            ESP_LOGI(TAG, "counter key=%d count=%d color=%d", key, state.count, state.color);
            draw(&state);
        }
        vTaskDelay(pdMS_TO_TICKS(20));
    }
}

