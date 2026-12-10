/* Test the push gestures on their own: only the GPIO edges are faked, so
 * there is no display, ECU or NVM here. */
#include "gauge_input.h"
#include "hal_gpio.h"
#include "hal_log.h"
#include "minitest.h"

#define PUSH_ID ( ( hal_gpio_id_t )1u )

/* The same latch as the real HAL (hal_gpio.c): the latest edge, and the
 * latest press kept apart, so the press is reported first and then the
 * release after it. Repeated presses and releases between two polls
 * collapse to the latest press and the latest edge. */
typedef struct
{
    bool level;
    bool pending;
    bool press_pending;
    uint32_t at;
    uint32_t press_at;
} latch_t;

static latch_t edges;
static uint32_t now;

hal_status_t hal_gpio_open(
    hal_gpio_id_t id,
    hal_gpio_mode_t mode
)
{
    ( void )id;
    ( void )mode;
    return HAL_STATUS_OK;
}

hal_status_t hal_gpio_watch( hal_gpio_id_t id )
{
    ( void )id;
    return HAL_STATUS_OK;
}

void hal_log_write( const char * text )
{
    ( void )text;
}

bool hal_gpio_take_edge(
    hal_gpio_id_t id,
    bool * level,
    uint32_t * timestamp_ms
)
{
    latch_t * l = &edges;
    bool had    = false;

    ( void )id;
    if ( l->press_pending )
    {
        *level           = true;
        *timestamp_ms    = l->press_at;
        l->press_pending = false;
        had              = true;
        if ( l->level )
        {
            l->pending = false;
        }
    }
    else if ( l->pending )
    {
        *level        = l->level;
        *timestamp_ms = l->at;
        l->pending    = false;
        had           = true;
    }
    return had;
}

/* An edge as the interrupt handler latches it. */
static void push_edge(
    bool level,
    uint32_t at
)
{
    edges.level   = level;
    edges.at      = at;
    edges.pending = true;
    if ( level )
    {
        edges.press_pending = true;
        edges.press_at      = at;
    }
}

static void set_push( bool level )
{
    push_edge( level, now );
}

/* One loop pass: read the edges, then ask what happened. */
static push_event_t ev;

static void pass( uint32_t delta_ms )
{
    now += delta_ms;
    gauge_input_poll();
    ev = gauge_input_push( now );
}

/* REQ INP-002 */
static void test_tap( void )
{
    set_push( true );
    pass( 40 );
    CHECK_EQ( ev, PUSH_EVENT_PRESS );
    set_push( false );
    pass( 1 );
    CHECK_EQ( ev, PUSH_EVENT_NONE ); /* release not settled */
    pass( 40 );
    CHECK_EQ( ev, PUSH_EVENT_TAP );
}

static void test_hold_then_abort( void )
{
    set_push( true );
    pass( 40 ); /* press */
    pass( 500 );
    CHECK_EQ( ev, PUSH_EVENT_HOLD );
    set_push( false );
    pass( 1 );
    CHECK_EQ( ev, PUSH_EVENT_NONE ); /* release not settled */
    pass( 40 );
    CHECK_EQ( ev, PUSH_EVENT_ABORT );
}

/* REQ INP-003 */
static void test_long_push_then_quiet( void )
{
    set_push( true );
    pass( 40 );
    pass( 500 ); /* HOLD */
    pass( 1400 );
    CHECK_EQ( ev, PUSH_EVENT_NONE ); /* 1.94 s: not yet */
    pass( 100 );
    CHECK_EQ( ev, PUSH_EVENT_LONG );
    pass( 3000 );
    CHECK_EQ( ev, PUSH_EVENT_NONE ); /* quiet until reset */
    CHECK( gauge_input_push_down() );
    CHECK( gauge_input_push_settled( now ) );

    set_push( false );
    pass( 1 );
    CHECK( !gauge_input_push_down() );
    gauge_input_push_reset();
    set_push( true );
    pass( 40 );
    CHECK_EQ( ev, PUSH_EVENT_PRESS ); /* listening again */
    set_push( false );
    pass( 1 );
    pass( 40 );
}

static void test_reset_while_held_swallows_that_press( void )
{
    /* Held to the long push, then reset while still down, as saving and
     * dismissing a result do. The rest of that press must do nothing. */
    set_push( true );
    pass( 40 );
    pass( 500 );
    pass( 1500 );
    CHECK_EQ( ev, PUSH_EVENT_LONG );
    gauge_input_push_reset();
    pass( 100 );
    CHECK_EQ( ev, PUSH_EVENT_NONE ); /* not a new PRESS */

    set_push( false );
    pass( 1 );
    pass( 40 );
    CHECK_EQ( ev, PUSH_EVENT_NONE ); /* and no TAP on release */

    set_push( true );
    pass( 40 );
    CHECK_EQ( ev, PUSH_EVENT_PRESS ); /* a fresh press works */
    set_push( false );
    pass( 1 );
    pass( 40 );
    CHECK_EQ( ev, PUSH_EVENT_TAP );
}

/* Contact bounce on the release of a held switch must not end the hold. */
static void test_release_bounce_does_not_abort_a_hold( void )
{
    set_push( true );
    pass( 40 );
    pass( 500 );
    CHECK_EQ( ev, PUSH_EVENT_HOLD );
    set_push( false ); /* the contact opens for a moment... */
    pass( 2 );
    CHECK_EQ( ev, PUSH_EVENT_NONE );
    set_push( true ); /* ...and closes again */
    pass( 2 );
    CHECK_EQ( ev, PUSH_EVENT_NONE );
    pass( 1500 );
    CHECK_EQ( ev, PUSH_EVENT_LONG ); /* the press carried on */
    gauge_input_push_reset();
    set_push( false );
    pass( 1 );
    pass( 40 );
}

/* REQ INP-004 */
/* The same bounce during a short press must not turn it into a tap. */
static void test_release_bounce_does_not_tap_early( void )
{
    set_push( true );
    pass( 40 );
    CHECK_EQ( ev, PUSH_EVENT_PRESS );
    set_push( false );
    pass( 2 );
    set_push( true );
    pass( 2 );
    CHECK_EQ( ev, PUSH_EVENT_NONE ); /* still one press */
    pass( 100 );
    CHECK_EQ( ev, PUSH_EVENT_NONE );
    set_push( false );
    pass( 1 );
    pass( 40 );
    CHECK_EQ( ev, PUSH_EVENT_TAP ); /* the real release */
}

/* REQ INP-004 */
/* A 2 ms pulse that the loop only gets to after 100 ms is still a 2 ms
 * pulse: the edges carry their own times. */
static void test_a_late_glitch_is_not_a_press( void )
{
    uint32_t t = now;

    push_edge( true, t );
    push_edge( false, t + 2u );
    pass( 100 );
    CHECK_EQ( ev, PUSH_EVENT_NONE );
    pass( 100 );
    CHECK_EQ( ev, PUSH_EVENT_NONE );
    CHECK( !gauge_input_push_down() );
}

/* A real short press, 50 ms, also reaching a slow loop late, still counts. */
static void test_a_late_real_tap_still_counts( void )
{
    uint32_t t = now;

    push_edge( true, t );
    push_edge( false, t + 50u );
    pass( 200 );
    CHECK_EQ( ev, PUSH_EVENT_PRESS );
    pass( 1 );
    CHECK_EQ( ev, PUSH_EVENT_TAP );
}

/* The loop stalled across both the tap window and the release. The press was
 * never seen as a hold, but its end must still be reported. */
static void test_a_late_release_past_the_tap_window_still_ends( void )
{
    uint32_t t = now;

    set_push( true );
    pass( 40 );
    CHECK_EQ( ev, PUSH_EVENT_PRESS );
    push_edge( false, t + 800u );
    now = t + 900u;
    pass( 0 );
    CHECK_EQ( ev, PUSH_EVENT_ABORT );
}

/* A release that was already read, and is only told one poll later, ends the
 * press where it happened. A slow loop must not count the time after it as
 * still held: that would start a hold the user never made. */
static void test_a_deferred_release_does_not_start_a_hold( void )
{
    uint32_t t = now;

    set_push( true );
    pass( 40 );
    CHECK_EQ( ev, PUSH_EVENT_PRESS );
    /* A bounce, then the real release 200 ms in, all before the next poll. */
    push_edge( false, t + 100u );
    push_edge( true, t + 110u );
    push_edge( false, t + 200u );
    now = t + 700u; /* the loop stalled past the 500 ms tap time */
    pass( 0 );
    CHECK_EQ( ev, PUSH_EVENT_NONE ); /* not a hold */
    pass( 1 );
    CHECK_EQ( ev, PUSH_EVENT_TAP ); /* it was a 200 ms tap */
}

static void test_a_deferred_release_does_not_start_a_long_push( void )
{
    uint32_t t = now;

    set_push( true );
    pass( 40 );
    pass( 500 );
    CHECK_EQ( ev, PUSH_EVENT_HOLD );
    push_edge( false, t + 700u );
    push_edge( true, t + 710u );
    push_edge( false, t + 1000u );
    now = t + 2500u; /* past the 2 s time */
    pass( 0 );
    CHECK_EQ( ev, PUSH_EVENT_NONE ); /* nothing saved or cleared */
    pass( 1 );
    CHECK_EQ( ev, PUSH_EVENT_ABORT );
}

/* Repeated edges between two polls collapse as in the real HAL: a press, a
 * bounce and another press read as one press, timed from the latest. */
static void test_repeated_presses_collapse_to_one( void )
{
    uint32_t t = now;

    push_edge( true, t );
    push_edge( false, t + 5u );
    push_edge( true, t + 10u );
    pass( 40 );
    CHECK_EQ( ev, PUSH_EVENT_PRESS );
    pass( 1 );
    CHECK_EQ( ev, PUSH_EVENT_NONE ); /* one press, not two */
    set_push( false );
    pass( 1 );
    pass( 40 );
    CHECK_EQ( ev, PUSH_EVENT_TAP );
}

/* A release that is only told one poll later must still be checked against
 * what came after it: here the contact closes again 11 ms after it opened,
 * between the poll that read the release and the poll that tells it. The
 * release never was, and the press carries on. */
static void test_a_bounce_after_a_deferred_release_is_not_a_release( void )
{
    uint32_t t = now;

    /* Down at 0, up at 50, both read by the poll at 60. */
    push_edge( true, t );
    push_edge( false, t + 50u );
    now = t + 60u;
    pass( 0 );
    CHECK_EQ( ev, PUSH_EVENT_PRESS );
    /* The contact bounces closed at 61 ms, before the next poll. */
    push_edge( true, t + 61u );
    now = t + 100u;
    pass( 0 );
    CHECK_EQ( ev, PUSH_EVENT_NONE ); /* no early tap */
    CHECK( gauge_input_push_down() );
    pass( 60 );
    CHECK_EQ( ev, PUSH_EVENT_NONE );

    /* The real release comes later and is a tap as usual. */
    set_push( false );
    pass( 1 );
    pass( 40 );
    CHECK_EQ( ev, PUSH_EVENT_TAP );
}

/* Pressed again after a gap longer than the debounce time, the release
 * before it was real: it is told first, and the new press after it. */
static void test_a_real_press_after_a_deferred_release_comes_second( void )
{
    uint32_t t = now;

    push_edge( true, t );
    push_edge( false, t + 50u );
    now = t + 60u;
    pass( 0 );
    CHECK_EQ( ev, PUSH_EVENT_PRESS );
    push_edge( true, t + 120u ); /* 70 ms after the release */
    now = t + 130u;
    pass( 0 );
    CHECK_EQ( ev, PUSH_EVENT_TAP ); /* the first press ended */
    pass( 40 );
    CHECK_EQ( ev, PUSH_EVENT_PRESS ); /* then the new one began */
    set_push( false );
    pass( 1 );
    pass( 40 );
    CHECK_EQ( ev, PUSH_EVENT_TAP );
}

/* Both newer edges can already be waiting when a deferred release is told:
 * the contact closes again and then really opens. The release after the
 * bounce ends the press, so the time since must not count as held. */
static void test_a_bounce_and_its_release_do_not_start_a_long_push( void )
{
    uint32_t t = now;

    set_push( true );
    pass( 40 );
    pass( 500 );
    CHECK_EQ( ev, PUSH_EVENT_HOLD );
    /* A bounce closed at 1900 and the real release at 1950, read at 1960. */
    push_edge( true, t + 1900u );
    push_edge( false, t + 1950u );
    now = t + 1960u;
    pass( 0 );
    CHECK_EQ( ev, PUSH_EVENT_NONE );
    /* The contact closes again at 1961 and opens at 1980, before the poll
     * at 2010 that would tell the release at 1950. */
    push_edge( true, t + 1961u );
    push_edge( false, t + 1980u );
    now = t + 2010u;
    pass( 0 );
    CHECK( ev != PUSH_EVENT_LONG ); /* released before 2 s */
    CHECK_EQ( ev, PUSH_EVENT_ABORT );
}

int main( void )
{
    gauge_input_init( PUSH_ID );

    test_tap();
    test_hold_then_abort();
    test_long_push_then_quiet();
    test_reset_while_held_swallows_that_press();
    test_release_bounce_does_not_abort_a_hold();
    test_release_bounce_does_not_tap_early();
    test_a_late_glitch_is_not_a_press();
    test_a_late_real_tap_still_counts();
    test_a_late_release_past_the_tap_window_still_ends();
    test_a_deferred_release_does_not_start_a_hold();
    test_a_deferred_release_does_not_start_a_long_push();
    test_repeated_presses_collapse_to_one();
    test_a_bounce_after_a_deferred_release_is_not_a_release();
    test_a_real_press_after_a_deferred_release_comes_second();
    test_a_bounce_and_its_release_do_not_start_a_long_push();

    return MT_RESULT();
}
