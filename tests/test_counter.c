#include <assert.h>
#include "../plays/counter/counter_core.h"

int main(void)
{
    counter_state_t state = {0};
    counter_press(&state, COUNTER_A);
    assert(state.count == COUNTER_INCREMENT);
    counter_press(&state, COUNTER_AUX);
    assert(state.color == 1 && state.count == COUNTER_INCREMENT);
    counter_press(&state, COUNTER_AUX);
    assert(state.color == 0);
    counter_press(&state, COUNTER_B);
    assert(state.count == 0);
    state.count = COUNTER_LIMIT;
    counter_press(&state, COUNTER_A);
    assert(state.count == COUNTER_LIMIT);
}
