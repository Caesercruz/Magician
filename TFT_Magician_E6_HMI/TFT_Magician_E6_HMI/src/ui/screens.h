#ifndef EEZ_LVGL_UI_SCREENS_H
#define EEZ_LVGL_UI_SCREENS_H

#include <lvgl.h>

#ifdef __cplusplus
extern "C" {
#endif

// Screens

enum ScreensEnum {
    _SCREEN_ID_FIRST = 1,
    SCREEN_ID_MAIN = 1,
    _SCREEN_ID_LAST = 1
};

typedef struct _objects_t {
    lv_obj_t *main;
    lv_obj_t *background;
    lv_obj_t *header;
    lv_obj_t *home_bar;
    lv_obj_t *home_label;
    lv_obj_t *body;
    lv_obj_t *cenfim;
    lv_obj_t *estado_maquina_label;
    lv_obj_t *start;
    lv_obj_t *start_label;
    lv_obj_t *reset;
    lv_obj_t *reset_label;
    lv_obj_t *stop;
    lv_obj_t *stop_label;
    lv_obj_t *play;
    lv_obj_t *play_label;
    lv_obj_t *estado_maquina;
    lv_obj_t *disable;
    lv_obj_t *disable_label;
    lv_obj_t *popup_notification;
    lv_obj_t *popup_notification_header;
    lv_obj_t *popup_notification_icon_header;
    lv_obj_t *obj0;
    lv_obj_t *popup_type_notification;
    lv_obj_t *popup_notification_body;
    lv_obj_t *obj1;
    lv_obj_t *popup_notification_icon_body;
    lv_obj_t *popup_notification_title;
    lv_obj_t *popup_notification_text;
    lv_obj_t *popup_notification_btn;
    lv_obj_t *popup_notification_btn_label;
    lv_obj_t *popup_notification_cancel;
    lv_obj_t *popup_notification_btn_label_cancel;
    lv_obj_t *popup_warning;
    lv_obj_t *popup_title_warning;
    lv_obj_t *popup_btn_warning;
    lv_obj_t *popup_label_warning;
    lv_obj_t *obj2;
} objects_t;

extern objects_t objects;

void create_screen_main();
void tick_screen_main();

void tick_screen_by_id(enum ScreensEnum screenId);
void tick_screen(int screen_index);

void create_screens();

#ifdef __cplusplus
}
#endif

#endif /*EEZ_LVGL_UI_SCREENS_H*/