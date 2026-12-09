/* A short message in a box over the middle of whatever page is shown. The
 * page keeps drawing underneath: the text engine and the dial pass their
 * pixels through popup_cover, which keeps the box on top. */
#ifndef UI_POPUP_H
#define UI_POPUP_H

#include <stdint.h>

#include "lib/ui/text.h"
#include "lib/ui/ui_geom.h"

/* The longest message the box holds. */
#define POPUP_TEXT_MAX ( 11 )

/* The box: the longest message with a margin around it, centered. */
#define POPUP_SCALE UI_TEXT_SCALE( 2 )
#define POPUP_PAD   UI_LEN( 100 )
#define POPUP_W                                                                \
    ( TEXT_RECT_W( POPUP_TEXT_MAX, POPUP_SCALE ) + ( 2 * POPUP_PAD ) )
#define POPUP_H ( TEXT_RECT_H( POPUP_SCALE ) + ( 2 * POPUP_PAD ) )
#define POPUP_X ( UI_CX - ( POPUP_W / 2 ) )
#define POPUP_Y ( UI_CY - ( POPUP_H / 2 ) )

/* Sets the box's colors; takes effect at the next popup_show or popup_draw. */
void popup_set_colors(
    uint16_t face,
    uint16_t ink
);

/* Draws the box with text, which must stay valid until popup_hide. */
void popup_show( const char * text );

/* Takes the box away. Its pixels stay on the panel until the caller draws
 * the page there again. */
void popup_hide( void );

/* Draws the box again, if one is shown. For a page that has just cleared the
 * panel. */
void popup_draw( void );

/* Puts the shown box over a w x h block of pixels, row-major, that is about
 * to be sent to (x, y). Does nothing while no box is shown. */
void popup_cover(
    uint16_t x,
    uint16_t y,
    uint16_t w,
    uint16_t h,
    uint16_t * pixels
);

#endif /* UI_POPUP_H */
