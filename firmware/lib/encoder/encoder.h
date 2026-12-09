/* The knob's rotary encoder, read through a quadrature decoder: it turns
 * counts into whole clicks. Its push switch is read as a button, in
 * app/gauge_input.c. */
#ifndef ENCODER_H
#define ENCODER_H

#include <stdbool.h>
#include <stdint.h>

#include "hal/hal_qdec.h"
#include "hal/hal_status.h"

typedef struct
{
    hal_qdec_id_t qdec;
    uint8_t counts_per_click;
    bool reversed; /* swaps which way is right */
} encoder_cfg_t;

/* Movement from before this call is not reported. */
hal_status_t encoder_open( const encoder_cfg_t * cfg );

/* Whole clicks since the last call, positive to the right. Part of a click
 * is kept for the next call, until the knob has been still for a while. */
int32_t encoder_take_clicks( uint32_t now_ms );

/* Forgets all movement up to now, including part of a click. */
void encoder_discard( void );

#endif /* ENCODER_H */
