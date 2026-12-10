/* Bench fixture for the HIL rig. One-line commands arrive on the ST-LINK
 * serial port, case-insensitive, and each gets one reply, "OK ..." or
 * "ERR <reason>".
 *
 *   VERSION     OK b10-hil-fixture <protocol> <build>
 *   STATUS      OK button=<up|down> uptime_ms=<n>
 *   PRESS       drive the gate high: the DUT's knob switch reads pressed
 *   RELEASE     drive the gate low
 *   TAP         press, then release after TAP_MS
 *   HOLD <ms>   press, then release after <ms>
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

#define PROTOCOL     ( 1 )
#define TAP_MS       ( 50 )
#define HOLD_MAX_MS  ( 60000L )
#define LINE_MAX_LEN ( 32u )
#define RX_RING_SIZE ( 128u )
#define REPLY_MAX    ( 64u )

static const struct device * const host_uart =
    DEVICE_DT_GET( DT_CHOSEN( zephyr_console ) );
static const struct gpio_dt_spec gate =
    GPIO_DT_SPEC_GET( DT_PATH( zephyr_user ), button_gate_gpios );

RING_BUF_DECLARE(
    rx_ring,
    RX_RING_SIZE
);
K_SEM_DEFINE(
    rx_sem,
    0,
    1
);

static void on_uart(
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
                ( void )ring_buf_put( &rx_ring, buf, ( uint32_t )n );
            }
        }
        k_sem_give( &rx_sem );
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

static void set_pressed( bool pressed )
{
    ( void )gpio_pin_set_dt( &gate, pressed ? 1 : 0 );
}

static void hold_for( int32_t ms )
{
    set_pressed( true );
    k_msleep( ms );
    set_pressed( false );
}

static void reply_status( void )
{
    char text[REPLY_MAX];

    ( void )snprintk(
        text,
        sizeof( text ),
        "OK button=%s uptime_ms=%lu",
        ( gpio_pin_get_dt( &gate ) > 0 ) ? "down" : "up",
        ( unsigned long )k_uptime_get_32()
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

static void reply_hold( const char * arg )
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
        hold_for( ( int32_t )ms );
        reply( "OK" );
    }
}

static void run_command( const char * line )
{
    if ( strcmp( line, "VERSION" ) == 0 )
    {
        reply_version();
    }
    else if ( strcmp( line, "STATUS" ) == 0 )
    {
        reply_status();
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
        hold_for( TAP_MS );
        reply( "OK" );
    }
    else if ( strncmp( line, "HOLD ", 5u ) == 0 )
    {
        reply_hold( &line[5] );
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
static void serve( void )
{
    char line[LINE_MAX_LEN];
    size_t len    = 0u;
    bool too_long = false;
    uint8_t c;

    for ( ;; )
    {
        ( void )k_sem_take( &rx_sem, K_FOREVER );
        while ( ring_buf_get( &rx_ring, &c, 1u ) == 1u )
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
                    run_command( line );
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
}

int main( void )
{
    int rc = 0;

    if ( !device_is_ready( host_uart ) || !gpio_is_ready_dt( &gate ) )
    {
        rc = -1;
    }
    else if ( gpio_pin_configure_dt( &gate, GPIO_OUTPUT_INACTIVE ) != 0 )
    {
        rc = -1;
    }
    else
    {
        uart_irq_callback_user_data_set( host_uart, on_uart, NULL );
        uart_irq_rx_enable( host_uart );
        serve();
    }
    return rc;
}
