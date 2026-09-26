#include <stdio.h>
#include <zephyr/kernel.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/drivers/uart.h>

#define SLEEP_TIME_MS   5000

int main(void)
{
        const struct device *console_dev = DEVICE_DT_GET(DT_CHOSEN(zephyr_console));
        uint32_t dtr = 0;

        while (!dtr) {
                uart_line_ctrl_get(console_dev, UART_LINE_CTRL_DTR, &dtr);
                k_msleep(100);
        }

        while(1){
                printk("Project: initiated\n");
		k_msleep(SLEEP_TIME_MS);
        }

        return 0;
}
