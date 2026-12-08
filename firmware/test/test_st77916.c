/* The ST77916 driver against fake HAL calls: the shape of the panel maker's
 * start-up sequence, the bus clock limit and drawing on a 360 x 360 panel.
 * It cannot tell whether the panel accepts the values; only the panel can.
 * Drawing itself is panel_spi.c, which test_gc9a01 covers too. */
#include "test/fake_panel_hal.h"
#include "test/minitest.h"

/* The manual lists 216 commands before display on. */
#define MANUAL_COMMANDS ( 216u )

static void test_init_follows_the_manual_and_leaves_the_panel_off( void )
{
    const display_pins_t pins = pins_with( true );
    uint32_t waits            = 0u;

    cmd_count = 0u;
    forget_wire();
    CHECK_EQ( display_init( &pins ), HAL_STATUS_OK );
    CHECK_EQ( cmd_count, MANUAL_COMMANDS );
    CHECK( xfer_count < XFER_MAX ); /* nothing fell off the log */

    /* The first register of the manual's code, with its value. */
    CHECK_EQ( cmd_log[0], 0xF0u );
    CHECK_EQ( xfers[1].first[0], 0x08u );
    /* The last three: 16 bit pixels, inversion on, sleep out. */
    CHECK_EQ( cmd_log[MANUAL_COMMANDS - 3u], 0x3Au );
    CHECK_EQ( cmd_log[MANUAL_COMMANDS - 2u], 0x21u );
    CHECK_EQ( cmd_log[MANUAL_COMMANDS - 1u], 0x11u );
    CHECK_EQ( waited_ms[MANUAL_COMMANDS - 1u], 200u );
    /* Ten 10 ms waits, 100 ms for the memory clear and 200 ms to wake. */
    for ( unsigned i = 0u; i < cmd_count; i++ )
    {
        waits += waited_ms[i];
        CHECK( cmd_log[i] != 0x29u ); /* not switched on yet */
    }
    CHECK_EQ( waits, 400u );
    CHECK( !backlight_level );

    CHECK_EQ( display_on(), HAL_STATUS_OK );
    CHECK_EQ( cmd_log[MANUAL_COMMANDS], 0x29u );
    CHECK( backlight_level );
}

static void test_the_bus_clock_stays_within_the_panels_limit( void )
{
    display_pins_t pins = pins_with( false );

    pins.spi_hz = 32000000u;
    CHECK_EQ( display_init( &pins ), HAL_STATUS_OK );
    CHECK_EQ( opened_hz, 15000000u );
    pins.spi_hz = 4000000u;
    CHECK_EQ( display_init( &pins ), HAL_STATUS_OK );
    CHECK_EQ( opened_hz, 4000000u );
}

/* Columns and rows past 255 need their high byte, and a full clear is every
 * one of the 360 x 360 pixels. */
static void test_drawing_reaches_the_far_corner( void )
{
    const display_pins_t pins = pins_with( false );
    static const uint16_t px[1];
    size_t bytes = 0u;

    CHECK_EQ( display_init( &pins ), HAL_STATUS_OK );
    forget_wire();
    CHECK_EQ( display_blit( 359u, 359u, 1u, 1u, px ), HAL_STATUS_OK );
    CHECK_EQ( xfers[1].first[0], 0x01u ); /* column 359 = 0x0167 */
    CHECK_EQ( xfers[1].first[1], 0x67u );
    CHECK_EQ( xfers[3].first[0], 0x01u );
    CHECK_EQ( xfers[3].first[1], 0x67u );
    CHECK_EQ( display_blit( 360u, 0u, 1u, 1u, px ), HAL_ERR_INVALID );

    forget_wire();
    CHECK_EQ( display_clear( 0u ), HAL_STATUS_OK );
    for ( unsigned i = 5u; i < xfer_count; i++ )
    {
        bytes += xfers[i].len;
    }
    CHECK_EQ( bytes, ( size_t )360u * 360u * 2u );
}

int main( void )
{
    test_init_follows_the_manual_and_leaves_the_panel_off();
    test_the_bus_clock_stays_within_the_panels_limit();
    test_drawing_reaches_the_far_corner();
    return MT_RESULT();
}
