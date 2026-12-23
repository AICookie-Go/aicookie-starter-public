#include "counter_core.h"

static counter_state_t state;

void reset(void) { state = (counter_state_t){0}; }
int get_count(void) { return state.count; }
int get_color(void) { return state.color; }

void press(int key)
{
    if (key >= COUNTER_A && key <= COUNTER_AUX)
        counter_press(&state, (enum counter_key)key);
}
