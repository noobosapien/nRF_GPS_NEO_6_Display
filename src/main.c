#include "app_pch.h"

#define RX_TIMEOUT_US (10 * 1000)

struct k_fifo gps_fifo;

int main(void)
{

	k_fifo_init(&gps_fifo);

	const struct device *console_dev = DEVICE_DT_GET(DT_CHOSEN(zephyr_console));

	uint32_t dtr = 0;

	while (!dtr) {
		uart_line_ctrl_get(console_dev, UART_LINE_CTRL_DTR, &dtr);
		k_msleep(100);
	}

	while (1) {
        k_msleep(50);
	}

	return 0;
}
