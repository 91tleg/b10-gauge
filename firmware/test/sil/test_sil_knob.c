/* Knob timelines through the whole stack: counts into the encoder driver and
 * real edge times into the push recognizer, then the gauge, the saved
 * settings and the ECU session, judged by what reaches the flash, the screen
 * and the serial line. The scenarios run one after another from one
 * power-on, so each starts on the page the last one left, and the page
 * numbers below follow that order. */
#include "test/minitest.h"
#include "test/sil/harness.h"

/* A page change: stop, silence, read, first data. */
#define SETTLE_MS ( 1500u )

/* The page the gauge reads from the ECU, after a change has settled. */
static size_t page_now( void )
{
    return reading_page();
}

static void push_for( unsigned ms )
{
    push( true );
    run( ms );
    push( false );
    run( 40u );
}

/* The loop did not run for this long: edges keep the time they happened, but
 * nothing reads them until it comes back. */
static void stall( unsigned ms )
{
    now += ms;
}

/* The page background, which follows the theme. */
static uint16_t page_bg( void )
{
    return ( page != NULL ) ? page[0].bg : 0u;
}

static uint32_t stored( const char * key )
{
    uint32_t value = 0xFFFFFFFFu;
    size_t len     = 0u;

    ( void )hal_nvm_load( key, &value, sizeof( value ), &len );
    return value;
}

/* REQ INP-001 */
/* One click moves one page, either way, and a click whose contacts chatter
 * still moves exactly one. */
static void test_each_click_moves_one_page( void )
{
    CHECK_EQ( page_now(), 0u );
    turn( 1 );
    run( SETTLE_MS );
    CHECK_EQ( page_now(), 1u );

    for ( unsigned i = 0u; i < 4u; i++ )
    {
        fake_qdec_counts += 1; /* one edge of the click ... */
        run( 3u );
        fake_qdec_counts -= 1; /* ... bounces back ... */
        run( 3u );
        fake_qdec_counts += 1; /* ... and settles */
        run( 3u );
    }
    run( SETTLE_MS );
    CHECK_EQ( page_now(), 2u );

    turn( -1 );
    run( SETTLE_MS );
    CHECK_EQ( page_now(), 1u );
    turn( 1 );
    run( SETTLE_MS );
    CHECK_EQ( page_now(), 2u );
    CHECK_EQ( nvm_saves, 0u ); /* browsing writes no flash */
}

static bool popup_says( const char * text )
{
    return ( popup_text != NULL ) && ( strcmp( popup_text, text ) == 0 );
}

/* REQ INP-003 SAV-001 */
/* A long push saves the page and theme, pops up SAVED for three seconds over
 * the page, and does not also change the theme. It fires once however long it
 * lasts. */
static void test_a_long_push_saves_once( void )
{
    uint16_t before = page_bg();

    /* Page 2 is the engine speed, a number page. */
    push( true );
    run( 2100u );
    CHECK( popup_says( "SAVED" ) );
    CHECK( strcmp( row( 0 ), ecu_param_info( 2 )->name ) == 0 ); /* stays */
    CHECK_EQ(
        nvm_saves, 2u
    ); /* the page and the theme: the ECU profile is stored already */
    push( false );
    run( 2700u ); /* about 2.8 s after the save */
    CHECK( popup_says( "SAVED" ) );
    run( 400u ); /* past 3 s */
    CHECK( popup_text == NULL );
    CHECK( page != NULL ); /* the page is drawn again without it */
    CHECK( strcmp( row( 0 ), ecu_param_info( 2 )->name ) == 0 );
    CHECK_EQ( dial_repaints, 0u );
    CHECK_EQ( page_bg(), before );
    CHECK_EQ( page_now(), 2u );
    CHECK_EQ( stored( "param_idx" ), 2u );

    /* The same page again writes nothing, but still says SAVED. */
    push( true );
    run( 2100u );
    CHECK( popup_says( "SAVED" ) );
    CHECK_EQ( nvm_saves, 2u );
    push( false );
    run( 3200u );

    /* A long hold on a dial page: one save, and the dial stays up at every
     * point, with no number page taking its place. */
    turn( 1 );
    run( SETTLE_MS );
    CHECK_EQ( page_now(), 3u );
    push( true );
    run( 2100u );
    CHECK( page == NULL );
    CHECK( strcmp( dial_cfg->label, "COOLANT" ) == 0 );
    CHECK( popup_says( "SAVED" ) );
    run( 1100u ); /* 3.2 s into the hold */
    CHECK( page == NULL );
    CHECK( strcmp( dial_cfg->label, "COOLANT" ) == 0 );
    CHECK_EQ( dial_repaints, 0u );
    run( 2200u ); /* 5.4 s: the popup is gone, and only its box redrawn */
    CHECK( popup_text == NULL );
    CHECK_EQ( dial_repaints, 1u );
    CHECK( page == NULL );
    push( false );
    run( SETTLE_MS );
    CHECK_EQ( page_now(), 3u );
    CHECK_EQ( nvm_saves, 3u ); /* only the page changed */
    CHECK_EQ( stored( "param_idx" ), 3u );
}

/* REQ INP-003 */
static void test_release_just_either_side_of_the_long_time( void )
{
    turn( 1 );
    run( SETTLE_MS );
    push_for( 1950u );
    run( SETTLE_MS );
    CHECK_EQ( nvm_saves, 3u ); /* too short: nothing */

    push_for( 2050u );
    run( SETTLE_MS );
    CHECK_EQ( nvm_saves, 4u );
    CHECK_EQ( stored( "param_idx" ), 4u );
    CHECK_EQ( page_now(), 4u );
}

/* REQ INP-004 */
/* The loop is late, but the edges are not: what counts is when the switch
 * went up, not when it was noticed. */
static void test_a_late_poll_does_not_make_a_long_push( void )
{
    uint16_t before;

    turn( 1 );
    run( SETTLE_MS );
    before = page_bg();
    push( true );
    run( 1950u );
    push( false ); /* up at 1950 ms ... */
    stall( 300u ); /* ... but read at 2250 ms */
    run( SETTLE_MS );
    CHECK_EQ( nvm_saves, 4u );
    CHECK_EQ( page_bg(), before ); /* and it is no tap either */

    /* Held through a stall: the long push is found when the loop returns,
     * once, and the release after it is not a tap. */
    push( true );
    stall( 2200u );
    run( 100u );
    CHECK_EQ( nvm_saves, 5u );
    push( false );
    run( SETTLE_MS );
    CHECK_EQ( page_bg(), before );
    CHECK_EQ( nvm_saves, 5u );

    /* Such a late release leaves nothing stuck: the knob still turns. */
    push( true );
    run( 100u );
    push( false );
    stall( 700u );
    run( 200u );
    turn( 1 );
    run( SETTLE_MS );
    CHECK_EQ( page_now(), 6u );
    turn( -1 );
    run( SETTLE_MS );
}

/* REQ INP-002 */
/* Short pushes switch the theme and are never written without a long one. */
static void test_taps_switch_the_theme_in_ram_only( void )
{
    uint16_t first;
    uint16_t other;

    run( 3200u );          /* the popup is over */
    CHECK( page != NULL ); /* page 5 is a number page */
    first = page_bg();
    push_for( 100u );
    run( 200u );
    other = page_bg();
    CHECK( other != first );
    push_for( 100u );
    run( 200u );
    CHECK_EQ( page_bg(), first );
    CHECK_EQ( nvm_saves, 5u );
}

/* A theme change under a popup redraws the page, and the popup over it in the
 * new colors. */
static void test_a_tap_under_a_popup_keeps_it_on_top( void )
{
    uint16_t face;
    unsigned redraws;

    push_for( 2100u ); /* the theme changed since the last save */
    CHECK( popup_says( "SAVED" ) );
    face    = popup_face;
    redraws = popup_redraws;
    push_for( 100u );
    run( 100u );
    CHECK( popup_says( "SAVED" ) );
    CHECK( popup_face != face );
    CHECK_EQ( popup_redraws, redraws + 1u );
    push_for( 100u ); /* back to the first theme */
    run( 3200u );
    CHECK( popup_text == NULL );
    CHECK_EQ( nvm_saves, 6u ); /* the theme alone */
}

/* REQ INP-005 */
/* Turning while the knob is pushed moves nothing, then or afterwards. */
static void test_a_turn_while_pushed_is_dropped( void )
{
    push( true );
    run( 100u );
    turn( 3 );
    push( false );
    run( SETTLE_MS );
    CHECK_EQ( page_now(), 5u );
}

/* REQ CLR-001 CLR-003 */
/* On a trouble code page, a hold that ends before the two seconds shows the
 * prompt and then goes quietly: nothing is cleared or written. */
static void test_an_early_release_abandons_the_clear( void )
{
    uint16_t before;

    turn( 14 ); /* many clicks at once land on one page */
    run( SETTLE_MS );
    CHECK_EQ( page_now(), 19u );
    before = page_bg();

    push( true );
    run( 900u );
    CHECK( strstr( row( 9 ), "HOLD TO CLEAR" ) != NULL );
    push( false );
    run( 500u );
    CHECK( strstr( row( 9 ), "HOLD" ) == NULL );
    CHECK_EQ( ecu_clear_state(), ECU_CLEAR_IDLE );
    CHECK_EQ( sim.writes, 0u );
    CHECK_EQ( page_bg(), before );
}

/* REQ CLR-004 */
/* The knob does not move the page while a clear runs, and works again once
 * the result has been dismissed. Nothing but the clear address and this page
 * is read, and the clear saves nothing. */
static void test_turns_are_ignored_during_a_clear( void )
{
    const ssm1_profile_t * p = profile();
    uint16_t page_addr       = p->params[19].addr;
    unsigned saves_before    = nvm_saves;
    size_t at_turn;

    push( true );
    run( 2500u );
    CHECK_EQ( ecu_clear_state(), ECU_CLEAR_BUSY );
    push( false );
    run( 100u );
    at_turn = tx_count;
    turn( 1 );
    run( 300u );

    for ( unsigned i = 0u; i < 30000u; i++ )
    {
        if ( ecu_clear_state() != ECU_CLEAR_BUSY )
        {
            break;
        }
        step();
    }
    CHECK_EQ( ecu_clear_state(), ECU_CLEAR_DONE );
    CHECK_EQ( sim.writes, 4u );
    CHECK_EQ( nvm_saves, saves_before );
    turn( 1 ); /* the result is still showing */
    CHECK_EQ( page_now(), 19u );
    for ( size_t i = at_turn - ( at_turn % 4u ); ( i + 4u ) <= tx_count;
          i += 4u )
    {
        if ( tx_log[i] == 0x78u )
        {
            uint16_t addr =
                ( uint16_t )( ( tx_log[i + 1u] << 8 ) | tx_log[i + 2u] );

            CHECK( ( addr == p->clear_addr ) || ( addr == page_addr ) );
        }
    }

    /* Dismiss with a new press, and the knob moves on again. */
    push_for( 100u );
    run( 300u );
    turn( 1 );
    run( SETTLE_MS );
    CHECK_EQ( page_now(), 20u );
}

int main( void )
{
    boot( ROM_KEY );
    run( 3000u ); /* identified, on page 0 */
    test_each_click_moves_one_page();
    test_a_long_push_saves_once();
    test_release_just_either_side_of_the_long_time();
    test_a_late_poll_does_not_make_a_long_push();
    test_taps_switch_the_theme_in_ram_only();
    test_a_tap_under_a_popup_keeps_it_on_top();
    test_a_turn_while_pushed_is_dropped();
    test_an_early_release_abandons_the_clear();
    test_turns_are_ignored_during_a_clear();
    return MT_RESULT();
}
