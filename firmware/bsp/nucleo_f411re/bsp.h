/* HAL ids index the devices declared in board.overlay. */
#ifndef BSP_H
#define BSP_H

#include "hal_gpio.h"
#include "hal_spi.h"
#include "hal_uart.h"

/* hal-uarts = < ... > */
#define BSP_UART_ECU ( ( hal_uart_id_t )0u ) /* via the level shifter */

/* hal-gpios = < ... > */
#define BSP_GPIO_NEXT          ( ( hal_gpio_id_t )0u ) /* the blue B1 button */
#define BSP_GPIO_DISPLAY_CS    ( ( hal_gpio_id_t )1u )
#define BSP_GPIO_DISPLAY_DC    ( ( hal_gpio_id_t )2u )
#define BSP_GPIO_DISPLAY_RESET ( ( hal_gpio_id_t )3u )
/* A button from D6 to GND: theme, and hold to clear trouble codes. */
#define BSP_GPIO_ACTION ( ( hal_gpio_id_t )4u )

/* hal-spis = < ... > */
#define BSP_SPI_DISPLAY ( ( hal_spi_id_t )0u )

/* The display's bus clock. SPI1 divides 96 MHz by a power of two, so this is
 * exact. That needs short wires; lower it if the picture shows noise. */
#define BSP_DISPLAY_SPI_HZ ( 24000000u )

#endif /* BSP_H */
