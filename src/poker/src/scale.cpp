#include "scale.h"

int gPixScale = 1;

void setPixelScale(int scale)
{
    gPixScale = scale >= 1 ? scale : 1;
}
