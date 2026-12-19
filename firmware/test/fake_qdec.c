#include "test/fake_qdec.h"

int32_t fake_qdec_counts;
hal_status_t fake_qdec_open_result = HAL_STATUS_OK;

const encoder_cfg_t fake_knob = { 0u, 4u, false };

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

void fake_turn( int32_t clicks )
{
    fake_qdec_counts += clicks * FAKE_COUNTS_PER_CLICK;
}
