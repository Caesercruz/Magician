
#ifndef DOBOT_H
#define DOBOT_H

#include <Arduino.h>

// Initialize the Dobot communication and background task.
bool dobot_init();

// Queue robot commands.
bool dobot_start();
bool dobot_stop();
bool dobot_reset();

// Set the LVGL labels used by the HMI.
void dobot_set_ui_labels(
    lv_obj_t *statusLabel,
    lv_obj_t *startLabel,
    lv_obj_t *stopLabel,
    lv_obj_t *resetLabel
);

#endif
