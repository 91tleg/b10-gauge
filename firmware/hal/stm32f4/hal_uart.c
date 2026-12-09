/* UARTs come from the board's /zephyr,user hal-uarts property. The STM32F4's
 * divider takes any rate it can reach, so Zephyr's driver sets 1953 baud
 * itself. */
#include "hal/hal_uart.h"

#include <zephyr/devicetree.h>
#include <zephyr/drivers/uart.h>
#include <zephyr/sys/atomic.h>
#include <zephyr/sys/ring_buffer.h>

#if !defined( CONFIG_UART_INTERRUPT_DRIVEN )                                   \
    || !defined( CONFIG_UART_USE_RUNTIME_CONFIGURE )
#error                                                                         \
    "hal_uart needs CONFIG_UART_INTERRUPT_DRIVEN and CONFIG_UART_USE_RUNTIME_CONFIGURE"
#endif

#define USER_NODE           DT_PATH( zephyr_user )
#define HAL_UART_COUNT      DT_PROP_LEN( USER_NODE, hal_uarts )
#define UART_NODE( idx )    DT_PHANDLE_BY_IDX( USER_NODE, hal_uarts, idx )
#define UART_INIT( idx, _ ) { .dev = DEVICE_DT_GET( UART_NODE( idx ) ) }

/* The ring holds 2-byte entries: { byte, is_error }. The loop does not read
 * it during a full redraw of the face, which takes up to about 0.8 s. At the
 * ECU's 1953 baud that is about 140 bytes, so the ring needs well more than
 * that or the redraw drops bytes and counts as a receive error. */
#define RX_ENTRIES  ( 256u )
#define RX_BUF_SIZE ( RX_ENTRIES * 2u )
/* Holds several queued ECU requests; a write that does not fit whole is
 * refused, so a frame is never sent torn. */
#define TX_BUF_SIZE ( 64u )
/* The divider is 16 bits: below BAUD_MIN it would not fit on the faster of the
 * two peripheral buses (96 MHz / 65535). */
#define BAUD_MIN ( 1500u )
#define BAUD_MAX ( 1000000u )

struct uart_state
{
    const struct device * dev;
    struct ring_buf rx;
    uint8_t rx_storage[RX_BUF_SIZE];
    struct ring_buf tx;
    uint8_t tx_storage[TX_BUF_SIZE];
    atomic_t lost; /* set by the ISR when the ring was full */
};

static struct uart_state uarts[] = {
    LISTIFY( HAL_UART_COUNT, UART_INIT, (, ) )
};

static void rx_push(
    struct uart_state * u,
    uint8_t byte,
    bool is_error
)
{
    const uint8_t entry[2] = { byte, is_error ? 1u : 0u };

    if ( ring_buf_space_get( &u->rx ) >= sizeof( entry ) )
    {
        ( void )ring_buf_put( &u->rx, entry, sizeof( entry ) );
    }
    else
    {
        /* reported as an error, in hal_uart_read */
        ( void )atomic_set( &u->lost, 1 );
    }
}

/* Moves queued bytes into the driver. The claim is only released for the
 * bytes the driver accepted, so nothing is dropped when it takes fewer
 * than offered. */
static void tx_drain(
    const struct device * dev,
    struct uart_state * u
)
{
    uint8_t * data = NULL;
    uint32_t avail = ring_buf_get_claim( &u->tx, &data, TX_BUF_SIZE );
    int sent       = 0;

    if ( avail > 0u )
    {
        sent = uart_fifo_fill( dev, data, ( int )avail );
    }
    ( void )ring_buf_get_finish( &u->tx, ( sent > 0 ) ? ( uint32_t )sent : 0u );

    /* Stop the interrupt once the ring is empty, or it fires forever. */
    if ( ring_buf_is_empty( &u->tx ) )
    {
        uart_irq_tx_disable( dev );
    }
}

/* Reading the data register after the status register clears the parity,
 * framing and overrun flags, so the errors are read before the byte: a bad
 * byte is then discarded and marked, where reading it first would pass it as
 * good. */
static void uart_isr(
    const struct device * dev,
    void * user
)
{
    struct uart_state * u = user;
    uint8_t chunk[16];

    ( void )uart_irq_update( dev );
    /* At least one pass: an overrun flag can raise the interrupt with no byte
     * to read, and only reading the errors clears it. */
    do
    {
        if ( uart_err_check( dev ) > 0 )
        {
            rx_push( u, 0, true );
        }
        if ( uart_irq_rx_ready( dev ) )
        {
            int n = uart_fifo_read( dev, chunk, sizeof( chunk ) );

            for ( int i = 0; i < n; i++ )
            {
                rx_push( u, chunk[i], false );
            }
        }
        if ( uart_irq_tx_ready( dev ) )
        {
            tx_drain( dev, u );
        }
    } while ( uart_irq_update( dev ) && uart_irq_is_pending( dev ) );
}

static int parity_to_zephyr( hal_uart_parity_t p )
{
    int z = -1;

    switch ( p )
    {
        case HAL_UART_PARITY_NONE:
            z = UART_CFG_PARITY_NONE;
            break;
        case HAL_UART_PARITY_EVEN:
            z = UART_CFG_PARITY_EVEN;
            break;
        case HAL_UART_PARITY_ODD:
            z = UART_CFG_PARITY_ODD;
            break;
    }
    return z;
}

static hal_status_t start_uart(
    struct uart_state * u,
    uint8_t parity,
    uint32_t baud
)
{
    /* Every "unsupported" case (baud, parity, framing) was already ruled
     * out by the caller before this runs, so a failure here is the
     * hardware refusing, not a bad config. */
    hal_status_t status           = HAL_ERR_IO;
    const struct uart_config zcfg = {
        .baudrate  = baud,
        .parity    = parity,
        .stop_bits = UART_CFG_STOP_BITS_1,
        .data_bits = UART_CFG_DATA_BITS_8,
        .flow_ctrl = UART_CFG_FLOW_CTRL_NONE,
    };

    ring_buf_init( &u->rx, sizeof( u->rx_storage ), u->rx_storage );
    ring_buf_init( &u->tx, sizeof( u->tx_storage ), u->tx_storage );

    /* -ENOSYS/-ENOTSUP from the callback means this driver instance never
     * calls uart_isr, so RX and error detection would silently do nothing;
     * that must not come back as HAL_STATUS_OK. */
    if ( ( uart_irq_callback_user_data_set( u->dev, uart_isr, u ) == 0 )
         && ( uart_configure( u->dev, &zcfg ) == 0 ) )
    {
        ( void )atomic_set( &u->lost, 0 );
        uart_irq_err_enable( u->dev );
        uart_irq_rx_enable( u->dev );
        status = HAL_STATUS_OK;
    }
    return status;
}

hal_status_t hal_uart_open(
    hal_uart_id_t id,
    const hal_uart_cfg_t * cfg
)
{
    hal_status_t status = HAL_ERR_INVALID;

    if ( ( id < HAL_UART_COUNT ) && ( cfg != NULL ) )
    {
        struct uart_state * u = &uarts[id];
        int parity            = parity_to_zephyr( cfg->parity );
        bool supported        = ( parity >= 0 ) && ( cfg->data_bits == 8u )
                         && ( cfg->stop_bits == 1u )
                         && ( cfg->baud >= BAUD_MIN )
                         && ( cfg->baud <= BAUD_MAX );

        if ( !supported )
        {
            status = HAL_ERR_UNSUPPORTED;
        }
        else if ( !device_is_ready( u->dev ) )
        {
            status = HAL_ERR_IO;
        }
        else
        {
            status = start_uart( u, ( uint8_t )parity, cfg->baud );
        }
    }
    return status;
}

size_t hal_uart_write(
    hal_uart_id_t id,
    const uint8_t * buf,
    size_t len
)
{
    size_t written = 0;

    if ( ( id < HAL_UART_COUNT ) && ( buf != NULL ) && ( len > 0u ) )
    {
        struct uart_state * u = &uarts[id];

        /* Only this thread adds to the ring and only the ISR removes, so
         * the space seen here can only grow before the put. */
        if ( ring_buf_space_get( &u->tx ) >= len )
        {
            written = ring_buf_put( &u->tx, buf, ( uint32_t )len );
            uart_irq_tx_enable( u->dev );
        }
    }
    return written;
}

hal_uart_rx_t hal_uart_read(
    hal_uart_id_t id,
    uint8_t * byte
)
{
    hal_uart_rx_t result = HAL_UART_RX_EMPTY;
    uint8_t entry[2];

    if ( ( id < HAL_UART_COUNT ) && ( byte != NULL ) )
    {
        struct uart_state * u = &uarts[id];

        if ( atomic_cas( &u->lost, 1, 0 ) )
        {
            result = HAL_UART_RX_ERROR;
        }
        else if ( ring_buf_get( &u->rx, entry, sizeof( entry ) )
                  == sizeof( entry ) )
        {
            if ( entry[1] != 0u )
            {
                result = HAL_UART_RX_ERROR;
            }
            else
            {
                *byte  = entry[0];
                result = HAL_UART_RX_BYTE;
            }
        }
        else
        {
            /* Nothing pending. */
            result = HAL_UART_RX_EMPTY;
        }
    }
    return result;
}
