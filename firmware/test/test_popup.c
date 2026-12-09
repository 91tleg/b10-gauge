/* The popup against a fake panel: what it covers, what it leaves alone, and
 * that text drawn afterwards does not punch through it. */
#include <string.h>

#include "lib/display/display.h"
#include "lib/ui/popup.h"
#include "lib/ui/text.h"
#include "test/minitest.h"

#define FACE ( 0x1111u )
#define INK  ( 0x2222u )
#define PAGE ( 0x3333u )

static uint16_t panel[DISPLAY_HEIGHT][DISPLAY_WIDTH];

hal_status_t display_blit(
    uint16_t x,
    uint16_t y,
    uint16_t w,
    uint16_t h,
    const uint16_t * pixels
)
{
    for ( uint16_t row = 0; row < h; row++ )
    {
        for ( uint16_t col = 0; col < w; col++ )
        {
            panel[y + row][x + col] = pixels[( ( size_t )row * w ) + col];
        }
    }
    return HAL_STATUS_OK;
}

hal_status_t display_clear( uint16_t color_rgb565 )
{
    for ( uint16_t row = 0; row < DISPLAY_HEIGHT; row++ )
    {
        for ( uint16_t col = 0; col < DISPLAY_WIDTH; col++ )
        {
            panel[row][col] = color_rgb565;
        }
    }
    return HAL_STATUS_OK;
}

static bool in_box(
    int32_t col,
    int32_t row
)
{
    return ( col >= POPUP_X ) && ( col < ( POPUP_X + POPUP_W ) )
           && ( row >= POPUP_Y ) && ( row < ( POPUP_Y + POPUP_H ) );
}

/* Pixels of the box that are not PAGE, and pixels outside it that are not. */
static void count_changed(
    unsigned * inside,
    unsigned * outside
)
{
    *inside  = 0u;
    *outside = 0u;
    for ( int32_t row = 0; row < ( int32_t )DISPLAY_HEIGHT; row++ )
    {
        for ( int32_t col = 0; col < ( int32_t )DISPLAY_WIDTH; col++ )
        {
            if ( panel[row][col] != PAGE )
            {
                *( in_box( col, row ) ? inside : outside ) += 1u;
            }
        }
    }
}

static void wide_text( char * buf )
{
    ( void )strcpy( buf, "MMMMMMMMMMMMMMMM" );
}

static void test_the_box_covers_itself_and_nothing_else( void )
{
    unsigned inside;
    unsigned outside;

    ( void )display_clear( PAGE );
    popup_set_colors( FACE, INK );
    popup_show( "SAVE FAILED" ); /* the longest message */
    count_changed( &inside, &outside );
    CHECK_EQ( inside, ( unsigned )( POPUP_W * POPUP_H ) );
    CHECK_EQ( outside, 0u );
    CHECK_EQ( panel[POPUP_Y][POPUP_X], INK ); /* the border */
    CHECK_EQ( panel[POPUP_Y + 3][POPUP_X + 3], FACE );
}

static void test_text_drawn_later_stays_under_the_box( void )
{
    static uint16_t before[DISPLAY_HEIGHT][DISPLAY_WIDTH];
    text_widget_t widget = {
        .text  = wide_text,
        .rect  = { 0u, 0u, DISPLAY_WIDTH, 7u * 2u },
        .fg    = 0xFFFFu,
        .bg    = 0x0000u,
        .scale = 2u
    };

    widget.rect.y = ( uint16_t )( UI_CY - 7 );
    popup_show( "SAVED" );
    ( void )memcpy( before, panel, sizeof( panel ) );
    text_init( &widget, 1u, PAGE );
    popup_draw(); /* as the gauge does after opening a page */
    for ( int32_t row = POPUP_Y; row < ( POPUP_Y + POPUP_H ); row++ )
    {
        CHECK(
            memcmp(
                &panel[row][POPUP_X],
                &before[row][POPUP_X],
                ( size_t )POPUP_W * sizeof( panel[0][0] )
            )
            == 0
        );
    }
    CHECK( panel[UI_CY][0] != PAGE ); /* beside the box the text is drawn */
}

static void test_a_hidden_box_covers_nothing( void )
{
    unsigned inside;
    unsigned outside;
    uint16_t pixel = PAGE;

    popup_hide();
    ( void )display_clear( PAGE );
    popup_draw();
    popup_cover( ( uint16_t )UI_CX, ( uint16_t )UI_CY, 1u, 1u, &pixel );
    count_changed( &inside, &outside );
    CHECK_EQ( inside, 0u );
    CHECK_EQ( outside, 0u );
    CHECK_EQ( pixel, PAGE );

    popup_show( "FAR TOO LONG" ); /* does not fit the box */
    count_changed( &inside, &outside );
    CHECK_EQ( inside, 0u );
}

int main( void )
{
    test_the_box_covers_itself_and_nothing_else();
    test_text_drawn_later_stays_under_the_box();
    test_a_hidden_box_covers_nothing();
    return MT_RESULT();
}
