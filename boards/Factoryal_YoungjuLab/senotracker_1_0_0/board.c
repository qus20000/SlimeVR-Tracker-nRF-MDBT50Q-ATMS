#include <zephyr/init.h>
#include <hal/nrf_gpio.h>

static int board_senotracker_init(void)
{
	/* The IMU uses the SuperMini VCC regulator, not a GPIO power supply. */
	nrf_gpio_cfg(NRF_GPIO_PIN_MAP(0, 13), NRF_GPIO_PIN_DIR_INPUT,
		NRF_GPIO_PIN_INPUT_DISCONNECT, NRF_GPIO_PIN_PULLUP,
		NRF_GPIO_PIN_S0S1, NRF_GPIO_PIN_NOSENSE);
	return 0;
}

SYS_INIT(board_senotracker_init, PRE_KERNEL_1, CONFIG_KERNEL_INIT_PRIORITY_DEFAULT);
