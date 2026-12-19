/* The fakes and helpers that harness.h declares. */
#include "test/sil/harness.h"

#include <stdlib.h>

#include "app/fw_info.h"
#include "app/gauge.h"
#include "hal/hal_gpio.h"
#include "hal/hal_log.h"
#include "hal/hal_uart.h"
#include "lib/display/display.h"
#include "lib/ecu/ssm1/ssm1_decode.h"

#define PUSH_ID ( ( hal_gpio_id_t )1u )
#define ID_ADDR ( 0xFFFEu )

/* The ECU's timing as measured on the car, docs/SSM1_ECU_BEHAVIOR.md. */
#define BYTE_MS     ( 6u )  /* between the bytes of a frame, 5.6 ms */
#define BYTE_TENTHS ( 56u ) /* one 8E1 byte at 1953 baud, in 0.1 ms */
#define FRAME_MS    ( 82u ) /* from one frame's start to the next */
#define REPLY_MS    ( 28u ) /* whole read received to first reply byte */
#define FRAME_LEN   ( 3u )
#define RX_ERROR    ( 0x100u ) /* a queued byte the UART could not read */
#define RX_LEN      ( 512u )
#define WIRE_LEN    ( 64u )

uint32_t now;

sim_t sim;

/* Bytes and errors the gauge receives, in order. */
static uint16_t rx_queue[RX_LEN];
static size_t rx_head;
static size_t rx_tail;

static void rx_push( uint16_t b )
{
    if ( ( ( rx_tail + 1u ) % RX_LEN ) != rx_head )
    {
        rx_queue[rx_tail] = b;
        rx_tail           = ( rx_tail + 1u ) % RX_LEN;
    }
}

uint8_t mem( uint16_t addr )
{
    return ( uint8_t )( ( addr * 7u + 3u + sim.offset ) & 0xFFu );
}

uint8_t tx_log[1024];
uint32_t tx_time[1024];
size_t tx_count;

/* Bytes on their way to the ECU, each with the time it arrives. */
typedef struct
{
    uint8_t byte;
    uint32_t at;
} wire_t;

static wire_t wire[WIRE_LEN];
static size_t wire_head;
static size_t wire_tail;
static uint32_t wire_free; /* when the line is next idle, in 0.1 ms */

const char * trace_log[16];
size_t trace_count;

void trace( const char * what )
{
    if ( trace_count < 16u )
    {
        trace_log[trace_count] = what;
        trace_count++;
    }
}

hal_status_t uart_open_result = HAL_STATUS_OK;

hal_status_t hal_uart_open(
    hal_uart_id_t id,
    const hal_uart_cfg_t * cfg
)
{
    ( void )id;
    ( void )cfg;
    trace( "uart open" );
    return uart_open_result;
}

static void sim_receive( uint8_t b )
{
    if ( sim.alive )
    {
        sim.cmd[sim.cmd_len] = b;
        sim.cmd_len++;
        if ( sim.cmd_len == 4u )
        {
            sim.cmd_len = 0u;
            if ( sim.cmd[0] == 0x12u )
            {
                /* A frame already going out is still finished. */
                sim.streaming  = false;
                sim.id_mode    = false;
                sim.id_pending = false;
            }
            else if ( sim.cmd[0] == 0x78u )
            {
                /* While streaming, the new address takes the next frame. */
                if ( !sim.streaming )
                {
                    sim.frame_at = now + REPLY_MS;
                }
                sim.streaming   = true;
                sim.id_mode     = false;
                sim.id_pending  = false;
                sim.header_sent = false;
                sim.addr = ( uint16_t )( ( sim.cmd[1] << 8 ) | sim.cmd[2] );
            }
            else if ( ( sim.cmd[0] == 0x00u ) && ( sim.cmd[1] == 0xFFu )
                      && ( sim.cmd[2] == 0xFFu ) )
            {
                sim.id_pending = sim.streaming;
            }
            else if ( ( sim.cmd[0] == 0xAAu ) && ( sim.streaming || sim.muted )
                      && ( sim.writes < 8u ) )
            {
                ( void )memcpy( sim.write_cmd[sim.writes], sim.cmd, 4u );
                sim.write_at[sim.writes] = now;
                sim.writes++;
                if ( sim.busy_after_write && ( sim.writes == 1u ) )
                {
                    sim.muted    = true;
                    sim.mute_end = now + sim.busy_ms;
                }
            }
            else
            {
                /* nothing else is understood */
            }
        }
    }
}

size_t hal_uart_write(
    hal_uart_id_t id,
    const uint8_t * buf,
    size_t len
)
{
    size_t room = ( ( wire_head + WIRE_LEN ) - wire_tail - 1u ) % WIRE_LEN;
    size_t sent = ( len <= room ) ? len : 0u;

    ( void )id;
    if ( wire_free < ( now * 10u ) )
    {
        wire_free = now * 10u;
    }
    for ( size_t i = 0; i < sent; i++ )
    {
        if ( tx_count < sizeof( tx_log ) )
        {
            tx_log[tx_count]  = buf[i];
            tx_time[tx_count] = now;
            tx_count++;
        }
        wire_free += BYTE_TENTHS;
        wire[wire_tail].byte = buf[i];
        wire[wire_tail].at   = ( wire_free + 9u ) / 10u;
        wire_tail            = ( wire_tail + 1u ) % WIRE_LEN;
    }
    return sent;
}

hal_uart_rx_t hal_uart_read(
    hal_uart_id_t id,
    uint8_t * byte
)
{
    hal_uart_rx_t result = HAL_UART_RX_EMPTY;

    ( void )id;
    if ( rx_head != rx_tail )
    {
        if ( rx_queue[rx_head] == RX_ERROR )
        {
            result = HAL_UART_RX_ERROR;
        }
        else
        {
            *byte  = ( uint8_t )rx_queue[rx_head];
            result = HAL_UART_RX_BYTE;
        }
        rx_head = ( rx_head + 1u ) % RX_LEN;
    }
    return result;
}

static void sim_start_frame( void )
{
    /* The ID bytes follow at least one ordinary frame of the ID address. */
    if ( sim.id_pending && sim.header_sent && ( sim.addr == ID_ADDR ) )
    {
        sim.id_pending = false;
        sim.id_mode    = true;
    }
    if ( sim.id_mode )
    {
        ( void )memcpy( sim.frame, sim.rom, FRAME_LEN );
    }
    else
    {
        sim.frame[0]    = ( uint8_t )( sim.addr >> 8 );
        sim.frame[1]    = ( uint8_t )( sim.addr & 0xFFu );
        sim.frame[2]    = ( sim.addr == ID_ADDR ) ? 0x55u : mem( sim.addr );
        sim.header_sent = true;
    }
    sim.sent     = 0u;
    sim.byte_at  = now;
    sim.frame_at = now + FRAME_MS;
}

/* The next byte of the frame reaches the gauge, unless the line spoils it. */
static void line_send( void )
{
    if ( ( sim.fault_count > 0u ) && ( sim.sent == sim.fault_pos ) )
    {
        sim.fault_count--;
        if ( sim.fault == LINE_ERROR )
        {
            rx_push( RX_ERROR );
        }
    }
    else
    {
        rx_push( sim.frame[sim.sent] );
    }
    sim.sent++;
    sim.byte_at += BYTE_MS;
}

void sim_stream( void )
{
    while ( ( wire_head != wire_tail )
            && ( ( int32_t )( now - wire[wire_head].at ) >= 0 ) )
    {
        sim_receive( wire[wire_head].byte );
        wire_head = ( wire_head + 1u ) % WIRE_LEN;
    }
    if ( sim.muted && ( ( int32_t )( now - sim.mute_end ) >= 0 ) )
    {
        sim.muted = false;
    }
    if ( !sim.alive || sim.muted )
    {
        sim.sent = FRAME_LEN; /* whatever was going out is lost */
    }
    else
    {
        if ( sim.streaming && ( sim.sent >= FRAME_LEN )
             && !( sim.dead_addr_set && ( sim.addr == sim.dead_addr ) )
             && ( ( int32_t )( now - sim.frame_at ) >= 0 ) )
        {
            sim_start_frame();
        }
        if ( ( sim.sent < FRAME_LEN )
             && ( ( int32_t )( now - sim.byte_at ) >= 0 ) )
        {
            line_send();
        }
    }
}

/* The HAL's edge latch for the knob's push switch. */

typedef struct
{
    bool level;
    bool pending;
    bool press_pending;
    uint32_t at;
    uint32_t press_at;
} latch_t;

static latch_t push_edges;

hal_status_t hal_gpio_open(
    hal_gpio_id_t id,
    hal_gpio_mode_t mode
)
{
    ( void )id;
    ( void )mode;
    return HAL_STATUS_OK;
}

hal_status_t hal_gpio_watch( hal_gpio_id_t id )
{
    ( void )id;
    return HAL_STATUS_OK;
}

bool hal_gpio_take_edge(
    hal_gpio_id_t id,
    bool * level,
    uint32_t * timestamp_ms
)
{
    latch_t * l = &push_edges;
    bool had    = false;

    ( void )id;

    if ( l->press_pending )
    {
        *level           = true;
        *timestamp_ms    = l->press_at;
        l->press_pending = false;
        had              = true;
        if ( l->level )
        {
            l->pending = false;
        }
    }
    else if ( l->pending )
    {
        *level        = l->level;
        *timestamp_ms = l->at;
        l->pending    = false;
        had           = true;
    }
    return had;
}

void push( bool level )
{
    push_edges.level   = level;
    push_edges.at      = now;
    push_edges.pending = true;
    if ( level )
    {
        push_edges.press_pending = true;
        push_edges.press_at      = now;
    }
}

/* The flash is a small table, kept in a file when a run asks for it. */

nvm_item_t nvm_items[6];
unsigned nvm_saves;
bool nvm_file_enabled;
bool nvm_load_file;
bool nvm_file_loaded;
unsigned nvm_file_writes;

bool nvm_read_file( nvm_item_t * items )
{
    FILE * f = fopen( NVM_FILE, "rb" );
    bool ok  = false;

    if ( f != NULL )
    {
        ok = ( fread( items, sizeof( nvm_items ), 1u, f ) == 1u );
        ok = ( fclose( f ) == 0 ) && ok;
    }
    return ok;
}

hal_status_t hal_nvm_init( void )
{
    hal_status_t status = HAL_STATUS_OK;

    trace( "nvm init" );
    if ( nvm_load_file )
    {
        nvm_file_loaded = nvm_read_file( nvm_items );
        status          = nvm_file_loaded ? HAL_STATUS_OK : HAL_ERR_IO;
    }
    return status;
}

/* Writes the table to the file. True if it was written whole. */
static bool nvm_flush( void )
{
    bool ok = true;

    if ( nvm_file_enabled )
    {
        FILE * f = fopen( NVM_FILE, "wb" );

        ok = false;
        if ( f != NULL )
        {
            ok = ( fwrite( nvm_items, sizeof( nvm_items ), 1u, f ) == 1u );
            ok = ( fclose( f ) == 0 ) && ok;
        }
        nvm_file_writes += ok ? 1u : 0u;
    }
    return ok;
}

hal_status_t hal_nvm_save(
    const char * key,
    const void * data,
    size_t len
)
{
    nvm_item_t * slot   = NULL;
    hal_status_t status = HAL_STATUS_OK;

    for ( size_t i = 0; ( slot == NULL ) && ( i < 6u ); i++ )
    {
        if ( nvm_items[i].used && ( strcmp( nvm_items[i].key, key ) == 0 ) )
        {
            slot = &nvm_items[i];
        }
    }
    for ( size_t i = 0; ( slot == NULL ) && ( i < 6u ); i++ )
    {
        if ( !nvm_items[i].used )
        {
            slot = &nvm_items[i];
        }
    }
    if ( ( slot != NULL ) && ( len <= sizeof( slot->data ) ) )
    {
        nvm_saves++;
        ( void )strncpy( slot->key, key, sizeof( slot->key ) - 1u );
        ( void )memcpy( slot->data, data, len );
        slot->len  = len;
        slot->used = true;
        status     = nvm_flush() ? HAL_STATUS_OK : HAL_ERR_IO;
    }
    return status;
}

hal_status_t hal_nvm_load(
    const char * key,
    void * data,
    size_t max,
    size_t * len
)
{
    hal_status_t status = HAL_ERR_INVALID;

    for ( size_t i = 0; i < 6u; i++ )
    {
        if ( nvm_items[i].used && ( strcmp( nvm_items[i].key, key ) == 0 ) )
        {
            size_t n = ( nvm_items[i].len < max ) ? nvm_items[i].len : max;

            ( void )memcpy( data, nvm_items[i].data, n );
            *len   = nvm_items[i].len;
            status = HAL_STATUS_OK;
        }
    }
    return status;
}

const fw_info_t fw_info = { "sil" };

const char * log_lines[16];
static size_t log_count;

void hal_log_write( const char * text )
{
    if ( log_count < 16u )
    {
        log_lines[log_count] = text;
        log_count++;
    }
}

bool logged( const char * text )
{
    bool found = false;

    for ( size_t i = 0u; i < log_count; i++ )
    {
        found = found || ( strcmp( log_lines[i], text ) == 0 );
    }
    return found;
}

unsigned frames_drawn;

hal_status_t display_init_result = HAL_STATUS_OK;

hal_status_t display_init( const display_pins_t * pins )
{
    ( void )pins;
    trace( "display init" );
    return display_init_result;
}

text_widget_t * page;
static size_t page_count;

/* What each widget said at the moment text_init drew a frame, before any poll
 * could put it right. */
static char first_frame[16][TEXT_MAX + 1u];
static bool last_init_was_dial;
const dial_cfg_t * dial_cfg;

unsigned on_frames;
bool on_was_dial;
char on_row0[TEXT_MAX + 1u];
const dial_cfg_t * on_dial;

hal_status_t display_on( void )
{
    trace( "display on" );
    on_frames   = frames_drawn;
    on_was_dial = last_init_was_dial;
    on_dial     = dial_cfg;
    ( void )memcpy( on_row0, first_frame[0], sizeof( on_row0 ) );
    return HAL_STATUS_OK;
}

void text_init(
    text_widget_t * widgets,
    size_t count,
    uint16_t page_bg
)
{
    ( void )page_bg;
    page               = widgets;
    page_count         = count;
    last_init_was_dial = false;
    frames_drawn++;
    for ( size_t i = 0; ( i < count ) && ( i < 16u ); i++ )
    {
        widgets[i].text( first_frame[i] );
    }
}

void text_poll(
    text_widget_t * widgets,
    size_t count
)
{
    ( void )widgets;
    ( void )count;
}

/* The dial on screen: what it was given. Both are faked so the test reads
 * the value the needle is aimed at, not pixels. */
bool dial_has_value;
int32_t dial_value;

void dial_init(
    dial_widget_t * d,
    const dial_cfg_t * cfg,
    uint32_t now_ms
)
{
    ( void )d;
    ( void )now_ms;
    dial_cfg           = cfg;
    page               = NULL; /* a dial replaces any text page */
    last_init_was_dial = true;
    frames_drawn++;
}

void dial_poll(
    dial_widget_t * d,
    uint32_t now_ms,
    bool has_value,
    int32_t value
)
{
    ( void )d;
    ( void )now_ms;
    dial_has_value = has_value;
    dial_value     = value;
}

bool dial_settled( const dial_widget_t * d )
{
    ( void )d;
    return true; /* the power-on sweep ends at once */
}

void step( void )
{
    now++;
    sim_stream();
    ecu_io_poll( now );
    gauge_poll( now );
}

void run( unsigned ms )
{
    for ( unsigned i = 0; i < ms; i++ )
    {
        step();
    }
}

void turn( int32_t clicks )
{
    fake_turn( clicks );
    run( 80u );
}

const char * row( size_t i )
{
    static char buf[TEXT_MAX + 1u];

    buf[0] = '\0';
    if ( ( page != NULL ) && ( i < page_count ) )
    {
        page[i].text( buf );
    }
    return buf;
}

/* The ROM ID key of the ECU being simulated. */
static uint16_t sim_key = ROM_KEY;

const ssm1_profile_t * profile( void )
{
    return ssm1_profile_find( sim_key );
}

int32_t expected( size_t idx )
{
    const ssm1_profile_t * p = profile();

    return ssm1_decode( p->params[idx].info, mem( p->params[idx].addr ) );
}

void sim_reset( uint16_t key )
{
    sim_key    = key;
    sim        = ( sim_t ){ 0 };
    sim.alive  = true;
    sim.rom[0] = ( uint8_t )( key & 0xFFu );
    sim.rom[1] = ( uint8_t )( key >> 8 );
    sim.rom[2] = 0x01u;
    sim.sent   = FRAME_LEN; /* nothing on its way out */
    wire_head  = 0u;
    wire_tail  = 0u;
    wire_free  = 0u;
}

void boot_fresh( uint16_t key )
{
    static const display_pins_t pins = { 0 };

    sim_reset( key );
    ( void )hal_nvm_init();
    if ( ecu_io_init( 0u ) != HAL_STATUS_OK )
    {
        ( void )fputs( "FAIL: the ECU link did not open\n", stderr );
        exit( EXIT_FAILURE );
    }
    ( void )gauge_init( &pins, PUSH_ID, &fake_knob );
}

void boot_remembered(
    uint16_t remembered_key,
    uint32_t page_idx,
    uint16_t ecu_key
)
{
    if ( !nvm_load_file )
    {
        uint32_t profile_value = remembered_key;

        ( void )memset( nvm_items, 0, sizeof( nvm_items ) );
        ( void )hal_nvm_save(
            "ecu_profile", &profile_value, sizeof( profile_value )
        );
        ( void )hal_nvm_save( "param_idx", &page_idx, sizeof( page_idx ) );
        nvm_saves = 0u; /* the seed is not the firmware's doing */
    }
    boot_fresh( ecu_key );
}

void boot( uint16_t key )
{
    boot_remembered( key, 0u, key );
}

size_t reading_page( void )
{
    const ssm1_profile_t * p = profile();
    size_t found             = SIZE_MAX;
    size_t i                 = tx_count - ( tx_count % 4u );

    while ( ( found == SIZE_MAX ) && ( i >= 4u ) )
    {
        i -= 4u;
        if ( tx_log[i] == 0x78u )
        {
            uint16_t addr =
                ( uint16_t )( ( tx_log[i + 1u] << 8 ) | tx_log[i + 2u] );

            for ( size_t k = 0u; k < p->count; k++ )
            {
                if ( p->params[k].addr == addr )
                {
                    found = k;
                }
            }
        }
    }
    return found;
}

size_t find_cmd(
    size_t from,
    uint8_t b0,
    uint8_t b1,
    uint8_t b2
)
{
    size_t found = tx_count;

    for ( size_t i = from; ( found == tx_count ) && ( ( i + 3u ) < tx_count );
          i++ )
    {
        if ( ( tx_log[i] == b0 ) && ( tx_log[i + 1u] == b1 )
             && ( tx_log[i + 2u] == b2 ) )
        {
            found = i;
        }
    }
    return found;
}
