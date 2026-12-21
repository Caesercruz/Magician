
#ifndef DOBOT_H
#define DOBOT_H

#include "PopupConfig.h"

#include <Arduino.h>
#include <lvgl.h>

// Initialize the Dobot communication and background task.
bool dobot_init();

// Queue robot commands.
bool dobot_present();

bool dobot_home();
bool dobot_open_box();
bool dobot_close_box();
bool dobot_put_box();

bool dobot_stop();
bool dobot_disable();
bool dobot_reset();

// Set the LVGL labels used by the HMI.
void dobot_set_ui_labels(
    lv_obj_t *statusLabel);

void popupOverlayInit();
void popupOverlayShow(bool show = true);

static PopupBehaviour currentPopupBehaviour = PopupBehaviour::Local;

void showPopup(
    PopupType type,
    const char *titleText,
    const char *description,
    PopupBehaviour behaviour = PopupBehaviour::Remote);

bool dobot_send_message(const char *message);

void robotMessagesInit();
void robotMessagesUpdate();
bool dobot_send_message(const char *message);
#endif