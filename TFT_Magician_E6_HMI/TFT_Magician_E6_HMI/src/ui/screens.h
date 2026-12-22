#ifndef EEZ_LVGL_UI_SCREENS_H
#define EEZ_LVGL_UI_SCREENS_H

#include <lvgl.h>

#ifdef __cplusplus
extern "C" {
#endif

// Screens

enum ScreensEnum {
    _SCREEN_ID_FIRST = 1,
    SCREEN_ID_MANAGE = 1,
    SCREEN_ID_MENU = 2,
    _SCREEN_ID_LAST = 2
};

typedef struct _objects_t {
    lv_obj_t *manage;
    lv_obj_t *menu;
    lv_obj_t *obj0;
    lv_obj_t *header;
    lv_obj_t *home_bar;
    lv_obj_t *home_btn;
    lv_obj_t *obj1;
    lv_obj_t *home_label;
    lv_obj_t *body;
    lv_obj_t *obj2;
    lv_obj_t *estado_maquina_label;
    lv_obj_t *estado_maquina;
    lv_obj_t *go_home_btn;
    lv_obj_t *obj3;
    lv_obj_t *obj4;
    lv_obj_t *open_box_btn;
    lv_obj_t *obj5;
    lv_obj_t *obj6;
    lv_obj_t *close_box_btn;
    lv_obj_t *obj7;
    lv_obj_t *obj8;
    lv_obj_t *put_box_btn;
    lv_obj_t *obj9;
    lv_obj_t *obj10;
    lv_obj_t *stop;
    lv_obj_t *obj11;
    lv_obj_t *stop_label;
    lv_obj_t *reset;
    lv_obj_t *obj12;
    lv_obj_t *reset_label;
    lv_obj_t *disable;
    lv_obj_t *obj13;
    lv_obj_t *disable_label;
    lv_obj_t *obj14;
    lv_obj_t *header_1;
    lv_obj_t *home_bar_1;
    lv_obj_t *home_label_1;
    lv_obj_t *settings_btn;
    lv_obj_t *obj15;
    lv_obj_t *present;
    lv_obj_t *popup_notification;
    lv_obj_t *popup_notification_header;
    lv_obj_t *obj16;
    lv_obj_t *popup_type_notification;
    lv_obj_t *popup_notification_icon_header;
    lv_obj_t *popup_notification_body;
    lv_obj_t *popup_notification_icon_body;
    lv_obj_t *obj17;
    lv_obj_t *popup_notification_title;
    lv_obj_t *popup_notification_text;
    lv_obj_t *popup_notification_btn;
    lv_obj_t *popup_notification_btn_label;
    lv_obj_t *popup_notification_cancel;
    lv_obj_t *popup_notification_btn_label_cancel;
    lv_obj_t *popup_result;
    lv_obj_t *popup_result_header;
    lv_obj_t *obj18;
    lv_obj_t *popup_type_result;
    lv_obj_t *popup_result_icon_header;
    lv_obj_t *popup_result_body;
    lv_obj_t *popup_result_icon_body;
    lv_obj_t *popup_result_title;
    lv_obj_t *popup_result_text;
    lv_obj_t *popup_result_btn;
    lv_obj_t *popup_result_btn_label;
} objects_t;

extern objects_t objects;

void create_screen_manage();
void tick_screen_manage();

void create_screen_menu();
void tick_screen_menu();

void tick_screen_by_id(enum ScreensEnum screenId);
void tick_screen(int screen_index);

void create_screens();

#ifdef __cplusplus
}
#endif

#endif /*EEZ_LVGL_UI_SCREENS_H*/