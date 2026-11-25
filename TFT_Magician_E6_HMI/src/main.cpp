#include <Arduino.h>

#include "ui/ui.h"
#include "lvgl_port.h"
#include "dobot_actions.h"
#include "game.h"

static void start_clicked(lv_event_t *e)
{
    if (Dobot::startProgram(1))
        lv_label_set_text(objects.estado_maquina, "Maquina Ligada");
    else
        lv_label_set_text(objects.estado_maquina, "Erro ao ligar");
}

static void play_clicked(lv_event_t *e)
{
    Game::play();
}

static void stop_clicked(lv_event_t *e)
{
    if (Dobot::stop())
        lv_label_set_text(objects.estado_maquina, "Maquina Parada");
    else
        lv_label_set_text(objects.estado_maquina, "Erro ao parar");
}

static void reset_clicked(lv_event_t *e)
{
    if (Dobot::resetAlarms())
        lv_label_set_text(objects.estado_maquina, "Alarmes Limpos");
    else
        lv_label_set_text(objects.estado_maquina, "Erro ao limpar alarmes");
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
        lv_obj_add_event_cb(objects.play, play_clicked, LV_EVENT_CLICKED, NULL);
        lv_obj_add_event_cb(objects.stop, stop_clicked, LV_EVENT_CLICKED, NULL);
        lv_obj_add_event_cb(objects.reset, reset_clicked, LV_EVENT_CLICKED, NULL);

        lvgl_port_unlock();
    }
}

//Check the state of the Dobot every second and update the UI accordingly
void loop()
{
    static unsigned long lastCheck = 0;
    static Dobot::RobotState lastState = Dobot::RobotState::Unknown;
    static bool firstCheck = true;

    constexpr unsigned long CHECK_INTERVAL = 1000;

    if (millis() - lastCheck >= CHECK_INTERVAL)
    {
        lastCheck = millis();

        Dobot::RobotState state = Dobot::readRobotState();

        // Only update the UI when the state changes
        if (firstCheck || state != lastState)
        {
            const char *message;

            switch (state)
            {
                case Dobot::RobotState::Disconnected:
                    message = "Erro de conexao";
                    break;

                case Dobot::RobotState::Running:
                    message = "Maquina Ligada";
                    break;

                case Dobot::RobotState::Stopped:
                case Dobot::RobotState::Idle:
                    message = "Maquina Parada";
                    break;

                case Dobot::RobotState::Paused:
                    message = "Maquina Pausada";
                    break;

                case Dobot::RobotState::Alarm:
                    message = "Alarme do Dobot";
                    break;

                case Dobot::RobotState::Collision:
                    message = "Colisao detetada";
                    break;

                default:
                    message = "Estado desconhecido";
                    break;
            }

            // Protect LVGL while updating the label
            if (lvgl_port_lock(-1))
            {
                lv_label_set_text(objects.estado_maquina, message);

                lvgl_port_unlock();

                lastState = state;
                firstCheck = false;
            }
        }
    }
    delay(5);
}