/* The encoder driver on its own: counts in, whole clicks out. */
#include "test/fake_qdec.h"
#include "test/minitest.h"

static uint32_t now;

static int32_t take_after(
    uint32_t delta_ms,
    int32_t counts
)
{
    now += delta_ms;
    fake_qdec_counts += counts;
    return encoder_take_clicks( now );
}

static void open_knob(
    uint8_t counts_per_click,
    bool reversed
)
{
    const encoder_cfg_t cfg = { 0u, counts_per_click, reversed };

    CHECK_EQ( encoder_open( &cfg ), HAL_STATUS_OK );
}

static void test_four_counts_make_a_click_each_way( void )
{
    open_knob( 4u, false );
    CHECK_EQ( take_after( 10u, 0 ), 0 );
    CHECK_EQ( take_after( 10u, 4 ), 1 );
    CHECK_EQ( take_after( 10u, -4 ), -1 );
    CHECK_EQ( take_after( 10u, 12 ), 3 ); /* several at once */
    CHECK_EQ( take_after( 10u, -8 ), -2 );
}

static void test_part_of_a_click_is_kept( void )
{
    open_knob( 4u, false );
    CHECK_EQ( take_after( 10u, 3 ), 0 );
    CHECK_EQ( take_after( 10u, 1 ), 1 );
    CHECK_EQ( take_after( 10u, -3 ), 0 );
    CHECK_EQ( take_after( 10u, -1 ), -1 );
    CHECK_EQ( take_after( 10u, 6 ), 1 ); /* two counts over */
    CHECK_EQ( take_after( 10u, 2 ), 1 );
}

/* A contact chattering between two states counts up and down again. */
static void test_chatter_is_not_a_click( void )
{
    open_knob( 4u, false );
    for ( int i = 0; i < 20; i++ )
    {
        CHECK_EQ( take_after( 1u, 1 ), 0 );
        CHECK_EQ( take_after( 1u, -1 ), 0 );
    }
}

/* A missed count leaves part of a click behind. Once the knob has been
 * still, it is dropped, so the next turn the other way is not swallowed. */
static void test_a_still_knob_forgets_part_of_a_click( void )
{
    open_knob( 4u, false );
    CHECK_EQ( take_after( 10u, 3 ), 0 ); /* one count was missed */
    CHECK_EQ( take_after( 499u, 0 ), 0 );
    CHECK_EQ( take_after( 1u, -4 ), -1 ); /* 500 ms still: forgotten */

    CHECK_EQ( take_after( 10u, 2 ), 0 );
    CHECK_EQ( take_after( 499u, 2 ), 1 ); /* just inside: still counted */
}

static void test_the_timer_wrapping_does_not_forget_early( void )
{
    open_knob( 4u, false );
    now = UINT32_MAX - 5u;
    CHECK_EQ( take_after( 0u, 3 ), 0 );
    CHECK_EQ( take_after( 10u, 1 ), 1 );
}

static void test_two_counts_per_click_and_reversed( void )
{
    open_knob( 2u, false );
    CHECK_EQ( take_after( 10u, 2 ), 1 );
    CHECK_EQ( take_after( 10u, -5 ), -2 );

    open_knob( 4u, true );
    CHECK_EQ( take_after( 10u, 4 ), -1 );
    CHECK_EQ( take_after( 10u, -4 ), 1 );
}

static void test_discard_drops_counts_and_part_clicks( void )
{
    open_knob( 4u, false );
    CHECK_EQ( take_after( 10u, 3 ), 0 );
    fake_qdec_counts = 9;
    encoder_discard();
    CHECK_EQ( take_after( 10u, 1 ), 0 );
}

static void test_a_knob_that_will_not_open_never_moves( void )
{
    const encoder_cfg_t none = { 0u, 0u, false };

    CHECK_EQ( encoder_open( NULL ), HAL_ERR_INVALID );
    CHECK_EQ( encoder_open( &none ), HAL_ERR_INVALID );
    CHECK_EQ( take_after( 10u, 8 ), 0 );

    fake_qdec_open_result = HAL_ERR_IO;
    CHECK_EQ( encoder_open( &fake_knob ), HAL_ERR_IO );
    CHECK_EQ( take_after( 10u, 8 ), 0 );
    fake_qdec_open_result = HAL_STATUS_OK;
}

int main( void )
{
    test_four_counts_make_a_click_each_way();
    test_part_of_a_click_is_kept();
    test_chatter_is_not_a_click();
    test_a_still_knob_forgets_part_of_a_click();
    test_the_timer_wrapping_does_not_forget_early();
    test_two_counts_per_click_and_reversed();
    test_discard_drops_counts_and_part_clicks();
    test_a_knob_that_will_not_open_never_moves();

    return MT_RESULT();
}
