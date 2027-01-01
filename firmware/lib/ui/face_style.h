/* The colors of one look, as the dials and pages take them. A look is data
 * the drawing code is handed, so where it comes from does not matter to it. */
#ifndef FACE_STYLE_H
#define FACE_STYLE_H

#include <stdint.h>

typedef struct
{
    uint16_t face;   /* dial face and page background */
    uint16_t ink;    /* dial ticks, numbers and text */
    uint16_t needle; /* the dial's needle */
} face_style_t;

#endif /* FACE_STYLE_H */
