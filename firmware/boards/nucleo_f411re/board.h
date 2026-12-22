/* HAL ids index the devices declared in board.overlay. */
#ifndef BOARD_H
#define BOARD_H

#include <stdbool.h>

#include "hal_gpio.h"
#include "hal_qdec.h"
#include "hal_spi.h"
#include "hal_uart.h"

/* hal-uarts = < ... > */
#define BOARD_UART_ECU ( ( hal_uart_id_t )0u )

/* hal-gpios = < ... > */
#define BOARD_GPIO_DISPLAY_CS    ( ( hal_gpio_id_t )0u )
#define BOARD_GPIO_DISPLAY_DC    ( ( hal_gpio_id_t )1u )
#define BOARD_GPIO_DISPLAY_RESET ( ( hal_gpio_id_t )2u )
#define BOARD_GPIO_KNOB_PUSH     ( ( hal_gpio_id_t )3u )

/* hal-qdecs = < ... > */
#define BOARD_QDEC_KNOB ( ( hal_qdec_id_t )0u )

#define BOARD_KNOB_COUNTS_PER_CLICK ( 4u )
#define BOARD_KNOB_REVERSED         ( false )

/* hal-spis = < ... > */
#define BOARD_SPI_DISPLAY ( ( hal_spi_id_t )0u )

/* SPI1 divides 96 MHz by a power of two, so this rate is exact. Needs short
 * wires; lower it if the picture shows noise. */
#define BOARD_DISPLAY_SPI_HZ ( 24000000u )

#endif /* BOARD_H */
