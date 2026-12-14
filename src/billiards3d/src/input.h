#ifndef R36S_INPUT_H
#define R36S_INPUT_H

enum InputAction {
    ACT_NONE = 0,
    ACT_AIM_LEFT,
    ACT_AIM_RIGHT,
    ACT_SHOOT,
    ACT_TOGGLE_GUIDE,
    ACT_TOGGLE_VIEW,
    ACT_TOGGLE_FOCUS,
    ACT_TOGGLE_NUMBERS,
    ACT_MENU_UP,
    ACT_MENU_DOWN,
    ACT_CONFIRM,
    ACT_PAUSE,
    ACT_MENU_RETURN,
    ACT_QUIT
};

/* Axis indices: 0 left, 1 right, 2 up, 3 down. */
struct InputState;

InputState *inputCreate(void);
void inputDestroy(InputState *s);
void inputSet(InputState *s, int axis, int down);
int inputHeld(const InputState *s, int axis);
void inputUpdate(InputState *s, int dtMs, void (*action)(InputAction, void *), void *user);

#endif
