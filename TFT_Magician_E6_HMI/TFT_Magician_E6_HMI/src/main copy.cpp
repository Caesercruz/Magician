/*
#include <Arduino.h>

#include "ui/ui.h"
#include "lvgl_port.h"

static void start_clicked(lv_event_t * e)
{
    lv_label_set_text(objects.estado_maquina, "Maquina Ligada");
}

static void stop_clicked(lv_event_t * e)
{
    lv_label_set_text(objects.estado_maquina, "Maquina Parada");
}

void setup()
{


    static esp_lcd_panel_handle_t panel_handle = NULL;
    static esp_lcd_touch_handle_t tp_handle = NULL;

    // Inicializar touch GT911
    tp_handle = touch_gt911_init();

    // Inicializar LCD
    panel_handle = waveshare_esp32_s3_rgb_lcd_init();

    // Inicializar LVGL
    ESP_ERROR_CHECK(lvgl_port_init(panel_handle, tp_handle));

    // O LVGL não é thread-safe, por isso bloqueamos antes de criar a UI
if (lvgl_port_lock(-1))
{
    ui_init();

    lv_obj_add_event_cb(objects.start, start_clicked, LV_EVENT_CLICKED, NULL);
    lv_obj_add_event_cb(objects.stop, stop_clicked, LV_EVENT_CLICKED, NULL);

    lvgl_port_unlock();
}
}

void loop()
{
}
*/