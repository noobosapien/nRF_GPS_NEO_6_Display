#include "app_pch.h"


#define NMEA_MAX_FIELDS 16
#define NMEA_MAX_FIELD_LEN 32
#define NMEA_MAX_FIELDS    16
#define NMEA_MAX_FIELD_LEN 32
#define NMEA_LINE_MAX      128

extern struct k_fifo gps_fifo;

static struct uart_rx_ctx* ctx = NULL;
static gps_info current_info = {0, 0.f, 0.f, false, 0.f, false, true};
static char nmea_sentence[16][32];

static GPS_STATE current_state = GPS_INIT;


static void get_all_values(const char *ptr,
                           char dest[NMEA_MAX_FIELDS][NMEA_MAX_FIELD_LEN])
{
    int values = 0;
    int id = 0;

    memset(dest, 0, NMEA_MAX_FIELDS * NMEA_MAX_FIELD_LEN);

    if (!ptr) {
        return;
    }

    printk("ptr: %s\n", ptr);

    while (*ptr != '\0') {
        char c = *ptr++;

        if (c == '\r' || c == '\n') {
            continue;
        }

        if (c == ',') {
            if (values < NMEA_MAX_FIELDS) {
                int end = (id < NMEA_MAX_FIELD_LEN) ? id : (NMEA_MAX_FIELD_LEN - 1);
                dest[values][end] = '\0';
                values++;
            }
            id = 0;
            continue;
        }

        if (values < NMEA_MAX_FIELDS && id < (NMEA_MAX_FIELD_LEN - 1)) {
            dest[values][id++] = c;
        }
    }

    if (values < NMEA_MAX_FIELDS) {
        int end = (id < NMEA_MAX_FIELD_LEN) ? id : (NMEA_MAX_FIELD_LEN - 1);
        dest[values][end] = '\0';
    }
}

static bool nmea_checksum_ok(const char *s)
{
    const char *dollar = strchr(s, '$');
    const char *star = strrchr(s, '*');

    if (!dollar || !star || star <= dollar + 1) {
        return false;
    }

    uint8_t sum = 0;
    for (const char *p = dollar + 1; p < star; p++) {
        sum ^= (uint8_t)(*p);
    }

    char *end = NULL;
    long expected = strtol(star + 1, &end, 16);
    if (end == star + 1 || expected < 0 || expected > 0xFF) {
        return false;
    }

    return sum == (uint8_t)expected;
}

static void rx_work_handler(struct k_work *work)
{
    struct uart_rx_ctx *ctx = CONTAINER_OF(work, struct uart_rx_ctx, rx_work);

    uint32_t len;
    uint8_t chunk[512];

    static char line[NMEA_LINE_MAX];
    static size_t line_len = 0;

    while ((len = ring_buf_get(&ctx->rx_rb, chunk, sizeof(chunk))) > 0) {
        for (uint32_t i = 0; i < len; i++) {
            char c = (char)chunk[i];

            if (c == '$' && line_len > 0) {
                line_len = 0;
            }

            if (c == '\r') {
                continue;
            }

            if (c == '\n') {
                line[line_len] = '\0';

                if (line_len > 0 &&
                    strncmp(line, "$GPGGA", 6) == 0 &&
                    nmea_checksum_ok(line)) {

                    get_all_values(line, nmea_sentence);

                    current_info.sat = atoi(nmea_sentence[7]);
                    current_info.time = atof(nmea_sentence[1]);
                    current_info.longitude = atof(nmea_sentence[4]);
                    current_info.long_w = (strcmp(nmea_sentence[5], "W") == 0);
                    current_info.latitude = atof(nmea_sentence[2]);
                    current_info.lat_n = (strcmp(nmea_sentence[3], "N") == 0);
                    current_info.loading = (atoi(nmea_sentence[6]) == 0);

                    gps_item* item = k_malloc(sizeof(gps_item));

                    if(item != NULL){
                        item->info = &current_info;
                        k_fifo_put(&gps_fifo, item);
                    }

                    printk("%d, %d, %f, %f, %d, %f, %d\n",
                           current_info.loading,
                           current_info.sat,
                           (double)current_info.time,
                           (double)current_info.longitude,
                           current_info.long_w,
                           (double)current_info.latitude,
                           current_info.lat_n);
                }

                line_len = 0;
                continue;
            }

            if (line_len < sizeof(line) - 1) {
                line[line_len++] = c;
            } else {
                line_len = 0;
            }
        }
    }
}

static void uart_rx_cb(const struct device* dev, struct uart_event* evt, void* user_data){
    struct uart_rx_ctx* ctx = user_data;

    switch(evt->type){
        case UART_RX_RDY:{
            const uint8_t * src = &evt->data.rx.buf[evt->data.rx.offset];
            size_t len = evt->data.rx.len;

            uint32_t written = ring_buf_put(&ctx->rx_rb, src, len);
            if(written < len){
                // Overflow
            }

            if(!ring_buf_is_empty(&ctx->rx_rb)){
                k_work_submit(&ctx->rx_work);
            }
            break;
        }

        case UART_RX_BUF_REQUEST: {
            uint8_t* next_buf = ctx->dma_buf[ctx->next_buf_idx];

            ctx->next_buf_idx ^= 1U;
            uart_rx_buf_rsp(dev, next_buf, sizeof(ctx->dma_buf[0]));
            break;
        }

        case UART_RX_DISABLED: {
            ctx->next_buf_idx = 0;
            uart_rx_enable(dev, ctx->dma_buf[ctx->next_buf_idx],
            sizeof(ctx->dma_buf[0]), SYS_FOREVER_US);
            ctx->next_buf_idx ^= 1U;
            break;
        }

        default:
            break;
    }
}

K_MEM_SLAB_DEFINE(uart_rx_ctx_slab,
                  ROUND_UP(sizeof(struct uart_rx_ctx), 4),
                  1,
                  4);

void gps_state_machine(){
    while(true){
        switch(current_state){
            case GPS_INIT:{
                const struct device * uart = DEVICE_DT_GET(DT_NODELABEL(uart1));

                if (!device_is_ready(uart)) {
                    return;
                }

                void *mem = NULL;

                int ret = k_mem_slab_alloc(&uart_rx_ctx_slab, &mem, K_NO_WAIT);
                if (ret != 0) {
                    return;
                }
                ctx = (struct uart_rx_ctx *)mem;

                int err = uart_callback_set(uart, uart_rx_cb, ctx);
                if (err) {
                    return;
                }

                ctx->uart = uart;
                ctx->next_buf_idx = 0;

                ring_buf_init(&ctx->rx_rb, sizeof(ctx->rx_storage), ctx->rx_storage);
                k_work_init(&ctx->rx_work, rx_work_handler);

                uint8_t* first_buf = ctx->dma_buf[ctx->next_buf_idx];

                ctx->next_buf_idx ^= 1U;
                uart_rx_enable(uart, first_buf, sizeof(ctx->dma_buf[0]), 1000);

                current_state = GPS_READY;

                break;
            }
                

            case GPS_READY:
                k_sleep(K_MSEC(1));
                break;

            case GPS_PROCESS:

                break;
        }
    }
}

K_THREAD_DEFINE(gps_thread, 1024,
                gps_state_machine, NULL, NULL, NULL,
                2, 0, 0);