#include <stdint.h>
#include <string.h>

#include "hil/fixture/sim_core.h"
#include "test/minitest.h"

#define ROM_3672 { 0x72u, 0x36u, 0x00u }
#define MAX_LOG  ( 64u )

typedef struct
{
    uint32_t at[MAX_LOG];
    uint8_t bytes[MAX_LOG][3];
    size_t count;
} log_t;

static void feed(
    sim_t * s,
    const uint8_t * b,
    size_t n,
    uint32_t now
)
{
    size_t i;

    for ( i = 0u; i < n; i++ )
    {
        sim_rx( s, b[i], now );
    }
}

/* Polls every millisecond from a to b, inclusive, and records the frames. */
static void
run( sim_t * s,
     uint32_t a,
     uint32_t b,
     log_t * log )
{
    uint32_t t;
    uint8_t out[3];

    for ( t = a; t != ( b + 1u ); t++ )
    {
        if ( ( sim_poll( s, t, out ) == 3u ) && ( log->count < MAX_LOG ) )
        {
            log->at[log->count] = t;
            memcpy( log->bytes[log->count], out, 3u );
            log->count++;
        }
    }
}

static const uint8_t READ_ID[]  = { 0x78u, 0xFFu, 0xFEu, 0x00u };
static const uint8_t ASK_ID[]   = { 0x00u, 0xFFu, 0xFFu, 0x00u };
static const uint8_t STOP[]     = { 0x12u, 0x00u, 0x00u, 0x00u };
static const uint8_t READ_RPM[] = { 0x78u, 0x14u, 0x0Bu, 0x00u };
static const uint8_t WRITE[]    = { 0xAAu, 0x16u, 0x50u, 0xFFu };

static void test_the_id_stream_follows_a_read_and_ends_at_a_stop( void )
{
    const uint8_t rom[3] = ROM_3672;
    sim_t s;
    log_t log = { { 0 }, { { 0 } }, 0u };

    sim_init( &s, rom, SCN_IDLE, 0u );
    feed( &s, READ_ID, 4u, 0u );
    run( &s, 0u, 200u, &log );
    CHECK_EQ( log.count, 2u );
    CHECK_EQ( log.at[0], 51u );
    CHECK_EQ( log.at[1], 133u );
    CHECK_EQ( log.bytes[0][0], 0xFFu );
    CHECK_EQ( log.bytes[0][1], 0xFEu );

    feed( &s, ASK_ID, 4u, 200u );
    log.count = 0u;
    run( &s, 201u, 400u, &log );
    CHECK_EQ( log.count, 3u );
    CHECK_EQ( log.at[0], 215u );
    CHECK_EQ( log.at[2], 379u );
    CHECK( memcmp( log.bytes[1], rom, 3u ) == 0 );

    feed( &s, STOP, 4u, 400u );
    log.count = 0u;
    run( &s, 401u, 900u, &log );
    CHECK_EQ( log.count, 0u );
}

static void test_the_id_request_is_ignored_unless_streaming( void )
{
    const uint8_t rom[3] = ROM_3672;
    sim_t s;
    log_t log = { { 0 }, { { 0 } }, 0u };

    sim_init( &s, rom, SCN_IDLE, 0u );
    feed( &s, ASK_ID, 4u, 0u );
    run( &s, 0u, 500u, &log );
    CHECK_EQ( log.count, 0u );
    CHECK( s.state == SIM_QUIET );
}

static void test_frames_come_every_82_ms( void )
{
    const uint8_t rom[3] = ROM_3672;
    sim_t s;
    log_t log = { { 0 }, { { 0 } }, 0u };
    size_t i;

    sim_init( &s, rom, SCN_IDLE, 0u );
    feed( &s, READ_RPM, 4u, 0u );
    run( &s, 0u, 1000u, &log );
    CHECK_EQ( log.count, 12u );
    for ( i = 1u; i < log.count; i++ )
    {
        CHECK_EQ( log.at[i] - log.at[i - 1u], 82u );
    }
    CHECK_EQ( log.bytes[0][0], 0x14u );
    CHECK_EQ( log.bytes[0][1], 0x0Bu );
    CHECK_EQ( log.bytes[0][2], 34u );
}

static void test_junk_before_a_command_and_a_split_command_still_parse( void )
{
    const uint8_t rom[3]  = ROM_3672;
    const uint8_t junk[]  = { 0x01u, 0x02u, 0x03u };
    const uint8_t bit_a[] = { 0x78u, 0x14u };
    const uint8_t bit_b[] = { 0x0Bu, 0x00u };
    sim_t s;
    log_t log = { { 0 }, { { 0 } }, 0u };

    sim_init( &s, rom, SCN_IDLE, 0u );
    feed( &s, junk, 3u, 0u );
    feed( &s, bit_a, 2u, 0u );
    run( &s, 0u, 10u, &log );
    feed( &s, bit_b, 2u, 11u );
    run( &s, 11u, 100u, &log );
    CHECK_EQ( log.count, 1u );
    CHECK_EQ( log.at[0], 62u );
    CHECK_EQ( log.bytes[0][1], 0x0Bu );
}

static void test_a_write_is_counted_and_changes_nothing( void )
{
    const uint8_t rom[3] = ROM_3672;
    sim_t s;
    log_t log = { { 0 }, { { 0 } }, 0u };

    sim_init( &s, rom, SCN_IDLE, 0u );
    feed( &s, READ_RPM, 4u, 0u );
    feed( &s, WRITE, 4u, 10u );
    CHECK_EQ( s.writes, 1u );
    CHECK( s.state == SIM_STREAM_ADDR );
    run( &s, 0u, 300u, &log );
    CHECK_EQ( log.count, 4u );
}

static void test_a_new_read_switches_the_address_at_the_next_frame( void )
{
    const uint8_t rom[3]  = ROM_3672;
    const uint8_t other[] = { 0x78u, 0x14u, 0x04u, 0x00u };
    sim_t s;
    log_t log = { { 0 }, { { 0 } }, 0u };

    sim_init( &s, rom, SCN_IDLE, 0u );
    feed( &s, READ_RPM, 4u, 0u );
    run( &s, 0u, 60u, &log );
    feed( &s, other, 4u, 60u );
    run( &s, 61u, 200u, &log );
    CHECK_EQ( log.count, 2u );
    CHECK_EQ( log.at[1], 133u );
    CHECK_EQ( log.bytes[1][1], 0x04u );
}

static void test_a_clock_that_wraps_keeps_the_frame_spacing( void )
{
    const uint8_t rom[3] = ROM_3672;
    const uint32_t start = 0xFFFFFF00u;
    sim_t s;
    log_t log = { { 0 }, { { 0 } }, 0u };
    size_t i;

    sim_init( &s, rom, SCN_IDLE, start );
    feed( &s, READ_RPM, 4u, start );
    run( &s, start, start + 1000u, &log );
    CHECK_EQ( log.count, 12u );
    for ( i = 1u; i < log.count; i++ )
    {
        CHECK_EQ( log.at[i] - log.at[i - 1u], 82u );
    }
}

static void test_the_scenarios_move_the_rpm_as_named( void )
{
    uint32_t t;

    CHECK_EQ( sim_value( SCN_IDLE, 0x140Bu, 0u ), 34u );
    CHECK_EQ( sim_value( SCN_IDLE, 0x140Bu, 7777u ), 34u );
    CHECK_EQ( sim_value( SCN_PULL, 0x140Bu, 0u ), 34u );
    CHECK( sim_value( SCN_PULL, 0x140Bu, 2500u ) > 34u );
    CHECK_EQ( sim_value( SCN_PULL, 0x140Bu, 5000u ), 240u );
    CHECK( sim_value( SCN_PULL, 0x140Bu, 7500u ) < 240u );
    CHECK_EQ( sim_value( SCN_PULL, 0x140Bu, 10000u ), 34u );
    CHECK_EQ( sim_value( SCN_STALL, 0x140Bu, 2999u ), 34u );
    CHECK_EQ( sim_value( SCN_STALL, 0x140Bu, 3000u ), 0u );
    CHECK_EQ( sim_value( SCN_IDLE, 0x1404u, 0u ), 0x40u );
    for ( t = 0u; t < 10000u; t += 250u )
    {
        CHECK_EQ(
            sim_value( SCN_PULL, 0x140Bu, t ), sim_value( SCN_PULL, 0x140Bu, t )
        );
    }
}

int main( void )
{
    test_the_id_stream_follows_a_read_and_ends_at_a_stop();
    test_the_id_request_is_ignored_unless_streaming();
    test_frames_come_every_82_ms();
    test_junk_before_a_command_and_a_split_command_still_parse();
    test_a_write_is_counted_and_changes_nothing();
    test_a_new_read_switches_the_address_at_the_next_frame();
    test_a_clock_that_wraps_keeps_the_frame_spacing();
    test_the_scenarios_move_the_rpm_as_named();
    return MT_RESULT();
}
