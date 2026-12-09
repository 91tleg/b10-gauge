#include "ssm1_romid.h"

void ssm1_romid_init( ssm1_romid_t * p )
{
    *p = ( ssm1_romid_t ){ 0 };
}

void ssm1_romid_error( ssm1_romid_t * p )
{
    p->len = 0;
}

/* Our own ROM ID command, echoed back, looks like the candidate 00 ff ff.
 */
#define ECHO_CAND ( 0xFFFF00u )

/* True if the window looks like the stream's own frames (ff fe xx) after a
 * lost or extra byte. A stream with one byte missing or added repeats the
 * same false ID every time that happens. A real reply does not hold a second
 * frame header, and its ID is not the bytes just before it turned round. */
static bool looks_like_stream( const uint8_t * w )
{
    bool turned =
        ( ( w[3] == w[1] ) && ( w[4] == w[2] ) && ( w[5] == w[0] ) )
        || ( ( w[3] == w[2] ) && ( w[4] == w[0] ) && ( w[5] == w[1] ) );
    bool header_in_xx = ( w[2] == 0xFFu ) && ( w[3] == 0xFEu );
    bool header_in_id = ( w[4] == 0xFFu ) && ( w[5] == 0xFEu );

    return turned || header_in_xx || header_in_id;
}

/* ff fe xx, then the same three bytes twice. */
static bool is_reply( const uint8_t * w )
{
    bool header   = ( w[0] == 0xFFu ) && ( w[1] == 0xFEu );
    bool repeated = ( w[6] == w[3] ) && ( w[7] == w[4] ) && ( w[8] == w[5] );

    /* r0 == 0xff is more likely the start of the next header */
    return header && repeated && ( w[3] != 0xFFu ) && !looks_like_stream( w );
}

bool ssm1_romid_feed(
    ssm1_romid_t * p,
    uint8_t byte,
    uint32_t * id
)
{
    bool got = false;

    p->win[p->len] = byte;
    p->len++;
    if ( p->len == SSM1_ROMID_WIN )
    {
        uint32_t cand = ( uint32_t )p->win[3] | ( ( uint32_t )p->win[4] << 8 )
                        | ( ( uint32_t )p->win[5] << 16 );

        if ( is_reply( p->win ) && ( cand != ECHO_CAND ) )
        {
            *id    = cand;
            got    = true;
            p->len = 0;
        }
        else
        {
            for ( uint8_t i = 1; i < SSM1_ROMID_WIN; i++ )
            {
                p->win[i - 1u] = p->win[i];
            }
            p->len = SSM1_ROMID_WIN - 1u;
        }
    }
    return got;
}
