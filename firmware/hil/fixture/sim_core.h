/* The simulated ECU's protocol and scenarios, with no hardware calls: bytes
 * and time go in, frames come out. */
#ifndef SIM_CORE_H
#define SIM_CORE_H

#include <stddef.h>
#include <stdint.h>

#define SIM_CMD_LEN ( 4u )

typedef enum
{
    SIM_QUIET,
    SIM_STREAM_ADDR,
    SIM_STREAM_ID
} sim_state_t;

typedef enum
{
    SCN_IDLE,
    SCN_PULL,
    SCN_STALL
} scenario_t;

typedef struct
{
    sim_state_t state;
    uint8_t rom[3];
    uint16_t addr;
    uint8_t cmd[SIM_CMD_LEN];
    uint8_t have;
    uint32_t next_ms;
    uint32_t start_ms;
    scenario_t scenario;
    unsigned writes;
} sim_t;

void sim_init(
    sim_t * s,
    const uint8_t rom[3],
    scenario_t scn,
    uint32_t now_ms
);

/* One byte from the DUT. */
void sim_rx(
    sim_t * s,
    uint8_t byte,
    uint32_t now_ms
);

/* Fills out with the bytes to send now: 3 when a frame is due, else none.
 * Returns the count. */
size_t sim_poll(
    sim_t * s,
    uint32_t now_ms,
    uint8_t out[3]
);

/* The raw byte the ECU reports at addr, t_ms into the scenario. */
uint8_t sim_value(
    scenario_t scn,
    uint16_t addr,
    uint32_t t_ms
);

#endif /* SIM_CORE_H */
