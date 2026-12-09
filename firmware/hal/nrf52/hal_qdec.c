/* Decoders come from the board's /zephyr,user hal-qdecs property. Each must
 * set steps to 360: the driver then reports one degree per count, so no
 * rounding is involved. It reports the movement since the last fetch. */
#include "hal/hal_qdec.h"

#include <stddef.h>

#include <zephyr/devicetree.h>
#include <zephyr/drivers/sensor.h>
#include <zephyr/sys/util.h>

#define USER_NODE          DT_PATH( zephyr_user )
#define HAL_QDEC_COUNT     DT_PROP_LEN( USER_NODE, hal_qdecs )
#define QDEC_NODE( idx )   DT_PHANDLE_BY_IDX( USER_NODE, hal_qdecs, idx )
#define QDEC_DEV( idx, _ ) DEVICE_DT_GET( QDEC_NODE( idx ) )
#define QDEC_CHECK( idx, _ )                                                   \
    BUILD_ASSERT( DT_PROP( QDEC_NODE( idx ), steps ) == 360 )

static const struct device * const qdecs[] = {
    LISTIFY( HAL_QDEC_COUNT, QDEC_DEV, (, ) )
};

LISTIFY(
    HAL_QDEC_COUNT,
    QDEC_CHECK,
    ( ; )
);

hal_status_t hal_qdec_open( hal_qdec_id_t id )
{
    hal_status_t status = HAL_ERR_INVALID;

    if ( id < HAL_QDEC_COUNT )
    {
        int32_t discarded;

        status = device_is_ready( qdecs[id] ) ? hal_qdec_take( id, &discarded )
                                              : HAL_ERR_IO;
    }
    return status;
}

hal_status_t hal_qdec_take(
    hal_qdec_id_t id,
    int32_t * counts
)
{
    hal_status_t status = HAL_ERR_INVALID;

    if ( counts != NULL )
    {
        *counts = 0;
        if ( id < HAL_QDEC_COUNT )
        {
            struct sensor_value value;

            status = HAL_ERR_IO;
            if ( ( sensor_sample_fetch( qdecs[id] ) == 0 )
                 && ( sensor_channel_get(
                          qdecs[id], SENSOR_CHAN_ROTATION, &value
                      )
                      == 0 ) )
            {
                *counts = value.val1;
                status  = HAL_STATUS_OK;
            }
        }
    }
    return status;
}
