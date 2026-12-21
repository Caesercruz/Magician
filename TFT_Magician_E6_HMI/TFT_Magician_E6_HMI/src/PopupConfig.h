#pragma once

#include <lvgl.h>
#include <stdint.h>

LV_IMG_DECLARE(img_information);
LV_IMG_DECLARE(img_warning);
LV_IMG_DECLARE(img_confirmation);
LV_IMG_DECLARE(img_success);
LV_IMG_DECLARE(img_error);

enum class PopupBehaviour
{
    Local,
    Remote
};

struct PopupConfig
{
    const char *typeLabel;
    const lv_img_dsc_t *Icon;
    uint32_t color;
    uint32_t secColor;
};

enum class PopupType : uint8_t
{
    Information,
    Warning,
    Confirmation,
    Success,
    Error
};

extern const PopupConfig popupConfigs[5];