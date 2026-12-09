/* A fake of hal/hal_qdec.h for tests that run the gauge: counts pile up
 * until they are taken, as in the chip's decoder. It does not model bounce
 * or a decoder missing counts; a test adds whatever counts it means.
 *
 * Include in exactly one source file of a test program: it defines the HAL
 * functions the program links against. */
#ifndef FAKE_QDEC_H
#define FAKE_QDEC_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/encoder/encoder.h"

#define FAKE_COUNTS_PER_CLICK ( 4 )

static int32_t fake_qdec_counts;
static hal_status_t fake_qdec_open_result = HAL_STATUS_OK;

/* The knob every test fits. */
static const encoder_cfg_t fake_knob = { 0u, 4u, false };

hal_status_t hal_qdec_open( hal_qdec_id_t id )
{
    ( void )id;
    fake_qdec_counts = 0;
    return fake_qdec_open_result;
}

hal_status_t hal_qdec_take(
    hal_qdec_id_t id,
    int32_t * counts
)
{
    ( void )id;
    *counts          = fake_qdec_counts;
    fake_qdec_counts = 0;
    return HAL_STATUS_OK;
}

/* Positive clicks are to the right. */
static inline void fake_turn( int32_t clicks )
{
    fake_qdec_counts += clicks * FAKE_COUNTS_PER_CLICK;
}

#endif /* FAKE_QDEC_H */
