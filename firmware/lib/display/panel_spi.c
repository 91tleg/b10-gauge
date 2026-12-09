/* Blocking, single-instance display.h over SPI with a data/command line.
 * The controller's own facts come from panel_chip (see panel_spi.h). */
#include "lib/display/panel_spi.h"

#include "hal/hal_time.h"
#include "lib/display/display.h"

#define PANEL_W     ( DISPLAY_WIDTH )
#define PANEL_H     ( DISPLAY_HEIGHT )
#define PANEL_MAX_X ( PANEL_W - 1u )
#define PANEL_MAX_Y ( PANEL_H - 1u )

/* Conservative speed until verified with the panel and wiring. The board can
 * ask for another in display_pins_t. */
#define SPI_FREQ_DEFAULT_HZ ( 8000000u )

/* Pixels go out in transfers of up to this many, from one buffer where they
 * are put in the order the panel wants (high byte first). Fewer, longer
 * transfers cost less than a transfer per row. */
#define CHUNK_PIXELS ( 512u )

#define CMD_DISPON ( 0x29u )
#define CMD_CASET  ( 0x2Au )
#define CMD_RASET  ( 0x2Bu )
#define CMD_RAMWR  ( 0x2Cu )

static display_pins_t pins;
static bool ready;

static void cs_select( bool selected )
{
    /* Active low. */
    hal_gpio_write( pins.cs, !selected );
}

/* One transfer with chip select left as it is: the caller holds it low. */
static void held_write(
    bool is_data,
    const uint8_t * buf,
    size_t len
)
{
    hal_gpio_write( pins.dc, is_data );
    ( void )hal_spi_transfer( pins.spi, buf, NULL, len );
}

static void raw_write(
    bool is_data,
    const uint8_t * buf,
    size_t len
)
{
    cs_select( true );
    held_write( is_data, buf, len );
    cs_select( false );
}

static void write_cmd( uint8_t cmd )
{
    raw_write( false, &cmd, 1u );
}

static void write_data(
    const uint8_t * data,
    size_t len
)
{
    if ( len > 0u )
    {
        raw_write( true, data, len );
    }
}

static void run_init_steps( void )
{
    for ( size_t i = 0; i < panel_chip.step_count; i++ )
    {
        const panel_step_t * s = &panel_chip.steps[i];

        write_cmd( s->cmd );
        write_data( s->data, s->len );
        if ( s->delay_ms > 0u )
        {
            hal_delay_ms( s->delay_ms );
        }
    }
}

/* The bus clock: what the board asks for, within what the chip can take. */
static uint32_t bus_hz( uint32_t board_hz )
{
    uint32_t hz = ( board_hz != 0u ) ? board_hz : SPI_FREQ_DEFAULT_HZ;

    if ( ( panel_chip.max_spi_hz != 0u ) && ( hz > panel_chip.max_spi_hz ) )
    {
        hz = panel_chip.max_spi_hz;
    }
    return hz;
}

static void hw_reset( void )
{
    /* Active-low reset pulse, then the controller's own boot time. */
    hal_gpio_write( pins.reset, false );
    hal_delay_ms( 10u );
    hal_gpio_write( pins.reset, true );
    hal_delay_ms( 120u );
}

/* Chip select goes low and stays low for the whole window: its address
 * commands, then the pixels that follow with the panel's data line high.
 * end_window lets it go. */
static void begin_window(
    uint16_t x0,
    uint16_t y0,
    uint16_t x1,
    uint16_t y1
)
{
    const uint8_t col[4] = {
        ( uint8_t )( x0 >> 8u ),
        ( uint8_t )x0,
        ( uint8_t )( x1 >> 8u ),
        ( uint8_t )x1
    };
    const uint8_t row[4] = {
        ( uint8_t )( y0 >> 8u ),
        ( uint8_t )y0,
        ( uint8_t )( y1 >> 8u ),
        ( uint8_t )y1
    };
    const uint8_t caset = CMD_CASET;
    const uint8_t raset = CMD_RASET;
    const uint8_t ramwr = CMD_RAMWR;

    cs_select( true );
    held_write( false, &caset, 1u );
    held_write( true, col, sizeof( col ) );
    held_write( false, &raset, 1u );
    held_write( true, row, sizeof( row ) );
    held_write( false, &ramwr, 1u );
    hal_gpio_write( pins.dc, true );
}

static void end_window( void )
{
    cs_select( false );
}

hal_status_t display_init( const display_pins_t * p )
{
    hal_status_t status = HAL_ERR_INVALID;

    if ( p != NULL )
    {
        const hal_spi_cfg_t spi_cfg = { bus_hz( p->spi_hz ), HAL_SPI_MODE0 };

        pins = *p;
        if ( hal_gpio_open( pins.cs, HAL_GPIO_OUTPUT ) != HAL_STATUS_OK )
        {
            status = HAL_ERR_IO;
        }
        else if ( hal_gpio_open( pins.dc, HAL_GPIO_OUTPUT ) != HAL_STATUS_OK )
        {
            status = HAL_ERR_IO;
        }
        else if ( hal_gpio_open( pins.reset, HAL_GPIO_OUTPUT )
                  != HAL_STATUS_OK )
        {
            status = HAL_ERR_IO;
        }
        else if ( pins.has_backlight
                  && ( hal_gpio_open( pins.backlight, HAL_GPIO_OUTPUT )
                       != HAL_STATUS_OK ) )
        {
            status = HAL_ERR_IO;
        }
        else if ( hal_spi_open( pins.spi, &spi_cfg ) != HAL_STATUS_OK )
        {
            status = HAL_ERR_IO;
        }
        else
        {
            cs_select( false );
            hw_reset();
            run_init_steps();
            /* The panel is blank until display_on, and the backlight stays
             * off until then too, so nothing shows before the first frame. */
            if ( pins.has_backlight )
            {
                hal_gpio_write( pins.backlight, false );
            }
            ready  = true;
            status = HAL_STATUS_OK;
        }
    }
    return status;
}

static size_t min_pixels(
    size_t a,
    size_t b
)
{
    return ( a < b ) ? a : b;
}

static uint8_t chunk[CHUNK_PIXELS * 2u];

/* Sends count pixels of an open window, in the panel's byte order. */
static void send_pixels(
    const uint16_t * src,
    size_t count
)
{
    size_t done = 0u;

    while ( done < count )
    {
        size_t n = min_pixels( count - done, CHUNK_PIXELS );

        for ( size_t i = 0u; i < n; i++ )
        {
            chunk[2u * i]          = ( uint8_t )( src[done + i] >> 8 );
            chunk[( 2u * i ) + 1u] = ( uint8_t )src[done + i];
        }
        ( void )hal_spi_transfer( pins.spi, chunk, NULL, n * 2u );
        done += n;
    }
}

/* Sends count pixels of one color to an open window. */
static void send_color(
    uint16_t color,
    size_t count
)
{
    size_t done = 0u;

    for ( size_t i = 0u; i < min_pixels( count, CHUNK_PIXELS ); i++ )
    {
        chunk[2u * i]          = ( uint8_t )( color >> 8 );
        chunk[( 2u * i ) + 1u] = ( uint8_t )color;
    }
    while ( done < count )
    {
        size_t n = min_pixels( count - done, CHUNK_PIXELS );

        ( void )hal_spi_transfer( pins.spi, chunk, NULL, n * 2u );
        done += n;
    }
}

hal_status_t display_blit(
    uint16_t x,
    uint16_t y,
    uint16_t w,
    uint16_t h,
    const uint16_t * pixels
)
{
    hal_status_t status = HAL_ERR_INVALID;
    bool fits = ready && ( pixels != NULL ) && ( w > 0u ) && ( h > 0u )
                && ( w <= PANEL_W )
                && ( ( ( uint32_t )x + ( uint32_t )w ) <= PANEL_W )
                && ( ( ( uint32_t )y + ( uint32_t )h ) <= PANEL_H );

    if ( fits )
    {
        begin_window(
            x, y, ( uint16_t )( x + w - 1u ), ( uint16_t )( y + h - 1u )
        );
        send_pixels( pixels, ( size_t )w * ( size_t )h );
        end_window();
        status = HAL_STATUS_OK;
    }
    return status;
}

hal_status_t display_on( void )
{
    hal_status_t status = HAL_ERR_INVALID;

    if ( ready )
    {
        write_cmd( CMD_DISPON );
        hal_delay_ms( 20u );
        if ( pins.has_backlight )
        {
            hal_gpio_write( pins.backlight, true );
        }
        status = HAL_STATUS_OK;
    }
    return status;
}

hal_status_t display_clear( uint16_t color_rgb565 )
{
    hal_status_t status = HAL_ERR_INVALID;

    if ( ready )
    {
        begin_window( 0u, 0u, PANEL_MAX_X, PANEL_MAX_Y );
        send_color( color_rgb565, ( size_t )PANEL_W * ( size_t )PANEL_H );
        end_window();
        status = HAL_STATUS_OK;
    }
    return status;
}
