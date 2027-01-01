/* Check switching between the boost/voltage dials and the digital screen. */
#include <string.h>

#include "app/fw_info.h"
#include "lib/ui/dial.h"
#include "lib/ecu/ecu.h"
#include "app/gauge.h"
#include "hal/hal_gpio.h"
#include "hal/hal_log.h"
#include "hal/hal_nvm.h"
#include "test/fake_popup.h"
#include "test/fake_qdec.h"
#include "test/minitest.h"
#include "lib/ui/text.h"

#define PUSH_ID ( ( hal_gpio_id_t )1u )

/* idx 0: boost/vacuum (dial). idx 1: system voltage (dial). idx 2: an ordinary
 * linear parameter (digital only). */
#define BOOST_IDX 0u
#define VOLT_IDX  1u
#define LOAD_IDX  2u

static size_t selected         = BOOST_IDX;
static int32_t boost_raw_value = 15250; /* milli-psi: 15.250 psi */
static int32_t volt_raw_value  = 1425;  /* hundredths of a volt */
static bool value_available    = true;
/* Another parameter, left over from the page before, still has a fresh value.
 */
static bool other_also_fresh;
static bool extra_params;
size_t ecu_param_count( void )
{
    return extra_params ? 10u : 3u;
}

const ecu_param_info_t * ecu_param_info( size_t idx )
{
    static const ecu_param_info_t boost_info = {
        .name          = "Boost/Vacuum",
        .unit          = "psi",
        .unit_neg      = "inHg",
        .role          = ECU_ROLE_BOOST,
        .decode        = ECU_DEC_BOOST,
        .scale_num     = 1,
        .scale_den     = 1,
        .offset        = 0,
        .decimals      = 3,
        .lookup        = NULL,
        .flags         = NULL,
        .flag_count    = 0,
        .trouble_codes = false
    };
    static const ecu_param_info_t load_info = {
        .name          = "Load",
        .unit          = "",
        .unit_neg      = NULL,
        .decode        = ECU_DEC_LINEAR,
        .scale_num     = 1,
        .scale_den     = 1,
        .offset        = 0,
        .decimals      = 0,
        .lookup        = NULL,
        .flags         = NULL,
        .flag_count    = 0,
        .trouble_codes = false
    };
    static const ecu_param_info_t coolant_whole = {
        .name     = "Coolant Temp",
        .unit     = "F",
        .decimals = 0,
        .role     = ECU_ROLE_COOLANT
    };
    static const ecu_param_info_t coolant_tenths = {
        .name     = "Coolant Temp",
        .unit     = "F",
        .decimals = 1,
        .role     = ECU_ROLE_COOLANT
    };
    static const ecu_param_info_t voltage = {
        .name     = "System Voltage",
        .unit     = "V",
        .decimals = 2,
        .role     = ECU_ROLE_VOLTAGE
    };
    static const ecu_param_info_t o2 = {
        .name = "Oxygen Sensor", .unit = "V", .decimals = 2, .role = ECU_ROLE_O2
    };
    static const ecu_param_info_t o2_lookalike = {
        .name = "Oxygen Sensor", .unit = "V", .decimals = 3, .role = ECU_ROLE_O2
    };
    /* A protocol may word its names its own way: the role is what counts. */
    static const ecu_param_info_t coolant_renamed = {
        .name = "ECT", .unit = "F", .decimals = 0, .role = ECU_ROLE_COOLANT
    };
    /* The name alone, with no role, is not a coolant dial. */
    static const ecu_param_info_t coolant_name_only = {
        .name     = "Coolant Temp",
        .unit     = "F",
        .decimals = 0,
        .role     = ECU_ROLE_NONE
    };
    const ecu_param_info_t * info = NULL;

    if ( idx == BOOST_IDX )
    {
        info = &boost_info;
    }
    else if ( idx == VOLT_IDX )
    {
        info = &voltage;
    }
    else if ( idx == LOAD_IDX )
    {
        info = &load_info;
    }
    else if ( extra_params && ( idx == 3u ) )
    {
        info = &coolant_whole;
    }
    else if ( extra_params && ( idx == 4u ) )
    {
        info = &coolant_tenths;
    }
    else if ( extra_params && ( idx == 5u ) )
    {
        info = &voltage;
    }
    else if ( extra_params && ( idx == 6u ) )
    {
        info = &o2;
    }
    else if ( extra_params && ( idx == 7u ) )
    {
        info = &o2_lookalike;
    }
    else if ( extra_params && ( idx == 8u ) )
    {
        info = &coolant_renamed;
    }
    else if ( extra_params && ( idx == 9u ) )
    {
        info = &coolant_name_only;
    }
    else
    {
        /* out of range: NULL */
    }
    return info;
}

bool ecu_select_param( size_t idx )
{
    selected = idx;
    return true;
}

bool ecu_get_value(
    size_t idx,
    int32_t * out
)
{
    bool found = ( value_available && ( idx == selected ) )
                 || ( other_also_fresh && ( idx != selected ) );

    if ( found )
    {
        *out = ( idx == BOOST_IDX ) ? boost_raw_value : volt_raw_value;
        if ( idx == 3u )
        {
            *out = 180;
        }
        else if ( idx == 4u )
        {
            *out = 1805;
        }
        else if ( idx == 5u )
        {
            *out = 1425;
        }
        else if ( idx == 6u )
        {
            *out = 45; /* hundredths of a volt */
        }
        else if ( ( idx == 8u ) || ( idx == 9u ) )
        {
            *out = 180;
        }
        else
        { /* Existing fake readings. */
        }
    }
    return found;
}

static unsigned clear_starts;

bool ecu_clear_start( void )
{
    clear_starts++;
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

void hal_log_write( const char * text )
{
    ( void )text;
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

/* A gauge that has run before: every stored value reads as 0, so the first
 * profile and its first page are remembered and the gauge opens on that
 * page. */
hal_status_t hal_nvm_load(
    const char * key,
    void * data,
    size_t max,
    size_t * len
)
{
    uint32_t zero = 0u;

    ( void )key;
    ( void )memcpy(
        data, &zero, ( max < sizeof( zero ) ) ? max : sizeof( zero )
    );
    *len = sizeof( zero );
    return ( max >= sizeof( zero ) ) ? HAL_STATUS_OK : HAL_ERR_INVALID;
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

hal_status_t hal_gpio_watch( hal_gpio_id_t id )
{
    ( void )id;
    return HAL_STATUS_OK;
}

typedef struct
{
    bool level;
    bool pending;
    uint32_t timestamp_ms;
} fake_edge_t;

static fake_edge_t push_edge;

bool hal_gpio_take_edge(
    hal_gpio_id_t id,
    bool * level,
    uint32_t * timestamp_ms
)
{
    bool had_edge = ( id == PUSH_ID ) && push_edge.pending;

    if ( had_edge )
    {
        *level            = push_edge.level;
        *timestamp_ms     = push_edge.timestamp_ms;
        push_edge.pending = false;
    }
    return had_edge;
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

static unsigned text_init_count;
static unsigned dial_init_count;
static bool last_dial_has_value;
static int32_t last_dial_value;

void text_init(
    text_widget_t * widgets,
    size_t count,
    uint16_t page_bg
)
{
    ( void )widgets;
    ( void )count;
    ( void )page_bg;
    text_init_count++;
}

void text_poll(
    text_widget_t * widgets,
    size_t count
)
{
    ( void )widgets;
    ( void )count;
}

static const dial_cfg_t * last_dial_cfg;

void dial_init(
    dial_widget_t * d,
    const dial_cfg_t * cfg,
    uint32_t now_ms
)
{
    ( void )d;
    ( void )now_ms;
    dial_init_count++;
    last_dial_cfg = cfg;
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
    last_dial_has_value = has_value;
    last_dial_value     = value;
}

/* Whether the needle has reached the value it was last given. */
static bool fake_dial_settled;

bool dial_settled( const dial_widget_t * d )
{
    ( void )d;
    return fake_dial_settled;
}

static uint32_t now;

static void tick( uint32_t delta_ms )
{
    now += delta_ms;
    gauge_poll( now );
}

/* One click to the right, and the loop passes that show the page. */
static void turn_right( void )
{
    fake_turn( 1 );
    tick( 1 );
    tick( 35 );
}

static void push( bool level )
{
    push_edge.level        = level;
    push_edge.timestamp_ms = now;
    push_edge.pending      = true;
}

int main( void )
{
    static const display_pins_t pins = { 0 };
    const dial_cfg_t * boost_cfg;
    const dial_cfg_t * volt_cfg;
    const dial_cfg_t * coolant_cfg;
    const dial_cfg_t * o2_cfg;

    ( void )gauge_init( &pins, PUSH_ID, &fake_knob );

    /* The first frame is the saved page itself, the boost dial, and not a
     * number screen that a dial replaces a moment later. */
    CHECK_EQ( dial_init_count, 1u );
    CHECK_EQ( text_init_count, 0u );
    boost_cfg = last_dial_cfg;

    /* The power-on sweep starts at rest with the first frame, and the dial is
     * not drawn again as it runs. */
    CHECK( last_dial_has_value );
    CHECK_EQ( last_dial_value, 0 );
    tick( 1 );
    CHECK_EQ( dial_init_count, 1u );
    CHECK_EQ( text_init_count, 0u );
    CHECK( last_dial_has_value );

    /* It aims at full scale (boost tops out at 30), then the bottom, then
     * rest, a whole scale per second, and only then the reading is used. */
    fake_dial_settled = true; /* the needle keeps up */
    {
        int32_t peak     = last_dial_value;
        int32_t trough   = last_dial_value;
        bool peak_first  = false;
        bool reading_now = false;

        for ( int i = 0; ( i < 40 ) && !reading_now; i++ )
        {
            tick( 100 );
            if ( last_dial_value > peak )
            {
                peak = last_dial_value;
            }
            if ( last_dial_value < trough )
            {
                trough     = last_dial_value;
                peak_first = ( peak == 30000 );
            }
            reading_now = ( last_dial_value == 15250 );
        }
        CHECK_EQ( peak, 30000 );
        CHECK_EQ( trough, -30000 );
        CHECK( peak_first );  /* the top came before the bottom */
        CHECK( reading_now ); /* in about two seconds, 40 polls at most */
    }
    CHECK( last_dial_has_value );
    CHECK_EQ( last_dial_value, 15250 ); /* the ECU's milli-psi, every digit */

    /* Staying on the same parameter must not re-enter the dial. */
    tick( 1 );
    CHECK_EQ( dial_init_count, 1u );

    /* A click selects the voltage: also a dial, but a different one. */
    turn_right(); /* idx 0 -> 1 */
    CHECK_EQ( selected, VOLT_IDX );
    CHECK_EQ( text_init_count, 0u ); /* still no digital screen */
    CHECK_EQ( dial_init_count, 2u );
    CHECK_EQ( last_dial_value, 1425 ); /* the ECU's own hundredths of a volt */
    volt_cfg = last_dial_cfg;
    CHECK( volt_cfg != boost_cfg );

    /* The page just left is still fresh for a while. The dial must show its
     * own parameter, which has nothing, not that one's reading. */
    value_available  = false;
    other_also_fresh = true;
    tick( 1 );
    CHECK( !last_dial_has_value );
    other_also_fresh = false;
    value_available  = true;
    tick( 1 );
    CHECK( last_dial_has_value );

    /* A click selects load: not a dial, back to digital. */
    turn_right();
    CHECK_EQ( selected, LOAD_IDX );
    CHECK_EQ( text_init_count, 1u );
    CHECK_EQ( dial_init_count, 2u );

    /* After the last parameter comes the info page, drawn as its own page;
     * the selected parameter stays the last one. */
    turn_right();
    CHECK_EQ( selected, LOAD_IDX );
    CHECK_EQ( text_init_count, 2u );

    /* One more wraps back to the boost dial. */
    turn_right();
    CHECK_EQ( selected, BOOST_IDX );
    CHECK_EQ( dial_init_count, 3u );
    CHECK( last_dial_cfg == boost_cfg );

    /* A long push on a dial saves, but the dial stays up: no number page
     * takes its place and the needle is not put back at rest. Frames are
     * counted through the hold, the notice time and the release. There are
     * no trouble codes here, so no clear starts. */
    push( true );
    tick( 1 );
    tick( 35 );
    tick( 2100 ); /* past the 2 s hold: one event a pass, the hold ... */
    tick( 1 );    /* ... then the long push */
    CHECK_EQ( clear_starts, 0u );
    CHECK_EQ( text_init_count, 2u );
    CHECK_EQ( dial_init_count, 3u );
    tick( 1500 ); /* past the 1 s the notice used to last */
    CHECK_EQ( text_init_count, 2u );
    CHECK_EQ( dial_init_count, 3u );
    push( false );
    tick( 1 );
    tick( 35 );
    CHECK_EQ( selected, BOOST_IDX ); /* a hold does not move the page */
    CHECK_EQ( dial_init_count, 3u );
    CHECK_EQ( text_init_count, 2u );

    extra_params = true;
    turn_right(); /* RPM */
    turn_right(); /* load */
    turn_right(); /* whole F */
    CHECK_EQ( last_dial_cfg->style, DIAL_STYLE_UPPER_ARC );
    coolant_cfg = last_dial_cfg;
    CHECK_EQ( last_dial_value, 1800 );
    turn_right(); /* tenths F */
    CHECK_EQ( last_dial_value, 1805 );
    turn_right(); /* hundredths V */
    CHECK_EQ( last_dial_cfg->style, DIAL_STYLE_UPPER_ARC );
    CHECK_EQ( last_dial_value, 1425 );
    turn_right(); /* the oxygen sensor, in hundredths of a volt */
    CHECK_EQ( last_dial_cfg->style, DIAL_STYLE_UPPER_ARC );
    CHECK_EQ( last_dial_value, 45 );
    CHECK( strcmp( last_dial_cfg->label, "O2" ) == 0 );
    o2_cfg = last_dial_cfg;
    {
        unsigned texts_before = text_init_count;

        turn_right(); /* the same name with other decimals is not that dial */
        CHECK_EQ( text_init_count, texts_before + 1u );
    }

    /* The dial follows the role, not the name. */
    turn_right(); /* "ECT": another name, but the coolant role */
    CHECK( last_dial_cfg == coolant_cfg );
    {
        unsigned texts_before = text_init_count;

        turn_right(); /* "Coolant Temp" with no role gets the number page */
        CHECK_EQ( text_init_count, texts_before + 1u );
    }

    /* A short push changes the theme, and every dial takes it. */
    {
        uint16_t light = boost_cfg->face_bg;

        /* The style supplies every color; the configs hold none of their own.
         */
        CHECK_EQ( light, 0xEF5Bu );
        CHECK_EQ( boost_cfg->tick_fg, 0x632Cu );
        CHECK_EQ( boost_cfg->needle_fg, 0xF922u );
        CHECK_EQ( coolant_cfg->needle_fg, 0xF922u );
        CHECK_EQ( volt_cfg->needle_fg, 0xF922u );
        CHECK_EQ( o2_cfg->needle_fg, 0xF922u );

        push( true );
        tick( 1 );
        tick( 35 );
        push( false );
        tick( 1 );
        tick( 35 );
        CHECK( boost_cfg->face_bg != light );
        CHECK_EQ( volt_cfg->face_bg, boost_cfg->face_bg );
        CHECK_EQ( coolant_cfg->face_bg, boost_cfg->face_bg );
        CHECK_EQ( o2_cfg->face_bg, boost_cfg->face_bg );
        CHECK_EQ( volt_cfg->tick_fg, boost_cfg->tick_fg );
        CHECK_EQ( coolant_cfg->tick_fg, boost_cfg->tick_fg );
        CHECK_EQ( o2_cfg->tick_fg, boost_cfg->tick_fg );
        CHECK_EQ( boost_cfg->face_bg, 0x0000u );
        CHECK_EQ( boost_cfg->tick_fg, 0x9CD3u );
        CHECK_EQ( boost_cfg->needle_fg, 0xF922u );
        CHECK_EQ( coolant_cfg->needle_fg, 0xF922u );
        CHECK_EQ( volt_cfg->needle_fg, 0xF922u );
        CHECK_EQ( o2_cfg->needle_fg, 0xF922u );
    }

    return MT_RESULT();
}
