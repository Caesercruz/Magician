#include <Arduino.h>
#include <lvgl.h>

#include "ui/ui.h"
#include "lvgl_port.h"
#include "rgb_lcd_port.h"
#include "dobot.h"

#include <esp_heap_caps.h>

// ============================================================
// Display handles
// ============================================================

static esp_lcd_panel_handle_t panel_handle = nullptr;
static esp_lcd_touch_handle_t tp_handle = nullptr;

// ============================================================
// Button callbacks
// ============================================================

static void change_screen(lv_event_t *e)
{
    ScreensEnum screen = (ScreensEnum)(intptr_t)lv_event_get_user_data(e);
    loadScreen(screen);
}

static void start_clicked(lv_event_t *event)
{
    if (lv_event_get_code(event) == LV_EVENT_CLICKED)
        dobot_start();
}

static void present_clicked(lv_event_t *event)
{
    if (lv_event_get_code(event) == LV_EVENT_CLICKED)
        dobot_present();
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

static unsigned long lastPopupButtonPress = 0;
static constexpr unsigned long POPUP_BUTTON_COOLDOWN = 2000;

static void popup_btn_clicked(lv_event_t *event)
{
    if (lv_event_get_code(event) != LV_EVENT_CLICKED)
        return;

    unsigned long now = millis();

    if (now - lastPopupButtonPress < POPUP_BUTTON_COOLDOWN)
        return;

    lastPopupButtonPress = now;

    if (currentPopupBehaviour == PopupBehaviour::Remote)
    {
        dobot_send_message("POPUP_CLOSED");
        return;
    }

    // Local popup: close immediately.
    lv_obj_add_flag(objects.popup_notification, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(objects.popup_result, LV_OBJ_FLAG_HIDDEN);
    popupOverlayShow(false);
}

static void popup_cancel_btn_clicked(lv_event_t *event)
{
    if (lv_event_get_code(event) != LV_EVENT_CLICKED)
        return;

    if (currentPopupBehaviour == PopupBehaviour::Remote)
    {
        unsigned long now = millis();

        if (now - lastPopupButtonPress < POPUP_BUTTON_COOLDOWN)
            return;

        lastPopupButtonPress = now;

        dobot_send_message("POPUP_CANCELED");
        return;
    }

    lv_obj_add_flag(objects.popup_notification, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(objects.popup_result, LV_OBJ_FLAG_HIDDEN);
    popupOverlayShow(false);
}

static void debug_clicked(lv_event_t *event)
{
    if (lv_event_get_code(event) == LV_EVENT_CLICKED)
        showPopup(PopupType::Error, "No Keychain", "Fuck you btw UWU");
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

        popupOverlayInit();

        // Move popups to the top layer
        lv_obj_set_parent(objects.popup_notification, lv_layer_top());
        lv_obj_set_parent(objects.popup_result, lv_layer_top());

        // Hide them initially
        lv_obj_add_flag(objects.popup_notification, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(objects.popup_result, LV_OBJ_FLAG_HIDDEN);

        lv_obj_add_event_cb(
            objects.settings_btn,
            change_screen,
            LV_EVENT_CLICKED,
            (void *)(intptr_t)SCREEN_ID_MAIN);

        lv_obj_add_event_cb(
            objects.home_btn,
            change_screen,
            LV_EVENT_CLICKED,
            (void *)(intptr_t)SCREEN_ID_MENU);

        lv_obj_add_event_cb(
            objects.present,
            present_clicked,
            LV_EVENT_CLICKED,
            nullptr);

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
            objects.debug,
            debug_clicked,
            LV_EVENT_CLICKED,
            nullptr);

        lv_obj_add_event_cb(
            objects.popup_notification_btn,
            popup_btn_clicked,
            LV_EVENT_CLICKED,
            nullptr);

        lv_obj_add_event_cb(
            objects.popup_result_btn,
            popup_btn_clicked,
            LV_EVENT_CLICKED,
            nullptr);

        lv_obj_add_event_cb(
            objects.popup_notification_cancel,
            popup_cancel_btn_clicked,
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