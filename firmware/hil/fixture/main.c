/* Bench fixture for the HIL rig. One-line commands arrive on the ST-LINK
 * serial port, case-insensitive, and each gets one reply, "OK ..." or
 * "ERR <reason>".
 *
 *   VERSION          OK b10-hil-fixture <protocol> <build>
 *   STATUS           OK button=<up|down> uptime_ms=<n> ecu=<off|quiet|addr|id>
 *                    addr=<hex> writes=<n>
 *   PRESS, RELEASE   drive the gate high or low: the DUT's switch reads
 *                    pressed or released
 *   TAP              press, then release after TAP_MS
 *   HOLD <ms>        press, then release after <ms>; replies after the release
 *   RUN <scn> [rom]  play the ECU: scn is IDLE, PULL or STALL, rom is the hex
 *                    ROM ID key, default 3672
 *   STOP             go silent, as an absent ECU does
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include <zephyr/device.h>
#include <zephyr/devicetree.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/drivers/uart.h>
#include <zephyr/kernel.h>
#include <zephyr/sys/printk.h>
#include <zephyr/sys/ring_buffer.h>

#include "hil/fixture/sim_core.h"

#define PROTOCOL     ( 2 )
#define TAP_MS       ( 50u )
#define HOLD_MAX_MS  ( 60000L )
#define LINE_MAX_LEN ( 32u )
#define REPLY_MAX    ( 96u )
#define HOST_RX_SIZE ( 128u )
#define ECU_RX_SIZE  ( 256u )
#define ECU_TX_SIZE  ( 64u )
#define ECU_BAUD     ( 1953u )
#define DEFAULT_ROM  ( 0x3672L )
#define ROM_KEY_MAX  ( 0xFFFFL )
#define LOOP_MS      ( 1 )

static const struct device * const host_uart =
    DEVICE_DT_GET( DT_CHOSEN( zephyr_console ) );
static const struct device * const ecu_uart =
    DEVICE_DT_GET( DT_NODELABEL( usart1 ) );
static const struct gpio_dt_spec gate =
    GPIO_DT_SPEC_GET( DT_PATH( zephyr_user ), button_gate_gpios );

RING_BUF_DECLARE(
    host_rx_ring,
    HOST_RX_SIZE
);
RING_BUF_DECLARE(
    ecu_rx_ring,
    ECU_RX_SIZE
);
RING_BUF_DECLARE(
    ecu_tx_ring,
    ECU_TX_SIZE
);

static sim_t sim;
static bool sim_running;

/* A press with a timer. The loop releases it, so the ECU keeps running. */
static bool holding;
static uint32_t release_at;

static void on_host_uart(
    const struct device * dev,
    void * user_data
)
{
    uint8_t buf[16];
    int n;

    ( void )user_data;
    if ( uart_irq_update( dev ) > 0 )
    {
        while ( uart_irq_rx_ready( dev ) > 0 )
        {
            n = uart_fifo_read( dev, buf, sizeof( buf ) );
            if ( n > 0 )
            {
                ( void )ring_buf_put( &host_rx_ring, buf, ( uint32_t )n );
            }
        }
    }
}

/* Reading the errors first clears them, or an overrun keeps the interrupt
 * firing. */
static void on_ecu_uart(
    const struct device * dev,
    void * user_data
)
{
    uint8_t buf[16];
    uint8_t * data = NULL;
    uint32_t avail;
    int n;
    int sent = 0;

    ( void )user_data;
    if ( uart_irq_update( dev ) > 0 )
    {
        ( void )uart_err_check( dev );
        while ( uart_irq_rx_ready( dev ) > 0 )
        {
            n = uart_fifo_read( dev, buf, sizeof( buf ) );
            if ( n > 0 )
            {
                ( void )ring_buf_put( &ecu_rx_ring, buf, ( uint32_t )n );
            }
        }
        if ( uart_irq_tx_ready( dev ) > 0 )
        {
            avail = ring_buf_get_claim( &ecu_tx_ring, &data, ECU_TX_SIZE );
            if ( avail > 0u )
            {
                sent = uart_fifo_fill( dev, data, ( int )avail );
            }
            ( void )ring_buf_get_finish(
                &ecu_tx_ring, ( sent > 0 ) ? ( uint32_t )sent : 0u
            );
            if ( ring_buf_is_empty( &ecu_tx_ring ) )
            {
                uart_irq_tx_disable( dev );
            }
        }
    }
}

static void reply( const char * text )
{
    size_t i;

    for ( i = 0u; text[i] != '\0'; i++ )
    {
        uart_poll_out( host_uart, ( unsigned char )text[i] );
    }
    uart_poll_out( host_uart, ( unsigned char )'\n' );
}

static bool ecu_send(
    const uint8_t * data,
    uint32_t len
)
{
    bool fits = ( ring_buf_space_get( &ecu_tx_ring ) >= len );

    if ( fits )
    {
        ( void )ring_buf_put( &ecu_tx_ring, data, len );
        uart_irq_tx_enable( ecu_uart );
    }
    return fits;
}

static void set_pressed( bool pressed )
{
    ( void )gpio_pin_set_dt( &gate, pressed ? 1 : 0 );
}

static const char * ecu_state_name( void )
{
    const char * name = "off";

    if ( sim_running )
    {
        if ( sim.state == SIM_STREAM_ADDR )
        {
            name = "addr";
        }
        else if ( sim.state == SIM_STREAM_ID )
        {
            name = "id";
        }
        else
        {
            name = "quiet";
        }
    }
    return name;
}

static void reply_status( void )
{
    char text[REPLY_MAX];

    ( void )snprintk(
        text,
        sizeof( text ),
        "OK button=%s uptime_ms=%lu ecu=%s addr=%04X writes=%u",
        ( gpio_pin_get_dt( &gate ) > 0 ) ? "down" : "up",
        ( unsigned long )k_uptime_get_32(),
        ecu_state_name(),
        ( unsigned int )sim.addr,
        sim.writes
    );
    reply( text );
}

static void reply_version( void )
{
    char text[REPLY_MAX];

    ( void )snprintk(
        text,
        sizeof( text ),
        "OK b10-hil-fixture %d %s",
        PROTOCOL,
        FIXTURE_BUILD
    );
    reply( text );
}

static void start_hold(
    uint32_t ms,
    uint32_t now
)
{
    set_pressed( true );
    release_at = now + ms;
    holding    = true;
}

static void reply_hold(
    const char * arg,
    uint32_t now
)
{
    char * end = NULL;
    long ms    = strtol( arg, &end, 10 );

    if ( ( end == arg ) || ( *end != '\0' ) || ( ms <= 0 )
         || ( ms > HOLD_MAX_MS ) )
    {
        reply( "ERR bad duration" );
    }
    else
    {
        start_hold( ( uint32_t )ms, now );
    }
}

static bool scenario_by_name(
    const char * name,
    scenario_t * scn
)
{
    bool found = true;

    if ( strcmp( name, "IDLE" ) == 0 )
    {
        *scn = SCN_IDLE;
    }
    else if ( strcmp( name, "PULL" ) == 0 )
    {
        *scn = SCN_PULL;
    }
    else if ( strcmp( name, "STALL" ) == 0 )
    {
        *scn = SCN_STALL;
    }
    else
    {
        found = false;
    }
    return found;
}

static void reply_run(
    const char * arg,
    uint32_t now
)
{
    char name[8];
    const char * space = strchr( arg, ' ' );
    size_t n = ( space != NULL ) ? ( size_t )( space - arg ) : strlen( arg );
    long key = DEFAULT_ROM;
    scenario_t scn = SCN_IDLE;
    uint8_t rom[3];
    char * end = NULL;
    bool ok    = ( n < sizeof( name ) );

    if ( ok )
    {
        ( void )memcpy( name, arg, n );
        name[n] = '\0';
        ok      = scenario_by_name( name, &scn );
    }
    if ( ok && ( space != NULL ) )
    {
        key = strtol( space + 1, &end, 16 );
        ok  = ( end != ( space + 1 ) ) && ( *end == '\0' ) && ( key > 0 )
             && ( key <= ROM_KEY_MAX );
    }
    if ( ok )
    {
        rom[0] = ( uint8_t )( key & 0xFFL );
        rom[1] = ( uint8_t )( ( key >> 8 ) & 0xFFL );
        rom[2] = 0u;
        ring_buf_reset( &ecu_rx_ring );
        sim_init( &sim, rom, scn, now );
        sim_running = true;
        reply( "OK" );
    }
    else
    {
        reply( "ERR bad run" );
    }
}

/* The button commands wait for a hold to end, so none starts during one. */
static void run_button(
    const char * line,
    uint32_t now
)
{
    if ( holding )
    {
        reply( "ERR busy" );
    }
    else if ( strcmp( line, "PRESS" ) == 0 )
    {
        set_pressed( true );
        reply( "OK" );
    }
    else if ( strcmp( line, "RELEASE" ) == 0 )
    {
        set_pressed( false );
        reply( "OK" );
    }
    else if ( strcmp( line, "TAP" ) == 0 )
    {
        start_hold( TAP_MS, now );
    }
    else
    {
        reply_hold( &line[5], now );
    }
}

static void run_command(
    const char * line,
    uint32_t now
)
{
    if ( strcmp( line, "VERSION" ) == 0 )
    {
        reply_version();
    }
    else if ( strcmp( line, "STATUS" ) == 0 )
    {
        reply_status();
    }
    else if ( ( strcmp( line, "PRESS" ) == 0 )
              || ( strcmp( line, "RELEASE" ) == 0 )
              || ( strcmp( line, "TAP" ) == 0 )
              || ( strncmp( line, "HOLD ", 5u ) == 0 ) )
    {
        run_button( line, now );
    }
    else if ( strncmp( line, "RUN ", 4u ) == 0 )
    {
        reply_run( &line[4], now );
    }
    else if ( strcmp( line, "STOP" ) == 0 )
    {
        sim_running = false;
        reply( "OK" );
    }
    else
    {
        reply( "ERR unknown command" );
    }
}

static char to_upper( char c )
{
    return ( ( c >= 'a' ) && ( c <= 'z' ) ) ? ( char )( c - ( 'a' - 'A' ) ) : c;
}

/* Collects bytes into lines. A line that does not fit is refused whole, not
 * run as its first part. */
static void host_poll( uint32_t now )
{
    static char line[LINE_MAX_LEN];
    static size_t len;
    static bool too_long;
    uint8_t c;

    while ( ring_buf_get( &host_rx_ring, &c, 1u ) == 1u )
    {
        if ( c == ( uint8_t )'\n' )
        {
            line[len] = '\0';
            if ( too_long )
            {
                reply( "ERR line too long" );
            }
            else
            {
                run_command( line, now );
            }
            len      = 0u;
            too_long = false;
        }
        else if ( c != ( uint8_t )'\r' )
        {
            if ( len < ( LINE_MAX_LEN - 1u ) )
            {
                line[len] = to_upper( ( char )c );
                len++;
            }
            else
            {
                too_long = true;
            }
        }
        else
        {
            /* a carriage return is ignored */
        }
    }
}

static void button_poll( uint32_t now )
{
    if ( holding && ( ( int32_t )( now - release_at ) >= 0 ) )
    {
        set_pressed( false );
        holding = false;
        reply( "OK" );
    }
}

static void ecu_poll( uint32_t now )
{
    uint8_t b;
    uint8_t out[3];

    while ( ring_buf_get( &ecu_rx_ring, &b, 1u ) == 1u )
    {
        if ( sim_running )
        {
            sim_rx( &sim, b, now );
        }
    }
    if ( sim_running && ( sim_poll( &sim, now, out ) == 3u ) )
    {
        ( void )ecu_send( out, sizeof( out ) );
    }
}

static bool start_hardware( void )
{
    const struct uart_config ecu_cfg = {
        .baudrate  = ECU_BAUD,
        .parity    = UART_CFG_PARITY_EVEN,
        .stop_bits = UART_CFG_STOP_BITS_1,
        .data_bits = UART_CFG_DATA_BITS_8,
        .flow_ctrl = UART_CFG_FLOW_CTRL_NONE,
    };
    bool ok =
        device_is_ready( host_uart ) && device_is_ready( ecu_uart )
        && gpio_is_ready_dt( &gate )
        && ( gpio_pin_configure_dt( &gate, GPIO_OUTPUT_INACTIVE ) == 0 )
        && ( uart_configure( ecu_uart, &ecu_cfg ) == 0 )
        && ( uart_irq_callback_user_data_set( host_uart, on_host_uart, NULL )
             == 0 )
        && ( uart_irq_callback_user_data_set( ecu_uart, on_ecu_uart, NULL )
             == 0 );

    if ( ok )
    {
        uart_irq_rx_enable( host_uart );
        uart_irq_err_enable( ecu_uart );
        uart_irq_rx_enable( ecu_uart );
    }
    return ok;
}

int main( void )
{
    int rc = 0;
    uint32_t now;

    if ( !start_hardware() )
    {
        rc = -1;
    }
    else
    {
        for ( ;; )
        {
            now = k_uptime_get_32();
            host_poll( now );
            button_poll( now );
            ecu_poll( now );
            k_msleep( LOOP_MS );
        }
    }
    return rc;
}
