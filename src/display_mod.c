#include "app_pch.h"

extern struct k_fifo gps_fifo;
static DISPLAY_STATE current_state = DISPLAY_INIT;
static const struct device *display;

static gps_item* rx_item = NULL;

static char sats[32] = "Satelites: 4";
static char time[32] = "17:56:24";
static char coords[48] = "";

static lv_obj_t *sats_label = NULL;
static lv_obj_t *coords_label = NULL;
static lv_obj_t *time_label = NULL;

static int t = 0;
static int hours = 0;
static int minutes = 0;
static int seconds = 0;

void display_state_machine(){
    while(true){
        switch(current_state){
            case DISPLAY_INIT:{
                display = DEVICE_DT_GET(DT_CHOSEN(zephyr_display));

                if (!device_is_ready(display)) {
                    printk("Display not ready\n");
                    return;
                }

                sats_label = lv_label_create(lv_scr_act());
                lv_obj_align(sats_label, LV_ALIGN_TOP_LEFT, 8, 2);

                coords_label = lv_label_create(lv_scr_act());
                lv_obj_align_to(coords_label, sats_label, LV_ALIGN_OUT_BOTTOM_MID, 0, 6);

                time_label = lv_label_create(lv_scr_act());
                lv_obj_align_to(time_label, coords_label, LV_ALIGN_OUT_BOTTOM_MID, 0, 6);

                display_blanking_off(display);
                
                current_state = DISPLAY_READY;
                break;
            }
                

            case DISPLAY_READY:
                rx_item = k_fifo_get(&gps_fifo, K_FOREVER);
                current_state = DISPLAY_PROCESS;
                break;

            case DISPLAY_PROCESS:{

                if (rx_item != NULL && rx_item->info != NULL) {
                    int n = snprintf(coords, sizeof(coords), "%d.%d %c, %d.%d %c",
                                    (int)rx_item->info->latitude / 100,
                                    (int)rx_item->info->latitude % 100,
                                    rx_item->info->lat_n ? 'N' : 'S',
                                    (int)rx_item->info->longitude / 100,
                                    (int)rx_item->info->longitude % 100,
                                    rx_item->info->long_w ? 'W' : 'E'
                                );

                    if (n < 0 || (size_t)n >= sizeof(coords)) {
                    }

                    n = snprintf(sats, sizeof(sats), "Satelites: %d", rx_item->info->sat);

                    t = (int)rx_item->info->time;
                    hours   = t / 10000;
                    minutes = (t / 100) % 100;
                    seconds = t % 100;

                    n = snprintf(time, sizeof(time), "Time: %02d:%02d:%02d", hours, minutes, seconds);
                }
                
                lv_label_set_text(sats_label, sats);
                lv_label_set_text(coords_label, coords);
                lv_label_set_text(time_label, time);
                lv_task_handler();

                k_free(rx_item);
                rx_item = NULL;
                k_msleep(50);

                current_state = DISPLAY_READY;
                break;
            }
        }
    }
}

K_THREAD_DEFINE(display_thread, 8192,
                display_state_machine, NULL, NULL, NULL,
                2, 0, 0);