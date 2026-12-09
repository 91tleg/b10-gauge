#include "lib/ui/popup.h"

#include <stddef.h>
#include <string.h>

#include "lib/display/display.h"
#include "lib/ui/font.h"

#define POPUP_BORDER ( 2 )

static const char * shown_text; /* NULL while no box is shown */
static uint16_t box_face;
static uint16_t box_ink;

/* The box's color at (bx, by), counted from its top left corner. */
static uint16_t box_pixel(
    int32_t bx,
    int32_t by
)
{
    size_t len      = strlen( shown_text );
    int32_t cell_w  = ( int32_t )FONT_CELL_W * POPUP_SCALE;
    int32_t text_x  = bx - ( ( POPUP_W - ( ( int32_t )len * cell_w ) ) / 2 );
    int32_t text_y  = by - POPUP_PAD;
    int32_t scale   = POPUP_SCALE;
    uint16_t result = box_face;

    if ( ( bx < POPUP_BORDER ) || ( bx >= ( POPUP_W - POPUP_BORDER ) )
         || ( by < POPUP_BORDER ) || ( by >= ( POPUP_H - POPUP_BORDER ) ) )
    {
        result = box_ink;
    }
    else if ( ( text_x >= 0 ) && ( text_x < ( ( int32_t )len * cell_w ) )
              && ( text_y >= 0 ) && ( text_y < TEXT_RECT_H( POPUP_SCALE ) ) )
    {
        int32_t within = text_x % cell_w;

        result = font_blend(
            box_ink,
            box_face,
            font_alpha(
                shown_text[text_x / cell_w],
                ( uint8_t )scale,
                ( uint16_t )within,
                ( uint16_t )text_y
            )
        );
    }
    else
    {
        /* The margin inside the border. */
    }
    return result;
}

void popup_cover(
    uint16_t x,
    uint16_t y,
    uint16_t w,
    uint16_t h,
    uint16_t * pixels
)
{
    if ( shown_text != NULL )
    {
        /* The part of the block that the box overlaps, in panel pixels. */
        int32_t x0 =
            ( ( int32_t )x > POPUP_X ) ? ( int32_t )x : ( int32_t )POPUP_X;
        int32_t y0 =
            ( ( int32_t )y > POPUP_Y ) ? ( int32_t )y : ( int32_t )POPUP_Y;
        int32_t x_end = ( int32_t )x + ( int32_t )w;
        int32_t y_end = ( int32_t )y + ( int32_t )h;

        x_end =
            ( x_end < ( POPUP_X + POPUP_W ) ) ? x_end : ( POPUP_X + POPUP_W );
        y_end =
            ( y_end < ( POPUP_Y + POPUP_H ) ) ? y_end : ( POPUP_Y + POPUP_H );
        for ( int32_t row = y0; row < y_end; row++ )
        {
            for ( int32_t col = x0; col < x_end; col++ )
            {
                int32_t at = ( ( row - ( int32_t )y ) * ( int32_t )w )
                             + ( col - ( int32_t )x );

                pixels[at] = box_pixel( col - POPUP_X, row - POPUP_Y );
            }
        }
    }
}

void popup_draw( void )
{
    if ( shown_text != NULL )
    {
        static uint16_t row_buf[POPUP_W];
        int32_t left  = POPUP_X;
        int32_t top   = POPUP_Y;
        int32_t width = POPUP_W;

        for ( int32_t row = 0; row < POPUP_H; row++ )
        {
            int32_t panel_y = top + row;
            uint16_t x      = ( uint16_t )left;
            uint16_t y      = ( uint16_t )panel_y;
            uint16_t w      = ( uint16_t )width;

            popup_cover( x, y, w, 1u, row_buf );
            ( void )display_blit( x, y, w, 1u, row_buf );
        }
    }
}

void popup_set_colors(
    uint16_t face,
    uint16_t ink
)
{
    box_face = face;
    box_ink  = ink;
}

void popup_show( const char * text )
{
    /* A longer text would not fit the box, so it is not shown at all. */
    shown_text = ( strlen( text ) <= ( size_t )POPUP_TEXT_MAX ) ? text : NULL;
    popup_draw();
}

void popup_hide( void )
{
    shown_text = NULL;
}
