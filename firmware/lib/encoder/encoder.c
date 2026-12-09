#include "lib/encoder/encoder.h"

#include <stddef.h>

/* A knob with click stops rests on one, so part of a click still pending
 * after this long without movement means a count was missed. Dropping it
 * puts the count back in step with the click stops. */
#define STILL_MS ( 500u )

static encoder_cfg_t knob;
static bool opened;
static int32_t pending; /* counts short of a whole click */

static int32_t take_counts( void )
{
    int32_t counts = 0;

    if ( opened )
    {
        /* A failed read reports zero counts, so there is nothing to add. */
        ( void )hal_qdec_take( knob.qdec, &counts );
    }
    return knob.reversed ? -counts : counts;
}

hal_status_t encoder_open( const encoder_cfg_t * cfg )
{
    hal_status_t status = HAL_ERR_INVALID;

    opened  = false;
    pending = 0;
    if ( ( cfg != NULL ) && ( cfg->counts_per_click > 0u ) )
    {
        knob   = *cfg;
        status = hal_qdec_open( knob.qdec );
        opened = ( status == HAL_STATUS_OK );
    }
    return status;
}

int32_t encoder_take_clicks( uint32_t now_ms )
{
    static uint32_t moved_at; /* only this function reads it */
    int32_t counts = take_counts();
    int32_t clicks = 0;

    if ( ( now_ms - moved_at ) >= STILL_MS )
    {
        pending = 0;
    }
    if ( counts != 0 )
    {
        int32_t per_click = ( int32_t )knob.counts_per_click;

        moved_at = now_ms;
        pending += counts;
        /* Division truncates toward zero, in both directions. */
        clicks = pending / per_click;
        pending -= clicks * per_click;
    }
    return clicks;
}

void encoder_discard( void )
{
    ( void )take_counts();
    pending = 0;
}
