#ifndef EEZ_LVGL_UI_IMAGES_H
#define EEZ_LVGL_UI_IMAGES_H

#include <lvgl.h>

#ifdef __cplusplus
extern "C" {
#endif

extern const lv_img_dsc_t img_cenfim;
extern const lv_img_dsc_t img_warning;
extern const lv_img_dsc_t img_confirmation;
extern const lv_img_dsc_t img_information;
extern const lv_img_dsc_t img_cenfim_min;
extern const lv_img_dsc_t img_success;
extern const lv_img_dsc_t img_error;
extern const lv_img_dsc_t img_present;
extern const lv_img_dsc_t img_cog;
extern const lv_img_dsc_t img_reset;
extern const lv_img_dsc_t img_lock;
extern const lv_img_dsc_t img_home;
extern const lv_img_dsc_t img_open_box;
extern const lv_img_dsc_t img_put_box;
extern const lv_img_dsc_t img_close_box;

#ifndef EXT_IMG_DESC_T
#define EXT_IMG_DESC_T
typedef struct _ext_img_desc_t {
    const char *name;
    const lv_img_dsc_t *img_dsc;
} ext_img_desc_t;
#endif

extern const ext_img_desc_t images[15];

#ifdef __cplusplus
}
#endif

#endif /*EEZ_LVGL_UI_IMAGES_H*/