/* Moving between pages: what goes over the wire when the knob is turned, and
 * the scales the dials and number pages end up with. */
#include "test/minitest.h"
#include "test/sil/harness.h"

/* REQ ECU-005 */
static void test_a_turn_stops_the_stream_and_reads_the_new_parameter( void )
{
    size_t before = tx_count;
    size_t stop;
    size_t read;
    const ssm1_param_t * speed = &profile()->params[1];
    char text[TEXT_MAX + 1u];

    turn( 1 );
    run( 1500u );
    stop = find_cmd( before, 0x12u, 0x00u, 0x00u );
    read = find_cmd(
        before, 0x78u, ( uint8_t )( speed->addr >> 8 ), ( uint8_t )speed->addr
    );
    CHECK( stop < tx_count );
    CHECK( read < tx_count );
    CHECK( stop < read ); /* stop first, then the new read */
    CHECK( ( tx_time[read] - tx_time[stop] ) >= 80u ); /* after the silence */

    /* The speed has no dial, so it is a number page: name, value, unit. */
    CHECK( strcmp( row( 0 ), ecu_param_info( 1 )->name ) == 0 );
    ( void )fmt_value(
        text, sizeof( text ), ecu_param_info( 1 ), expected( 1 )
    );
    CHECK( strcmp( row( 1 ), text ) == 0 );
}

static void test_the_number_page_follows_a_changing_reading( void )
{
    char before[TEXT_MAX + 1u];
    char text[TEXT_MAX + 1u];

    ( void )strncpy( before, row( 1 ), TEXT_MAX );
    before[TEXT_MAX] = '\0';
    sim.offset       = 25u;
    run( 500u );
    ( void )fmt_value(
        text, sizeof( text ), ecu_param_info( 1 ), expected( 1 )
    );
    CHECK( strcmp( row( 1 ), before ) != 0 );
    CHECK( strcmp( row( 1 ), text ) == 0 );
}

static void test_rpm_is_digits_and_coolant_dial_gets_the_right_scale( void )
{
    char text[TEXT_MAX + 1u];

    turn( 1 ); /* engine speed: digits, no dial */
    run( 1500u );
    CHECK( page != NULL );
    CHECK( strcmp( row( 0 ), ecu_param_info( 2 )->name ) == 0 );
    ( void )fmt_value(
        text, sizeof( text ), ecu_param_info( 2 ), expected( 2 )
    );
    CHECK( strcmp( row( 1 ), text ) == 0 );

    turn( 1 ); /* coolant, whole F on this ECU: the dial wants tenths */
    run( 1500u );
    CHECK( strcmp( dial_cfg->label, "COOLANT" ) == 0 );
    CHECK( dial_has_value );
    CHECK_EQ( dial_value, expected( 3 ) * 10 );
}

int main( void )
{
    boot( ROM_KEY );
    run( 3000u ); /* identified, on the first page */
    test_a_turn_stops_the_stream_and_reads_the_new_parameter();
    test_the_number_page_follows_a_changing_reading();
    test_rpm_is_digits_and_coolant_dial_gets_the_right_scale();
    return MT_RESULT();
}
