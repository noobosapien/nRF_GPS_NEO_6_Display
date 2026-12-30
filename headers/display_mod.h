#ifndef DISPLAY_MOD_H
#define DISPLAY_MOD_H

typedef enum {
    DISPLAY_INIT,
    DISPLAY_READY,
    DISPLAY_PROCESS
} DISPLAY_STATE;

void display_state_machine();

#endif