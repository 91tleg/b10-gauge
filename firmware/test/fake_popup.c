#include "test/fake_popup.h"

#include <stddef.h>

const char * popup_text; /* NULL while no popup is up */
unsigned popup_shows;
unsigned popup_redraws; /* drawn again over a page just opened */
uint16_t popup_face;
unsigned dial_repaints;

void popup_set_colors(
    uint16_t face,
    uint16_t ink
)
{
    popup_face = face;
    ( void )ink;
}

void popup_show( const char * text )
{
    popup_text = text;
    popup_shows++;
}

void popup_hide( void )
{
    popup_text = NULL;
}

void popup_draw( void )
{
    if ( popup_text != NULL )
    {
        popup_redraws++;
    }
}

void dial_repaint(
    const dial_widget_t * d,
    int16_t x0,
    int16_t y0,
    int16_t x1,
    int16_t y1
)
{
    ( void )d;
    ( void )x0;
    ( void )y0;
    ( void )x1;
    ( void )y1;
    dial_repaints++;
}
