#include "app/gauge_input.h"

#include "hal/hal_log.h"

/* Mechanical switch settle time: a press/release edge must be stable
 * this long before it counts. */
#define DEBOUNCE_MS ( 30u )

/* Released within this long is a tap; held longer, it is the start of a
 * long press. */
#define PUSH_TAP_MS ( 500u )

/* Saving and clearing both require a press this long. */
#define PUSH_LONG_MS ( 2000u )

/* The latest edge of a button. An edge is stamped with the time it happened,
 * not the time of the poll that noticed it, so a slow loop still measures how
 * long the button was down. A press whose release is already waiting is
 * kept apart: it is told to the gestures first, and its release one poll
 * later, so each is seen in order. */
typedef struct
{
    hal_gpio_id_t id;
    bool level;
    uint32_t stable_since;
    bool release_waiting;
    uint32_t release_at;
    bool aside; /* an edge read early and kept for the next poll */
    bool aside_level;
    uint32_t aside_at;
} button_t;

static button_t button;

typedef enum
{
    PUSH_IDLE,
    PUSH_PRESSED, /* down, not yet a tap or a hold */
    PUSH_HOLDING,
    PUSH_QUIET,       /* the long press has been reported */
    PUSH_WAIT_RELEASE /* a press was handed back: it ends when released */
} push_state_t;

static push_state_t push_state = PUSH_IDLE;

/* The next edge: one that was set aside, else the HAL's. */
static bool read_edge(
    button_t * b,
    bool * level,
    uint32_t * at
)
{
    bool had = true;

    if ( b->aside )
    {
        *level   = b->aside_level;
        *at      = b->aside_at;
        b->aside = false;
    }
    else
    {
        had = hal_gpio_take_edge( b->id, level, at );
    }
    return had;
}

static void deliver_release( button_t * b )
{
    b->level           = false;
    b->stable_since    = b->release_at;
    b->release_waiting = false;
}

/* A release that was read earlier is told now, after a look for anything
 * newer, all of it, because a hold decision must never see a press that has
 * in fact ended. If the contact closed again within the debounce time, that
 * release was a bounce and never counts, and whatever release follows the
 * bounce takes its place. A press after a longer gap is a new one, set aside
 * for the next poll so the release is seen first. */
static void settle_deferred_release( button_t * b )
{
    bool done = false;

    while ( !done )
    {
        bool level;
        uint32_t at;

        if ( !hal_gpio_take_edge( b->id, &level, &at ) )
        {
            deliver_release( b );
            done = true;
        }
        else if ( !level )
        {
            b->release_at = at; /* a later release replaces it */
        }
        else if ( ( at - b->release_at ) >= DEBOUNCE_MS )
        {
            deliver_release( b );
            b->aside       = true;
            b->aside_level = true;
            b->aside_at    = at;
            done           = true;
        }
        else
        {
            /* The contact closed again: the release was a bounce. The press
             * goes on until the release that follows it, if there is one
             * already. */
            bool next_level;
            uint32_t next_at;

            if ( hal_gpio_take_edge( b->id, &next_level, &next_at )
                 && !next_level )
            {
                b->release_at = next_at;
            }
            else
            {
                b->release_waiting = false;
                done               = true;
            }
        }
    }
}

/* A press that let go before the debounce time is contact noise, however
 * late the loop gets to look at it. Both edges carry their own times, so the
 * pulse is measured by them and not by when they were noticed. */
static void poll_button( button_t * b )
{
    uint32_t edge_at;
    bool level;

    if ( b->release_waiting )
    {
        settle_deferred_release( b );
    }
    else if ( read_edge( b, &level, &edge_at ) )
    {
        uint32_t next_at;
        bool next_level;

        if ( !level )
        {
            b->level        = false;
            b->stable_since = edge_at;
        }
        else if ( hal_gpio_take_edge( b->id, &next_level, &next_at ) )
        {
            if ( next_level )
            {
                /* Another press already: the latest one counts. */
                b->level        = true;
                b->stable_since = next_at;
            }
            else if ( ( next_at - edge_at ) < DEBOUNCE_MS )
            {
                /* Pressed and let go within the debounce time: noise. */
                b->level        = false;
                b->stable_since = next_at;
            }
            else
            {
                b->level           = true;
                b->stable_since    = edge_at;
                b->release_waiting = true;
                b->release_at      = next_at;
            }
        }
        else
        {
            b->level        = true;
            b->stable_since = edge_at;
        }
    }
    else
    {
        /* No new edge. */
    }
}

static bool settled(
    const button_t * b,
    uint32_t now_ms
)
{
    return ( now_ms - b->stable_since ) >= DEBOUNCE_MS;
}

/* How long the button has been down since start_ms. When its release has
 * already been read but is told one poll later, the press ended at the
 * release, not now: a hold decision must not count the time after it. */
static uint32_t held_for(
    const button_t * b,
    uint32_t start_ms,
    uint32_t now_ms
)
{
    return ( b->release_waiting ? b->release_at : now_ms ) - start_ms;
}

void gauge_input_init( hal_gpio_id_t push_btn )
{
    button.id = push_btn;
    ( void )hal_gpio_open( button.id, HAL_GPIO_INPUT );
    if ( hal_gpio_watch( button.id ) != HAL_STATUS_OK )
    {
        hal_log_write( "knob switch watch failed" );
    }
}

void gauge_input_poll( void )
{
    poll_button( &button );
}

push_event_t gauge_input_push( uint32_t now_ms )
{
    /* When the current press began; only this function reads it. */
    static uint32_t hold_start;
    push_event_t event = PUSH_EVENT_NONE;

    switch ( push_state )
    {
        case PUSH_IDLE:
            if ( button.level && settled( &button, now_ms ) )
            {
                hold_start = button.stable_since;
                push_state = PUSH_PRESSED;
                event      = PUSH_EVENT_PRESS;
            }
            break;

        case PUSH_PRESSED:
            if ( !button.level && settled( &button, now_ms ) )
            {
                /* The release edge's own time says how long it was down,
                 * even if the loop was slow to notice it. Too long for a tap
                 * is still reported, so the caller learns the press ended. */
                event = ( ( button.stable_since - hold_start ) < PUSH_TAP_MS )
                            ? PUSH_EVENT_TAP
                            : PUSH_EVENT_ABORT;
                push_state = PUSH_IDLE;
            }
            else if ( button.level
                      && ( held_for( &button, hold_start, now_ms )
                           >= PUSH_TAP_MS ) )
            {
                push_state = PUSH_HOLDING;
                event      = PUSH_EVENT_HOLD;
            }
            else
            {
                /* Undecided: a tap or the start of a hold. */
            }
            break;

        case PUSH_HOLDING:
            if ( !button.level && settled( &button, now_ms ) )
            {
                push_state = PUSH_IDLE; /* let go too early */
                event      = PUSH_EVENT_ABORT;
            }
            else if ( button.level
                      && ( held_for( &button, hold_start, now_ms )
                           >= PUSH_LONG_MS ) )
            {
                push_state = PUSH_QUIET;
                event      = PUSH_EVENT_LONG;
            }
            else
            {
                /* Continue waiting for the hold threshold. */
            }
            break;

        case PUSH_WAIT_RELEASE:
            if ( !button.level && settled( &button, now_ms ) )
            {
                push_state = PUSH_IDLE;
            }
            break;

        case PUSH_QUIET:
        default:
            break;
    }
    return event;
}

void gauge_input_push_reset( void )
{
    /* A press still down belongs to whatever ended the last gesture, so it
     * is not a new tap or hold. */
    push_state = button.level ? PUSH_WAIT_RELEASE : PUSH_IDLE;
}

bool gauge_input_push_down( void )
{
    return button.level;
}

bool gauge_input_push_settled( uint32_t now_ms )
{
    return settled( &button, now_ms );
}
