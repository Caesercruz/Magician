#include <Arduino.h>
#include <lvgl.h>

#include "ui/ui.h"
#include "lvgl_port.h"
#include "rgb_lcd_port.h"
#include "dobot.h"

// ============================================================
// Display handles
// ============================================================

static esp_lcd_panel_handle_t panel_handle = nullptr;
static esp_lcd_touch_handle_t tp_handle = nullptr;

// ============================================================
// Button callbacks
// ============================================================

static void start_clicked(lv_event_t *event)
{
    if (lv_event_get_code(event) == LV_EVENT_CLICKED)
        dobot_start();
}

static void stop_clicked(lv_event_t *event)
{
    if (lv_event_get_code(event) == LV_EVENT_CLICKED)
        dobot_stop();
}

static void disable_clicked(lv_event_t *event)
{
    if (lv_event_get_code(event) == LV_EVENT_CLICKED)
        dobot_disable();
}

static void reset_clicked(lv_event_t *event)
{
    if (lv_event_get_code(event) == LV_EVENT_CLICKED)
        dobot_reset();
}

static void popup_btn_clicked(lv_event_t *event)
{
    if (lv_event_get_code(event) != LV_EVENT_CLICKED)
        return;

    // Close popup
    lv_obj_set_width(objects.popup_notification, LV_PCT(0));

    // Notify Dobot
    if (!dobot_send_message("POPUP_CLOSED"))
    {
        Serial.println("[TCP] Failed to notify Dobot");
    }
}

// ============================================================
// Setup
// ============================================================

void setup()
{
    Serial.begin(115200);
    delay(500);

    Serial.println();
    Serial.println("================================");
    Serial.println("ESP32-S3 DOBOT HMI BOOT");
    Serial.println("================================");

    // Touchscreen

    Serial.println("[INIT] Initializing GT911");

    tp_handle = touch_gt911_init();

    if (tp_handle == nullptr)
        Serial.println("[ERROR] GT911 initialization failed");

    // LCD

    Serial.println("[INIT] Initializing LCD");

    panel_handle = waveshare_esp32_s3_rgb_lcd_init();

    if (panel_handle == nullptr)
    {
        Serial.println("[ERROR] LCD initialization failed");

        while (true)
            delay(1000);
    }

    // LVGL

    Serial.println("[INIT] Initializing LVGL");

    ESP_ERROR_CHECK(
        lvgl_port_init(panel_handle, tp_handle));

    // EEZ Studio UI

    Serial.println("[INIT] Initializing EEZ UI");

    if (lvgl_port_lock(-1))
    {
        ui_init();

        lv_obj_add_event_cb(
            objects.start,
            start_clicked,
            LV_EVENT_CLICKED,
            nullptr);

        lv_obj_add_event_cb(
            objects.stop,
            stop_clicked,
            LV_EVENT_CLICKED,
            nullptr);

        lv_obj_add_event_cb(
            objects.disable,
            disable_clicked,
            LV_EVENT_CLICKED,
            NULL);

        lv_obj_add_event_cb(
            objects.reset,
            reset_clicked,
            LV_EVENT_CLICKED,
            nullptr);

        lv_obj_add_event_cb(
            objects.popup_notification_btn,
            popup_btn_clicked,
            LV_EVENT_CLICKED,
            nullptr);

        lv_label_set_text(
            objects.estado_maquina,
            "Connecting...");

        lvgl_port_unlock();
    }

    // Initialize Dobot module.

    // Give Dobot module the UI label references.

    dobot_set_ui_labels(
        objects.estado_maquina,
        objects.start_label,
        objects.stop_label,
        objects.disable_label,
        objects.reset_label);

    // Initialize Dobot module and Ethernet.

    if (!dobot_init())
    {
        Serial.println("[ERROR] Dobot initialization failed");

        if (lvgl_port_lock(-1))
        {
            lv_label_set_text(
                objects.estado_maquina,
                "Communication error");

            lvgl_port_unlock();
        }

        return;
    }

    // Start TCP server for messages from the Dobot.

    robotMessagesInit();

    Serial.println("[INIT] Setup completed");
}

// ============================================================
// Main loop
// ============================================================

void loop()
{
    robotMessagesUpdate();
    delay(10);
}