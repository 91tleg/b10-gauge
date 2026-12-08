#include <string.h>

#include "lib/fmt/fmt.h"
#include "test/minitest.h"

static const ecu_param_info_t rpm = {
    .name          = "Engine Speed",
    .unit          = "rpm",
    .unit_neg      = NULL,
    .decode        = ECU_DEC_LINEAR,
    .scale_num     = 25,
    .scale_den     = 1,
    .offset        = 0,
    .decimals      = 0,
    .lookup        = NULL,
    .flags         = NULL,
    .flag_count    = 0,
    .trouble_codes = false
};
static const ecu_param_info_t volt = {
    .name          = "System Voltage",
    .unit          = "V",
    .unit_neg      = NULL,
    .decode        = ECU_DEC_LINEAR,
    .scale_num     = 8,
    .scale_den     = 1,
    .offset        = 0,
    .decimals      = 2,
    .lookup        = NULL,
    .flags         = NULL,
    .flag_count    = 0,
    .trouble_codes = false
};
static const ecu_param_info_t boost = {
    .name          = "Boost/Vacuum",
    .unit          = "psi",
    .unit_neg      = "inHg",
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
static const ecu_param_info_t flags = {
    .name          = "Input Switches",
    .unit          = "",
    .unit_neg      = NULL,
    .decode        = ECU_DEC_FLAGS,
    .scale_num     = 1,
    .scale_den     = 1,
    .offset        = 0,
    .decimals      = 0,
    .lookup        = NULL,
    .flags         = NULL,
    .flag_count    = 0,
    .trouble_codes = false
};

static bool
is( const ecu_param_info_t * info,
    int32_t v,
    const char * want )
{
    char b[32];
    size_t n = fmt_value( b, sizeof( b ), info, v );

    return ( strcmp( b, want ) == 0 ) && ( n == strlen( want ) );
}

static void test_values( void )
{
    CHECK( is( &rpm, 0, "0" ) );
    CHECK( is( &rpm, 1000, "1000" ) );
    CHECK( is( &rpm, -7, "-7" ) );
    CHECK( is( &volt, 1400, "14.00" ) );
    CHECK( is( &volt, 5, "0.05" ) ); /* leading zeros after the point */
    CHECK( is( &volt, 0, "0.00" ) );
    CHECK( is( &volt, -5, "-0.05" ) );
    CHECK( is( &volt, -1234, "-12.34" ) );
    CHECK( is( &boost, 48, "0.048" ) );
    CHECK( is( &rpm, 2147483647, "2147483647" ) );
    CHECK( is( &rpm, ( int32_t )0x80000000, "-2147483648" ) );
    CHECK( is( &flags, 0xA5, "0xA5" ) );
    CHECK( is( &flags, 0x00, "0x00" ) );
}

/* Every size from 0 up: never overruns, and it is all or nothing. */
static void check_every_size(
    const ecu_param_info_t * info,
    int32_t value,
    const char * want
)
{
    char guard[40];

    for ( size_t max = 0; max < 20; max++ )
    {
        size_t n;

        memset( guard, 0x5A, sizeof( guard ) );
        n = fmt_value( guard, max, info, value );
        if ( max > strlen( want ) )
        {
            CHECK_EQ( n, strlen( want ) );
            CHECK( strcmp( guard, want ) == 0 );
        }
        else
        {
            CHECK_EQ( n, 0 );
            if ( max > 0 )
            {
                CHECK( guard[0] == '\0' );
            }
        }
        for ( size_t i = max; i < sizeof( guard ); i++ )
        {
            CHECK( ( unsigned char )guard[i] == 0x5A );
        }
    }
}

static void test_never_overruns( void )
{
    check_every_size( &rpm, ( int32_t )0x80000000, "-2147483648" );
    check_every_size( &volt, -1234, "-12.34" );
    check_every_size( &flags, 0xA5, "0xA5" );
}

int main( void )
{
    test_values();
    test_never_overruns();
    return MT_RESULT();
}
