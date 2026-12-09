/* Check that gauge_init logs a knob switch or decoder that cannot be set
 * up. */
#include <string.h>

#include "app/fw_info.h"
#include "dial.h"
#include "ecu.h"
#include "gauge.h"
#include "hal_gpio.h"
#include "hal_log.h"
#include "hal_nvm.h"
#include "minitest.h"
#include "test/fake_popup.h"
#include "test/fake_qdec.h"
#include "text.h"

#define PUSH_ID ( ( hal_gpio_id_t )1u )

size_t ecu_param_count( void )
{
    return 0u;
}

const ecu_param_info_t * ecu_param_info( size_t idx )
{
    ( void )idx;
    return NULL;
}

bool ecu_select_param( size_t idx )
{
    ( void )idx;
    return true;
}

bool ecu_get_value(
    size_t idx,
    int32_t * out
)
{
    ( void )idx;
    ( void )out;
    return false;
}

bool ecu_clear_start( void )
{
    return true;
}

ecu_clear_t ecu_clear_state( void )
{
    return ECU_CLEAR_BUSY;
}

ecu_link_t ecu_link( void )
{
    return ECU_LINK_DOWN;
}

/* The page that shows the firmware version needs one. */
const fw_info_t fw_info = { "9.9.9-test" };

/* 0 until the ECU has identified itself, as the real one reports. */
static uint32_t fake_rom_id;
static uint16_t assumed_with = 0xFFFFu; /* the key the gauge assumed */

uint16_t ecu_assume_profile( uint16_t profile_key )
{
    assumed_with = profile_key;
    return profile_key;
}

uint32_t ecu_id( void )
{
    return fake_rom_id;
}

/* Dashes until identified, as the real ECU layer shows. */
void ecu_id_text(
    char * buf,
    size_t size
)
{
    if ( size > 0u )
    {
        ( void )strncpy(
            buf, ( fake_rom_id == 0u ) ? "--.--.--" : "AB.CD.EF", size - 1u
        );
        buf[size - 1u] = '\0';
    }
}

static bool logged_switch_failed;
static bool logged_knob_failed;
static unsigned log_count;

void hal_log_write( const char * text )
{
    log_count++;
    if ( strcmp( text, "knob switch watch failed" ) == 0 )
    {
        logged_switch_failed = true;
    }
    else if ( strcmp( text, "knob not ready" ) == 0 )
    {
        logged_knob_failed = true;
    }
}

hal_status_t hal_nvm_save(
    const char * key,
    const void * data,
    size_t len
)
{
    ( void )key;
    ( void )data;
    ( void )len;
    return HAL_STATUS_OK;
}

hal_status_t hal_nvm_load(
    const char * key,
    void * data,
    size_t max,
    size_t * len
)
{
    ( void )key;
    ( void )data;
    ( void )max;
    ( void )len;
    return HAL_ERR_INVALID; /* a first run: nothing stored */
}

hal_status_t hal_gpio_open(
    hal_gpio_id_t id,
    hal_gpio_mode_t mode
)
{
    ( void )id;
    ( void )mode;
    return HAL_STATUS_OK;
}

/* The switch's interrupt line is unavailable. */
hal_status_t hal_gpio_watch( hal_gpio_id_t id )
{
    ( void )id;
    return HAL_ERR_IO;
}

bool hal_gpio_take_edge(
    hal_gpio_id_t id,
    bool * level,
    uint32_t * timestamp_ms
)
{
    ( void )id;
    ( void )level;
    ( void )timestamp_ms;
    return false; /* never fed an edge: not what this test checks */
}

hal_status_t display_init( const display_pins_t * pins )
{
    ( void )pins;
    return HAL_STATUS_OK;
}

hal_status_t display_on( void )
{
    return HAL_STATUS_OK;
}

/* A full draw clears the panel to a color first. */
static unsigned text_inits;
static size_t text_init_widgets;

void text_init(
    text_widget_t * widgets,
    size_t count,
    uint16_t page_bg
)
{
    ( void )widgets;
    ( void )page_bg;
    text_inits++;
    text_init_widgets = count;
}

void text_poll(
    text_widget_t * widgets,
    size_t count
)
{
    ( void )widgets;
    ( void )count;
}

void dial_init(
    dial_widget_t * d,
    const dial_cfg_t * cfg,
    uint32_t now_ms
)
{
    ( void )d;
    ( void )cfg;
    ( void )now_ms;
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
    ( void )has_value;
    ( void )value;
}

/* Whether the needle has reached the value it was last given. */
static bool fake_dial_settled;

bool dial_settled( const dial_widget_t * d )
{
    ( void )d;
    return fake_dial_settled;
}

int main( void )
{
    static const display_pins_t pins = { 0 };

    fake_qdec_open_result = HAL_ERR_IO;
    ( void )gauge_init( &pins, PUSH_ID, &fake_knob );

    CHECK( logged_switch_failed );
    CHECK( logged_knob_failed );
    CHECK_EQ( log_count, 2u );

    /* On a first run no ECU is remembered, so the first frame is the info
     * page. It must be drawn in full, which clears the panel, before the
     * panel turns on; otherwise its widgets land on whatever the panel last
     * showed. */
    CHECK_EQ( text_inits, 1u );
    CHECK_EQ( text_init_widgets, 4u );

    return MT_RESULT();
}
