/* A noisy serial line: bytes the UART flags and bytes that never arrive. A
 * reading is shown right or not at all.
 *
 * "run" spoils bytes of a running stream. "ident" spoils them while the ECU is
 * being identified. */
#include "test/minitest.h"
#include "test/sil/harness.h"

/* Runs for ms, checking that the dial never holds a wrong value. Returns how
 * many of those milliseconds it held none. */
static unsigned run_and_count_blanks( unsigned ms )
{
    unsigned blanks = 0u;

    for ( unsigned i = 0u; i < ms; i++ )
    {
        step();
        if ( dial_has_value )
        {
            CHECK_EQ( dial_value, expected( 0 ) );
        }
        else
        {
            blanks++;
        }
    }
    return blanks;
}

static void spoil(
    line_fault_t fault,
    uint8_t pos,
    unsigned frames
)
{
    sim.fault       = fault;
    sim.fault_pos   = pos;
    sim.fault_count = frames;
}

/* REQ LNK-002 */
static void test_one_spoiled_frame_does_not_show( void )
{
    for ( uint8_t pos = 0u; pos < 3u; pos++ )
    {
        spoil( LINE_DROP, pos, 1u );
        CHECK_EQ( run_and_count_blanks( 600u ), 0u );
        CHECK_EQ( sim.fault_count, 0u );
        spoil( LINE_ERROR, pos, 1u );
        CHECK_EQ( run_and_count_blanks( 600u ), 0u );
        CHECK_EQ( sim.fault_count, 0u );
    }
}

/* REQ LNK-001 LNK-003 */
static void test_a_line_that_stays_bad_blanks_the_value_and_recovers( void )
{
    for ( uint8_t pos = 0u; pos < 3u; pos++ )
    {
        spoil( LINE_DROP, pos, 1000u );
        ( void )run_and_count_blanks( 2000u );
        CHECK( !dial_has_value );
        CHECK_EQ( ecu_link(), ECU_LINK_DOWN );

        spoil( LINE_DROP, pos, 0u );
        ( void )run_and_count_blanks( 4000u );
        CHECK( dial_has_value );
        CHECK_EQ( ecu_link(), ECU_LINK_UP );
    }
}

/* A spoiled byte must never turn into another ECU's ROM ID. */
static void test_identification_gets_through_spoiled_frames( void )
{
    bool wrong = false;

    spoil( LINE_DROP, 1u, 4u );
    for ( unsigned i = 0u; i < 8000u; i++ )
    {
        step();
        wrong = wrong || ( ( ecu_id() != 0u ) && ( ecu_id() != 0x013671u ) );
    }
    CHECK( !wrong );
    CHECK_EQ( sim.fault_count, 0u );
    CHECK_EQ( ecu_id(), 0x013671u );
}

int main(
    int argc,
    char ** argv
)
{
    const char * which = ( argc > 1 ) ? argv[1] : "run";

    boot( ROM_KEY );
    if ( strcmp( which, "ident" ) == 0 )
    {
        test_identification_gets_through_spoiled_frames();
    }
    else
    {
        run( 5000u ); /* identified, past the power-on sweep */
        test_one_spoiled_frame_does_not_show();
        test_a_line_that_stays_bad_blanks_the_value_and_recovers();
    }
    return MT_RESULT();
}
