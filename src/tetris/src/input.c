#include <stdlib.h>
#include <string.h>

#include "input.h"

#define DAS_MS 150
#define ARR_MS 40
#define SOFT_DROP_MS 45

struct InputState {
    int held[3];
    int acc[3];
    int repeating[3];
};

InputState *inputCreate(void)
{
    InputState *s = (InputState *)calloc(1, sizeof(InputState));
    return s;
}

void inputDestroy(InputState *s)
{
    free(s);
}

void inputSet(InputState *s, int index, int down)
{
    if (!s || index < 0 || index > 2) return;
    s->held[index] = down ? 1 : 0;
    s->acc[index] = 0;
    s->repeating[index] = 0;
}

void inputUpdate(InputState *s, int dtMs, void (*action)(InputAction, void *), void *user)
{
    int i;
    if (!s || !action) return;
    for (i = 0; i < 3; ++i) {
        if (!s->held[i]) continue;
        s->acc[i] += dtMs;
        if (i == 2) {
            while (s->acc[i] >= SOFT_DROP_MS) {
                s->acc[i] -= SOFT_DROP_MS;
                action(ACT_SOFTDROP, user);
            }
        } else if (!s->repeating[i]) {
            if (s->acc[i] >= DAS_MS) {
                s->acc[i] -= DAS_MS;
                s->repeating[i] = 1;
                action(i == 0 ? ACT_LEFT : ACT_RIGHT, user);
            }
        } else {
            while (s->acc[i] >= ARR_MS) {
                s->acc[i] -= ARR_MS;
                action(i == 0 ? ACT_LEFT : ACT_RIGHT, user);
            }
        }
    }
}
