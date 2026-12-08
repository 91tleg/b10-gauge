/* Fake HAL calls for the display driver tests. It records every transfer, the
 * commands, the waits between them and how the bus was opened. It cannot tell
 * whether a panel would accept them. Include it from one file per test. */
#ifndef FAKE_PANEL_HAL_H
#define FAKE_PANEL_HAL_H

#include <stdbool.h>
#include <stddef.h>

#include "lib/display/display.h"

#define BACKLIGHT_ID ( 9u )

#define CS_ID       ( 1u )
#define DC_ID       ( 2u )
#define CMD_LOG_MAX ( 512u )
#define XFER_MAX    ( 1024u )

/* Every transfer: with DC high or low, its length and its first bytes. */
typedef struct
{
    bool data;
    size_t len;
    uint8_t first[8];
    uint8_t last[2];
} xfer_t;

static xfer_t xfers[XFER_MAX];
static unsigned xfer_count;
static unsigned cs_selects;
static uint32_t opened_hz;
static bool dc_level;
static uint8_t cmd_log[CMD_LOG_MAX];
static unsigned cmd_count;
/* The time waited after each logged command, before the next one. */
static uint32_t waited_ms[CMD_LOG_MAX];
static unsigned backlight_opens;
static unsigned backlight_writes;
static bool backlight_level;

hal_status_t hal_gpio_open(
    hal_gpio_id_t id,
    hal_gpio_mode_t mode
)
{
    ( void )mode;
    if ( id == BACKLIGHT_ID )
    {
        backlight_opens++;
    }
    return HAL_STATUS_OK;
}

void hal_gpio_write(
    hal_gpio_id_t id,
    bool asserted
)
{
    if ( id == DC_ID )
    {
        dc_level = asserted;
    }
    if ( ( id == CS_ID ) && !asserted )
    {
        cs_selects++; /* active low: written low means selected */
    }
    if ( id == BACKLIGHT_ID )
    {
        backlight_writes++;
        backlight_level = asserted;
    }
}

hal_status_t hal_spi_open(
    hal_spi_id_t id,
    const hal_spi_cfg_t * cfg
)
{
    ( void )id;
    opened_hz = cfg->freq_hz;
    return HAL_STATUS_OK;
}

hal_status_t hal_spi_transfer(
    hal_spi_id_t id,
    const uint8_t * tx,
    uint8_t * rx,
    size_t len
)
{
    ( void )id;
    ( void )rx;
    if ( xfer_count < XFER_MAX )
    {
        xfer_t * x = &xfers[xfer_count];

        x->data = dc_level;
        x->len  = len;
        for ( size_t i = 0u; ( i < 8u ) && ( i < len ); i++ )
        {
            x->first[i] = tx[i];
        }
        if ( len >= 2u )
        {
            x->last[0] = tx[len - 2u];
            x->last[1] = tx[len - 1u];
        }
        xfer_count++;
    }
    /* A command is a transfer with DC low. */
    if ( !dc_level && ( len > 0u ) && ( cmd_count < CMD_LOG_MAX ) )
    {
        cmd_log[cmd_count]   = tx[0];
        waited_ms[cmd_count] = 0u;
        cmd_count++;
    }
    return HAL_STATUS_OK;
}

void hal_delay_ms( uint32_t ms )
{
    if ( cmd_count > 0u )
    {
        waited_ms[cmd_count - 1u] += ms;
    }
}

static void forget_wire( void )
{
    xfer_count = 0u;
    cs_selects = 0u;
}

static display_pins_t pins_with( bool has_backlight )
{
    display_pins_t p = {
        .spi           = 0u,
        .cs            = 1u,
        .dc            = 2u,
        .reset         = 3u,
        .backlight     = BACKLIGHT_ID,
        .has_backlight = has_backlight
    };

    return p;
}

#endif /* FAKE_PANEL_HAL_H */
