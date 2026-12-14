#ifndef POKER_SCALE_H
#define POKER_SCALE_H

/* Rendering pixel scale: 1 = direct 640x480, 2 = 2x supersampled target. */
extern int gPixScale;

void setPixelScale(int scale);

#endif
