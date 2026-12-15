#include "PopupConfig.h"
#include <lvgl.h>

const PopupConfig popupConfigs[5] =
{
    // Information
    {
        "Information",
        &img_information,
        0x0093FF,
        0x006BB9
    },

    // Warning
    {
        "Warning",
        &img_warning,
        0xFEA90B,
        0xDB9209
    },

    // Confirmation
    {
        "Confirmation",
        &img_confirmation,
        0x07BD3C,
        0x047826
    },
        // Success
    {
        "Success",
        &img_success,
        0x07BD3C,
        0x047826
    },
        //Error
    {
        "Error",
        &img_error,
        0xB71F00,
        0x7F1500
    }
};