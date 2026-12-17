/* A fake of hal/hal_qdec.h for tests that run the gauge: counts pile up
 * until they are taken, as in the chip's decoder. It does not model bounce
 * or a decoder missing counts; a test adds whatever counts it means. */
#ifndef FAKE_QDEC_H
#define FAKE_QDEC_H

#include <stdint.h>

#include "lib/encoder/encoder.h"

#define FAKE_COUNTS_PER_CLICK ( 4 )

extern int32_t fake_qdec_counts;
extern hal_status_t fake_qdec_open_result;

/* The knob every test fits. */
extern const encoder_cfg_t fake_knob;

/* Positive clicks are to the right. */
void fake_turn( int32_t clicks );

#endif /* FAKE_QDEC_H */
