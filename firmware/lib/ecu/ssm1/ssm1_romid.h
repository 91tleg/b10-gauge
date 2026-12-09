/* ROM ID parser. After the ROM ID command the ECU finishes the frame it was
 * sending, "ff fe xx", then repeats the three ID bytes "r0 r1 r2" with no
 * header until it is stopped. The reply is therefore
 * "ff fe xx r0 r1 r2 r0 r1 r2", and the ID is confirmed when it comes round
 * a second time. */
#ifndef SSM1_ROMID_H
#define SSM1_ROMID_H

#include <stdbool.h>
#include <stdint.h>

#define SSM1_ROMID_WIN ( 9u )

typedef struct
{
    uint8_t win[SSM1_ROMID_WIN];
    uint8_t len;
} ssm1_romid_t;

void ssm1_romid_init( ssm1_romid_t * p );
/* The last byte had a parity/framing error. */
void ssm1_romid_error( ssm1_romid_t * p );
/* True when an ID is confirmed; *id = r0 | r1 << 8 | r2 << 16. */
bool ssm1_romid_feed(
    ssm1_romid_t * p,
    uint8_t byte,
    uint32_t * id
);

#endif /* SSM1_ROMID_H */
