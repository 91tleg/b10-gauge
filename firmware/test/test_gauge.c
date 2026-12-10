/* Test the knob handling against fake ECU, HAL, and NVM calls.
 * Each test phase continues from the previous phase's state. */
#include <string.h>

#include "app/fw_info.h"
#include "lib/ui/dial.h"
#include "lib/ecu/ecu.h"
#include "app/gauge.h"
#include "hal/hal_gpio.h"
#include "hal/hal_log.h"
#include "hal/hal_nvm.h"
#include "test/fake_popup.h"
#include "test/fake_qdec.h"
#include "test/minitest.h"
#include "lib/ui/text.h"

#define PUSH_ID ( ( hal_gpio_id_t )1u )

static bool clear_started;
static ecu_clear_t clear_result = ECU_CLEAR_BUSY;
static size_t last_selected_idx = 999u; /* sentinel: no selection observed */
static unsigned selects;

size_t ecu_param_count( void )
{
    return 3u;
}

/* Parameters 0 and 1 are plain readings; parameter 2 holds trouble codes. */
const ecu_param_info_t * ecu_param_info( size_t idx )
{
    static ecu_param_info_t info = {
        .name       = "RPM",
        .unit       = "rpm",
        .unit_neg   = NULL,
        .decode     = ECU_DEC_LINEAR,
        .scale_num  = 1,
        .scale_den  = 1,
        .offset     = 0,
        .decimals   = 0,
        .lookup     = NULL,
        .flags      = NULL,
        .flag_count = 0,
    };

    info.trouble_codes = ( idx == 2u );
    return ( idx < 3u ) ? &info : NULL;
}

bool ecu_select_param( size_t idx )
{
    last_selected_idx = idx;
    selects++;
    return true;
}

bool ecu_get_value(
    size_t idx,
    int32_t * out
)
{
    ( void )idx;
    ( void )out;
    return false; /* never a fresh value: rendering is not under test */
}

bool ecu_clear_start( void )
{
    clear_started = true;
    return true;
}

ecu_clear_t ecu_clear_state( void )
{
    return clear_result;
}

ecu_link_t ecu_link( void )
{
    return ECU_LINK_DOWN;
}

/* The page that shows the firmware version needs one. */
const fw_info_t fw_info = { "9.9.9-test" };

/* 0 until the ECU has identified itself, as the real one reports. */
static uint32_t fake_rom_id;
static uint16_t assumed_with = 0xFFFFu; /* the key the gauge assumed */

uint16_t ecu_assume_profile( uint16_t profile_key )
{
    assumed_with = profile_key;
    return profile_key;
}

uint32_t ecu_id( void )
{
    return fake_rom_id;
}

/* Dashes until identified, as the real ECU layer shows. */
void ecu_id_text(
    char * buf,
    size_t size
)
{
    if ( size > 0u )
    {
        ( void )strncpy(
            buf, ( fake_rom_id == 0u ) ? "--.--.--" : "AB.CD.EF", size - 1u
        );
        buf[size - 1u] = '\0';
    }
}

void hal_log_write( const char * text )
{
    ( void )text;
}

static unsigned page_writes;
static unsigned theme_writes;
static uint32_t nvm_saved_page;

hal_status_t hal_nvm_save(
    const char * key,
    const void * data,
    size_t len
)
{
    if ( ( strcmp( key, "param_idx" ) == 0 )
         && ( len == sizeof( nvm_saved_page ) ) )
    {
        ( void )memcpy( &nvm_saved_page, data, len );
        page_writes++;
    }
    if ( strcmp( key, "theme" ) == 0 )
    {
        theme_writes++;
    }
    return HAL_STATUS_OK;
}

/* Tests can provide a stored selection before the first poll. */
static bool nvm_load_ok;
static uint32_t nvm_load_value;

hal_status_t hal_nvm_load(
    const char * key,
    void * data,
    size_t max,
    size_t * len
)
{
    hal_status_t status = HAL_ERR_INVALID;

    ( void )key;
    if ( nvm_load_ok && ( max >= sizeof( nvm_load_value ) ) )
    {
        ( void )memcpy( data, &nvm_load_value, sizeof( nvm_load_value ) );
        *len   = sizeof( nvm_load_value );
        status = HAL_STATUS_OK;
    }
    return status;
}

hal_status_t hal_gpio_open(
    hal_gpio_id_t id,
    hal_gpio_mode_t mode
)
{
    ( void )id;
    ( void )mode;
    return HAL_STATUS_OK;
}

/* One pending edge of the push switch, consumed by the next poll. */
typedef struct
{
    bool level;
    bool pending;
    uint32_t timestamp_ms;
} fake_edge_t;

static fake_edge_t push_edge;

hal_status_t hal_gpio_watch( hal_gpio_id_t id )
{
    ( void )id;
    return HAL_STATUS_OK;
}

bool hal_gpio_take_edge(
    hal_gpio_id_t id,
    bool * level,
    uint32_t * timestamp_ms
)
{
    bool had_edge = ( id == PUSH_ID ) && push_edge.pending;

    if ( had_edge )
    {
        *level            = push_edge.level;
        *timestamp_ms     = push_edge.timestamp_ms;
        push_edge.pending = false;
    }
    return had_edge;
}

hal_status_t display_init( const display_pins_t * pins )
{
    ( void )pins;
    return HAL_STATUS_OK;
}

hal_status_t display_on( void )
{
    return HAL_STATUS_OK;
}

void text_init(
    text_widget_t * widgets,
    size_t count,
    uint16_t page_bg
)
{
    ( void )widgets;
    ( void )count;
    ( void )page_bg;
}

void text_poll(
    text_widget_t * widgets,
    size_t count
)
{
    ( void )widgets;
    ( void )count;
}

void dial_init(
    dial_widget_t * d,
    const dial_cfg_t * cfg,
    uint32_t now_ms
)
{
    ( void )d;
    ( void )cfg;
    ( void )now_ms;
}

void dial_poll(
    dial_widget_t * d,
    uint32_t now_ms,
    bool has_value,
    int32_t value
)
{
    ( void )d;
    ( void )now_ms;
    ( void )has_value;
    ( void )value;
}

/* Whether the needle has reached the value it was last given. */
static bool fake_dial_settled;

bool dial_settled( const dial_widget_t * d )
{
    ( void )d;
    return fake_dial_settled;
}

static uint32_t now;

static void tick( uint32_t delta_ms )
{
    now += delta_ms;
    gauge_poll( now );
}

/* Latch an edge at the simulated time; tick() lets gauge.c consume it. */
static void push( bool level )
{
    push_edge.level        = level;
    push_edge.timestamp_ms = now;
    push_edge.pending      = true;
}

static void release( void )
{
    push( false );
    tick( 1 );
    tick( 35 );
}

/* A turn, and the loop pass that sees it. */
static void turn( int32_t clicks )
{
    fake_turn( clicks );
    tick( 20 );
}

static void tap( void )
{
    push( true );
    tick( 1 );
    tick( 35 );
    release();
}

/* REQ INP-004 */
static void test_brief_press_below_debounce_does_nothing( void )
{
    push( true );
    tick( 5 ); /* too brief to debounce */
    push( false );
    tick( 5 );
    CHECK( !clear_started );
}

/* REQ CLR-003 */
static void test_release_before_threshold_cancels( void )
{
    push( true );
    tick( 1 );   /* press observed */
    tick( 35 );  /* past debounce: a press, not yet a hold */
    tick( 500 ); /* still short of the 2 s hold */
    push( false );
    tick( 1 );    /* released early: back to idle, no clear */
    tick( 2000 ); /* long after, still idle */
    CHECK( !clear_started );
}

/* REQ CLR-001 */
/* Page 2 holds trouble codes: a long push clears there and saves nothing. */
static void test_hold_past_threshold_triggers_clear( void )
{
    page_writes  = 0u;
    theme_writes = 0u;
    push( true );
    tick( 1 );
    tick( 35 );   /* undecided: a tap or a hold */
    tick( 1965 ); /* past the tap window it became a hold, and 2 s is up */
    tick( 1 );    /* the poll after: the clear starts */
    CHECK( clear_started );
    CHECK_EQ( page_writes, 0u );
    CHECK_EQ( theme_writes, 0u );
}

static void test_held_switch_does_not_retrigger_while_clearing( void )
{
    /* Continues from the trigger above: the switch is still held. */
    clear_started     = false;
    last_selected_idx = 999u;
    turn( 1 ); /* turning during a clear is dropped */
    CHECK_EQ( last_selected_idx, 999u );
    clear_result = ECU_CLEAR_DONE;
    tick( 1 ); /* clear finishes: shows the result, switch still held */
    tick( 1 ); /* held indefinitely: must not fire a second clear */
    CHECK( !clear_started );
}

static void test_dismissing_the_result_does_not_retrigger( void )
{
    /* Still held from the previous phase; release, then a fresh press
     * dismisses the result screen rather than starting a new clear. */
    release();
    turn( 1 ); /* the result is still up: dropped */
    CHECK_EQ( last_selected_idx, 999u );
    push( true );
    tick( 1 );  /* a fresh press starts */
    tick( 35 ); /* past debounce: dismisses the result, not a new clear */
    CHECK( !clear_started );
    release();
    tick( 20 );
    CHECK_EQ( last_selected_idx, 999u ); /* nothing was saved up */
}

/* Selection restore runs only on the first poll, so this test runs first. */
static void test_restores_saved_selection_on_first_poll( void )
{
    tick( 1 ); /* triggers restore_selected_idx */
    CHECK_EQ( last_selected_idx, 2 );
}

/* REQ INP-001 */
/* The pages are 0, 1, 2 and then the info page, which selects nothing. This
 * starts on page 2 and ends on page 0. */
static void test_turning_goes_round_the_pages_both_ways( void )
{
    page_writes       = 0u;
    last_selected_idx = 999u;
    turn( 1 ); /* 2 -> info */
    CHECK_EQ( last_selected_idx, 999u );
    turn( 1 ); /* info -> 0 */
    CHECK_EQ( last_selected_idx, 0u );
    turn( -1 ); /* 0 -> info */
    CHECK_EQ( last_selected_idx, 0u );
    turn( -1 ); /* info -> 2 */
    CHECK_EQ( last_selected_idx, 2u );
    turn( -1 );
    CHECK_EQ( last_selected_idx, 1u );
    turn( -1 );
    CHECK_EQ( last_selected_idx, 0u );
    CHECK_EQ( page_writes, 0u ); /* browsing writes no flash */
}

/* Clicks that pile up between two polls move once, to where they end. */
static void test_several_clicks_select_only_the_last_page( void )
{
    selects = 0u;
    turn( 2 ); /* 0 -> 2 */
    CHECK_EQ( last_selected_idx, 2u );
    CHECK_EQ( selects, 1u );
    turn( 4 ); /* a whole round: nowhere to go */
    CHECK_EQ( selects, 1u );
    turn( -10 ); /* two rounds and two pages back: 2 -> 0 */
    CHECK_EQ( last_selected_idx, 0u );
    CHECK_EQ( selects, 2u );
}

static void test_part_of_a_click_does_not_move( void )
{
    selects          = 0u;
    fake_qdec_counts = 3;
    tick( 20 );
    CHECK_EQ( selects, 0u );
    fake_qdec_counts = -3;
    tick( 20 );
    CHECK_EQ( selects, 0u );
}

/* REQ SAV-001 */
/* On page 0. A long push saves at 2 s, not before, and does not move. */
static void test_a_long_push_saves_the_page_and_theme( void )
{
    page_writes       = 0u;
    theme_writes      = 0u;
    last_selected_idx = 999u;
    push( true );
    tick( 1 );
    tick( 35 );
    tick( 1900 ); /* short of 2 s */
    CHECK_EQ( page_writes, 0u );
    tick( 100 ); /* crosses it */
    CHECK_EQ( page_writes, 1u );
    CHECK_EQ( nvm_saved_page, 0u );
    CHECK_EQ( theme_writes, 1u );
    tick( 5000 ); /* still held: once only */
    CHECK_EQ( page_writes, 1u );
    release();
    CHECK_EQ( last_selected_idx, 999u );

    push( true );
    tick( 1 );
    tick( 35 );
    tick( 2100 );
    tick( 1 ); /* one event a pass: the hold, then the long push */
    CHECK_EQ( page_writes, 1u ); /* the same page again: no write */
    release();
}

/* REQ INP-003 */
static void test_a_release_before_two_seconds_saves_nothing( void )
{
    turn( 1 ); /* page 1, not the stored one */
    page_writes = 0u;
    push( true );
    tick( 1 );
    tick( 35 );
    tick( 1500 );
    release();
    tick( 2000 );
    CHECK_EQ( page_writes, 0u );
}

/* REQ INP-005 */
/* A turn while the knob is pushed is dropped, not kept for later, and the
 * long push still acts on the page it began on. */
static void test_turns_while_pushed_are_dropped( void )
{
    page_writes       = 0u;
    last_selected_idx = 999u;
    push( true );
    fake_turn( 1 ); /* read in the same pass as the press */
    tick( 1 );
    tick( 35 );
    turn( 1 );
    tick( 2000 );
    tick( 1 );
    CHECK_EQ( last_selected_idx, 999u );
    CHECK_EQ( page_writes, 1u );
    CHECK_EQ( nvm_saved_page, 1u );
    release();
    tick( 20 );
    CHECK_EQ( last_selected_idx, 999u );
}

static void test_the_info_page_saves_the_theme_alone( void )
{
    /* Reached through page 2, so the page last selected is not the stored
     * one and saving it would show. */
    turn( 1 ); /* 1 -> 2 */
    turn( 1 ); /* 2 -> info */
    tap();     /* a theme that is not the stored one */
    page_writes  = 0u;
    theme_writes = 0u;
    push( true );
    tick( 1 );
    tick( 35 );
    tick( 2100 );
    tick( 1 );
    CHECK_EQ( theme_writes, 1u );
    CHECK_EQ( page_writes, 0u );
    release();
}

/* REQ SAV-003 */
/* The profile assumed at power-on came from the saved key (the fake store
 * returns 2 for every key). A different ECU answering during a long push
 * replaces the pages and goes back to the first. The push began on a page
 * that is gone, so it does nothing. */
static void test_a_different_ecu_drops_a_long_push( void )
{
    CHECK_EQ( assumed_with, 2u );
    turn( 2 ); /* info -> 0 -> 1 */
    tap();     /* a theme that is not the stored one */
    theme_writes      = 0u;
    last_selected_idx = 999u;
    push( true );
    tick( 1 );
    tick( 35 );
    tick( 600 );
    fake_rom_id = 0x013272u; /* a 92 NA, not the assumed profile */
    tick( 1 );
    CHECK_EQ( last_selected_idx, 0u );
    tick( 2000 );
    tick( 1 );
    CHECK_EQ( theme_writes, 0u );
    release();
}

int main( void )
{
    static const display_pins_t pins = { 0 };

    nvm_load_ok    = true;
    nvm_load_value = 2u; /* valid: ecu_param_count() == 3 */

    ( void )gauge_init( &pins, PUSH_ID, &fake_knob );

    test_restores_saved_selection_on_first_poll();
    test_brief_press_below_debounce_does_nothing();
    test_release_before_threshold_cancels();
    test_hold_past_threshold_triggers_clear();
    test_held_switch_does_not_retrigger_while_clearing();
    test_dismissing_the_result_does_not_retrigger();
    test_turning_goes_round_the_pages_both_ways();
    test_several_clicks_select_only_the_last_page();
    test_part_of_a_click_does_not_move();
    test_a_long_push_saves_the_page_and_theme();
    test_a_release_before_two_seconds_saves_nothing();
    test_turns_while_pushed_are_dropped();
    test_the_info_page_saves_the_theme_alone();
    test_a_different_ecu_drops_a_long_push();

    return MT_RESULT();
}
