#include "input.h"

#include <cstdlib>
#include <cstring>

namespace {
const int AXIS_COUNT = 4;
const int DAS_MS = 170;
const int ARR_MS = 55;
} // namespace

struct InputState {
    int held[AXIS_COUNT];
    int acc[AXIS_COUNT];
    int repeating[AXIS_COUNT];
};

InputState *inputCreate(void)
{
    return (InputState *)std::calloc(1, sizeof(InputState));
}

void inputDestroy(InputState *s)
{
    std::free(s);
}

void inputSet(InputState *s, int axis, int down)
{
    if (!s || axis < 0 || axis >= AXIS_COUNT) return;
    s->held[axis] = down ? 1 : 0;
    s->acc[axis] = 0;
    s->repeating[axis] = 0;
}

int inputHeld(const InputState *s, int axis)
{
    if (!s || axis < 0 || axis >= AXIS_COUNT) return 0;
    return s->held[axis];
}

void inputUpdate(InputState *s, int dtMs, void (*action)(InputAction, void *), void *user)
{
    if (!s || !action) return;
    for (int i = 0; i < AXIS_COUNT; ++i) {
        if (!s->held[i]) continue;
        /* Only left/right drive repeating actions; up/down are used as plain
           held states by the menu code. */
        if (i > 1) continue;
        s->acc[i] += dtMs;
        if (!s->repeating[i]) {
            if (s->acc[i] >= DAS_MS) {
                s->acc[i] -= DAS_MS;
                s->repeating[i] = 1;
            } else {
                continue;
            }
        }
        while (s->acc[i] >= ARR_MS) {
            s->acc[i] -= ARR_MS;
            switch (i) {
            case 0: action(ACT_AIM_LEFT, user); break;
            default: action(ACT_AIM_RIGHT, user); break;
            }
        }
    }
}
