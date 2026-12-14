#ifndef INPUT_H
#define INPUT_H

typedef enum {
    ACT_NONE = 0,
    ACT_LEFT,
    ACT_RIGHT,
    ACT_SOFTDROP,
    ACT_HARDDROP,
    ACT_ROT_CW,
    ACT_ROT_CCW,
    ACT_HOLD,
    ACT_PAUSE,
    ACT_CONFIRM,
    ACT_MENU_UP,
    ACT_MENU_DOWN,
    ACT_QUIT
} InputAction;

typedef struct InputState InputState;

/* index: 0 = left, 1 = right, 2 = soft drop */
InputState *inputCreate(void);
void inputDestroy(InputState *s);
void inputSet(InputState *s, int index, int down);
void inputUpdate(InputState *s, int dtMs, void (*action)(InputAction, void *), void *user);

#endif
