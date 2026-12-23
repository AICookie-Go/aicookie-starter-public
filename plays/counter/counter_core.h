#ifndef AICOOKIE_COUNTER_CORE_H
#define AICOOKIE_COUNTER_CORE_H

/* The same state transitions run in the S3 app, browser Wasm, and host test. */
typedef struct {
    int count;
    int color;
} counter_state_t;

enum counter_key { COUNTER_A, COUNTER_B, COUNTER_AUX };
#define COUNTER_INCREMENT 1
#define COUNTER_LIMIT 9999

static inline void counter_press(counter_state_t *state, enum counter_key key)
{
    switch (key) {
    case COUNTER_A:
        if (state->count <= COUNTER_LIMIT - COUNTER_INCREMENT)
            state->count += COUNTER_INCREMENT;
        break;
    case COUNTER_B:
        state->count = 0;
        break;
    case COUNTER_AUX:
        state->color ^= 1;
        break;
    }
}
#endif
