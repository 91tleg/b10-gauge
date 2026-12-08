/* What one SPI panel controller differs in. panel_spi.c implements display.h
 * for any controller that takes the MIPI DCS commands (a column and row
 * window, then RGB565 pixels), and each chip's file supplies panel_chip. */
#ifndef PANEL_SPI_H
#define PANEL_SPI_H

#include <stddef.h>
#include <stdint.h>

/* One command of the start-up sequence. */
typedef struct
{
    uint8_t cmd;
    uint8_t len;      /* data bytes that follow */
    uint8_t delay_ms; /* wait after the command */
    const uint8_t * data;
} panel_step_t;

typedef struct
{
    const panel_step_t * steps; /* run once, after the reset pulse */
    size_t step_count;
    uint32_t max_spi_hz; /* the panel's write limit; 0 for no limit */
} panel_chip_t;

/* One driver is linked per build, so there is one of these. */
extern const panel_chip_t panel_chip;

#endif /* PANEL_SPI_H */
