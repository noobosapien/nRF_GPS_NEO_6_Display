#ifndef GPS_MOD_H
#define GPS_MOD_H

#define RX_DMA_BUF_SIZE 512
#define RX_RB_SIZE 1024

typedef enum {
    GPS_INIT,
    GPS_READY,
    GPS_PROCESS
} GPS_STATE;

struct uart_rx_ctx {
    const struct device* uart;
    uint8_t dma_buf[2][RX_DMA_BUF_SIZE];
    uint8_t next_buf_idx;

    struct ring_buf rx_rb;
    uint8_t rx_storage[RX_RB_SIZE];
    struct k_work rx_work;
};


typedef struct {
    int sat;
    float time;
    float longitude;
    bool long_w;
    float latitude;
    bool lat_n;
    bool loading;
} gps_info;

typedef struct {
    void *fifo_reserved;
    gps_info* info;
}  gps_item;

void gps_state_machine();

#endif