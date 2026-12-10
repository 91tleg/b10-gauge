#include "hil/fixture/sim_core.h"

#include <stdbool.h>

#define CMD_STOP  ( 0x12u )
#define CMD_ID_0  ( 0x00u )
#define CMD_ID_1  ( 0xFFu )
#define CMD_READ  ( 0x78u )
#define CMD_WRITE ( 0xAAu )

#define FRAME_MS       ( 82u )
#define FIRST_FRAME_MS ( 51u )

/* ROM 3672's engine speed: rpm = raw * 25. */
#define RPM_ADDR  ( 0x140Bu )
#define IDLE_RAW  ( 34u )
#define PEAK_RAW  ( 240u )
#define OTHER_RAW ( 0x40u )

#define PULL_MS  ( 10000u )
#define STALL_MS ( 3000u )

static uint32_t rpm_raw(
    scenario_t scn,
    uint32_t t_ms
)
{
    uint32_t raw  = IDLE_RAW;
    uint32_t p    = t_ms % PULL_MS;
    uint32_t half = PULL_MS / 2u;

    if ( scn == SCN_PULL )
    {
        raw = ( p < half )
                  ? ( IDLE_RAW + ( ( ( PEAK_RAW - IDLE_RAW ) * p ) / half ) )
                  : ( IDLE_RAW
                      + ( ( ( PEAK_RAW - IDLE_RAW ) * ( PULL_MS - p ) )
                          / half ) );
    }
    else if ( ( scn == SCN_STALL ) && ( t_ms >= STALL_MS ) )
    {
        raw = 0u;
    }
    else
    {
        /* idle */
    }
    return raw;
}

uint8_t sim_value(
    scenario_t scn,
    uint16_t addr,
    uint32_t t_ms
)
{
    uint32_t raw = OTHER_RAW;

    if ( addr == RPM_ADDR )
    {
        raw = rpm_raw( scn, t_ms );
    }
    return ( uint8_t )raw;
}

void sim_init(
    sim_t * s,
    const uint8_t rom[3],
    scenario_t scn,
    uint32_t now_ms
)
{
    size_t i;

    s->state = SIM_QUIET;
    for ( i = 0u; i < 3u; i++ )
    {
        s->rom[i] = rom[i];
    }
    s->addr     = 0u;
    s->have     = 0u;
    s->next_ms  = now_ms;
    s->start_ms = now_ms;
    s->scenario = scn;
    s->writes   = 0u;
}

/* Returns true when the window holds a command. A read while quiet starts
 * the frame clock. A read while streaming switches the address at the next
 * frame, since the real ECU is free-running. */
static bool run_command(
    sim_t * s,
    uint32_t now_ms
)
{
    const uint8_t * c = s->cmd;
    bool matched      = true;

    if ( ( c[0] == CMD_STOP ) && ( c[1] == 0u ) && ( c[2] == 0u )
         && ( c[3] == 0u ) )
    {
        s->state = SIM_QUIET;
    }
    else if ( ( c[0] == CMD_ID_0 ) && ( c[1] == CMD_ID_1 )
              && ( c[2] == CMD_ID_1 ) && ( c[3] == 0u ) )
    {
        if ( s->state == SIM_STREAM_ADDR )
        {
            s->state = SIM_STREAM_ID;
        }
    }
    else if ( c[0] == CMD_READ )
    {
        if ( s->state == SIM_QUIET )
        {
            s->next_ms = now_ms + FIRST_FRAME_MS;
        }
        s->addr  = ( uint16_t )( ( ( uint16_t )c[1] << 8 ) | c[2] );
        s->state = SIM_STREAM_ADDR;
    }
    else if ( c[0] == CMD_WRITE )
    {
        s->writes++;
    }
    else
    {
        matched = false;
    }
    return matched;
}

void sim_rx(
    sim_t * s,
    uint8_t byte,
    uint32_t now_ms
)
{
    size_t i;

    if ( s->have == SIM_CMD_LEN )
    {
        for ( i = 1u; i < SIM_CMD_LEN; i++ )
        {
            s->cmd[i - 1u] = s->cmd[i];
        }
        s->have = ( uint8_t )( SIM_CMD_LEN - 1u );
    }
    s->cmd[s->have] = byte;
    s->have++;
    if ( ( s->have == SIM_CMD_LEN ) && run_command( s, now_ms ) )
    {
        s->have = 0u;
    }
}

size_t sim_poll(
    sim_t * s,
    uint32_t now_ms,
    uint8_t out[3]
)
{
    size_t n = 0u;

    if ( ( s->state != SIM_QUIET )
         && ( ( int32_t )( now_ms - s->next_ms ) >= 0 ) )
    {
        if ( s->state == SIM_STREAM_ID )
        {
            out[0] = s->rom[0];
            out[1] = s->rom[1];
            out[2] = s->rom[2];
        }
        else
        {
            out[0] = ( uint8_t )( s->addr >> 8 );
            out[1] = ( uint8_t )( s->addr & 0xFFu );
            out[2] = sim_value( s->scenario, s->addr, now_ms - s->start_ms );
        }
        n = 3u;
        s->next_ms += FRAME_MS;
        if ( ( int32_t )( now_ms - s->next_ms ) >= 0 )
        {
            s->next_ms = now_ms + FRAME_MS;
        }
    }
    return n;
}
