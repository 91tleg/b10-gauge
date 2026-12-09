/* Quadrature decoders: the chip's own counter for the two outputs of a
 * rotary encoder. It counts every transition of A and B by itself, so
 * movement is not lost while the loop is busy. Ids index the decoders the
 * board declares. */
#ifndef HAL_QDEC_H
#define HAL_QDEC_H

#include <stdint.h>

#include "hal_status.h"

typedef uint8_t hal_qdec_id_t;

hal_status_t hal_qdec_open( hal_qdec_id_t id );

/* Signed counts since the previous call, or since open. The sign follows
 * which of A and B leads. A full cycle of A and B is four counts. On an
 * error counts is set to zero. Call at least once every 180 counts: the
 * STM32 backend cannot resolve more than that. */
hal_status_t hal_qdec_take(
    hal_qdec_id_t id,
    int32_t * counts
);

#endif /* HAL_QDEC_H */
