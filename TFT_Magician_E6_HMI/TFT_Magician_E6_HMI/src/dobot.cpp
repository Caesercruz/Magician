#include "dobot.h"
#include "PopupConfig.h"

#include <SPI.h>
#include <Ethernet.h>
#include <lvgl.h>
#include "lvgl_port.h"
#include "ui/ui.h"

// ============================================================
// Ethernet / Dobot configuration
// ============================================================

#define ETH_SCK 12
#define ETH_MISO 13
#define ETH_MOSI 11
#define ETH_CS 6

static byte mac[] = {
    0x02, 0xE6, 0x00, 0x00, 0x00, 0x10};

static IPAddress localIP(192, 168, 200, 10);
static IPAddress robotIP(192, 168, 200, 1);
static IPAddress subnet(255, 255, 255, 0);
static IPAddress zeroIP(0, 0, 0, 0);

static constexpr uint16_t MODBUS_PORT = 502;
static constexpr uint8_t MODBUS_UNIT_ID = 1;

static constexpr uint16_t START_COIL = 0;
static constexpr uint16_t STOP_COIL = 1;
static constexpr uint16_t ENABLE_COIL = 3;
static constexpr uint16_t DISABLE_COIL = 4;
static constexpr uint16_t RESET_COIL = 5;

// ============================================================
// UI references
// ============================================================

static lv_obj_t *statusLabel = nullptr;
static lv_obj_t *popupOverlay = nullptr;

static unsigned long lastLabelMessageTime = 0;
static const unsigned long LABEL_COOLDOWN = 2000;

static constexpr unsigned long INACTIVITY_TIMEOUT = 5 * 60 * 1000;

static unsigned long inactiveSince = 0;
static bool inactivityTimerStarted = false;

// ============================================================
// Command queue
// ============================================================

static constexpr uint16_t PROJECT_REGISTER = 3095;

static constexpr uint16_t MAIN_PROJECT = 0;
static constexpr uint16_t HOME_PROJECT = 1;

enum class RobotCommand : uint8_t
{
    Stop,
    Reset,
    Disable,
    Present,
    Home,
    OpenBox,
    CloseBox,
    PutBox
};

static QueueHandle_t commandQueue = nullptr;

static constexpr uint8_t COMMAND_QUEUE_LENGTH = 5;

// ============================================================
// Modbus state
// ============================================================

static uint16_t transactionID = 0;

// ============================================================
// LVGL helpers
// ============================================================

static void setLabel(
    lv_obj_t *label,
    const char *text)
{
    if (label == nullptr)
        return;

    if (lvgl_port_lock(-1))
    {
        lv_label_set_text(label, text);
        lvgl_port_unlock();
    }
}

static bool statusCooldownActive()
{
    return millis() - lastLabelMessageTime < LABEL_COOLDOWN;
}

// ============================================================
// Modbus TCP helpers
// ============================================================

static EthernetServer messageServer(6001);
static EthernetClient messageClient;
String incomingMessage;

static bool readExact(
    EthernetClient &client,
    uint8_t *buffer,
    size_t length,
    unsigned long timeoutMs = 1000)
{
    size_t received = 0;
    unsigned long startTime = millis();

    while (received < length &&
           millis() - startTime < timeoutMs)
    {
        while (client.available() && received < length)
        {
            int value = client.read();

            if (value >= 0)
                buffer[received++] = (uint8_t)value;
        }

        if (!client.connected() && !client.available())
            break;

        delay(1);
    }

    return received == length;
}

static uint16_t nextTransactionID()
{
    transactionID++;

    if (transactionID == 0)
        transactionID = 1;

    return transactionID;
}

static bool writeRobotCoil(
    uint16_t address,
    bool value)
{
    EthernetClient client;

    if (!client.connect(robotIP, MODBUS_PORT))
    {
        Serial.println("[MODBUS] Connection failed");
        client.stop();
        return false;
    }

    uint16_t id = nextTransactionID();

    uint8_t request[12] = {
        (uint8_t)(id >> 8),
        (uint8_t)(id & 0xFF),
        0x00, 0x00,
        0x00, 0x06,
        MODBUS_UNIT_ID,
        0x05,
        (uint8_t)(address >> 8),
        (uint8_t)(address & 0xFF),
        (uint8_t)(value ? 0xFF : 0x00),
        0x00};

    if (client.write(request, sizeof(request)) != sizeof(request))
    {
        client.stop();
        return false;
    }

    uint8_t response[12];

    bool success = readExact(
        client,
        response,
        sizeof(response));

    client.stop();

    if (!success)
        return false;

    return response[0] == request[0] &&
           response[1] == request[1] &&
           response[7] == 0x05 &&
           response[8] == request[8] &&
           response[9] == request[9] &&
           response[10] == request[10] &&
           response[11] == request[11];
}

static bool writeRobotRegister(
    uint16_t address,
    uint16_t value)
{
    EthernetClient client;

    if (!client.connect(robotIP, MODBUS_PORT))
    {
        Serial.println("[MODBUS] Register connection failed");
        client.stop();
        return false;
    }

    uint16_t id = nextTransactionID();

    // Modbus function 0x06: Write Single Holding Register.
    uint8_t request[12] = {
        (uint8_t)(id >> 8),
        (uint8_t)(id & 0xFF),
        0x00, 0x00,
        0x00, 0x06,
        MODBUS_UNIT_ID,
        0x06,
        (uint8_t)(address >> 8),
        (uint8_t)(address & 0xFF),
        (uint8_t)(value >> 8),
        (uint8_t)(value & 0xFF)};

    if (client.write(request, sizeof(request)) != sizeof(request))
    {
        client.stop();
        return false;
    }

    uint8_t response[12];

    bool received = readExact(
        client,
        response,
        sizeof(response));

    client.stop();

    if (!received)
        return false;

    // A successful 0x06 response echoes the request.
    for (size_t i = 0; i < sizeof(request); i++)
    {
        if (response[i] != request[i])
            return false;
    }

    return true;
}

// ============================================================
// Robot commands
// ============================================================

static bool pulseRobotCoil(
    uint16_t address,
    const char *name)
{
    Serial.print("[DOBOT] Sending ");
    Serial.println(name);

    if (!writeRobotCoil(address, false))
        return false;

    delay(50);

    if (!writeRobotCoil(address, true))
        return false;

    delay(50);

    if (!writeRobotCoil(address, false))
        return false;

    Serial.print("[DOBOT] ");
    Serial.print(name);
    Serial.println(" command sent");

    return true;
}

static bool startProgram()
{
    return pulseRobotCoil(START_COIL, "Start program");
}

static bool selectAndStartProject(
    uint16_t project,
    const char *name)
{
    Serial.print("[DOBOT] Selecting project: ");
    Serial.println(name);

    if (!writeRobotRegister(PROJECT_REGISTER, project))
    {
        Serial.println("[DOBOT] Project selection failed");
        showPopup(PopupType::Error, "Seleção de projeto falhou", "Tente outra vez.", PopupBehaviour::Local);
        return false;
    }

    delay(50);

    Serial.print("[DOBOT] Starting project: ");
    Serial.println(name);

    return startProgram();
}

static bool readRobotStatus(uint16_t &status)
{
    EthernetClient client;

    if (!client.connect(robotIP, MODBUS_PORT))
    {
        client.stop();
        return false;
    }

    uint16_t id = nextTransactionID();

    uint8_t request[12] = {
        (uint8_t)(id >> 8),
        (uint8_t)(id & 0xFF),
        0x00, 0x00,
        0x00, 0x06,
        MODBUS_UNIT_ID,
        0x02,
        0x00, 0x00,
        0x00, 0x0B};

    if (client.write(request, sizeof(request)) != sizeof(request))
    {
        client.stop();
        return false;
    }

    uint8_t header[7];

    if (!readExact(client, header, sizeof(header)))
    {
        client.stop();
        return false;
    }

    uint16_t responseID =
        ((uint16_t)header[0] << 8) | header[1];

    uint16_t responseLength =
        ((uint16_t)header[4] << 8) | header[5];

    if (responseID != id ||
        header[2] != 0 ||
        header[3] != 0 ||
        header[6] != MODBUS_UNIT_ID ||
        responseLength < 3 ||
        responseLength > 5)
    {
        client.stop();
        return false;
    }

    uint8_t response[4] = {};
    size_t remaining = responseLength - 1;

    if (!readExact(client, response, remaining))
    {
        client.stop();
        return false;
    }

    client.stop();

    // Check for Modbus exception.
    if (response[0] == 0x82)
    {
        Serial.print("[MODBUS] Status exception: ");
        Serial.println(response[1]);
        return false;
    }

    // Normal response must contain two data bytes.
    if (response[0] != 0x02 ||
        response[1] != 2 ||
        responseLength != 5)
    {
        return false;
    }

    status =
        (uint16_t)response[2] |
        ((uint16_t)response[3] << 8);

    status &= 0x07FF;

    return true;
}

static bool enableRobot()
{
    return pulseRobotCoil(ENABLE_COIL, "Enable");
}

static bool disableRobot()
{
    Serial.println("[DOBOT] Disabling robot...");
    return pulseRobotCoil(DISABLE_COIL, "Disable");
}

static bool stopRobot()
{
    return pulseRobotCoil(STOP_COIL, "Stop");
}

static bool resetRobot()
{
    uint16_t status = 0;

    if (!readRobotStatus(status))
    {
        Serial.println("[DOBOT] Cannot read robot status");
        return false;
    }

    bool alarm = status & (1 << 8);
    bool collision = status & (1 << 9);

    if (alarm || collision)
    {
        Serial.println("[DOBOT] Alarm detected. Clearing alarms...");

        return pulseRobotCoil(
            RESET_COIL,
            "Clear alarm");
    }

    bool enabled = status & (1 << 7);

    if (!enabled)
    {
        Serial.println("[DOBOT] Enabling robot...");
        return enableRobot();
    }
    return true;
}

// ============================================================
// Status text
// ============================================================

static const char *getRobotStatusText(uint16_t status)
{
    bool running = status & (1 << 0);
    bool stopped = status & (1 << 1);
    bool paused = status & (1 << 2);
    bool safety = status & (1 << 3);
    bool safeSkin = status & (1 << 4);
    bool idle = status & (1 << 5);
    bool powered = status & (1 << 6);
    bool idleIndicator = status & (1 << 7);
    bool alarm = status & (1 << 8);
    bool collision = status & (1 << 9);
    bool dragMode = status & (1 << 10);

    if (alarm)
        return "Alarme ligado";
    if (collision)
        return "Colisão detectada";
    if (running)
        return "A executar";
    if (paused)
        return "Em pausa";
    if (dragMode)
        return "Modo livre";
    if (idleIndicator || idle)
        return "Inativo";
    if (stopped)
        return "Parado";
    if (powered)
        return "Ligado";
    if (safety)
        return "Postura de segurança";
    if (safeSkin)
        return "Pausa SafeSkin";

    return "Desconhecido";
}

static void updateRobotStatus()
{
    // Do not overwrite temporary messages.
    if (statusCooldownActive())
        return;

    uint16_t status = 0;
    bool success = readRobotStatus(status);

    // Check again because a button may have been pressed
    // while the Modbus request was in progress.
    if (statusCooldownActive())
        return;

    if (success)
    {
        const char *text = getRobotStatusText(status);

        Serial.print("[DOBOT] Status: ");
        Serial.println(text);

        setLabel(statusLabel, text);
    }
    else
    {
        Serial.println("[DOBOT] Status read failed");
        setLabel(statusLabel, "Desconectado");
    }
}

static void checkRobotInactivity()
{
    uint16_t status = 0;

    if (!readRobotStatus(status))
        return;

    bool running = status & (1 << 0);
    bool enabled = status & (1 << 7);
    bool alarm = status & (1 << 8);
    bool collision = status & (1 << 9);

    // Reset the timer if the robot is running, disabled,
    // or reporting an alarm/collision.
    if (!enabled || running || alarm || collision)
    {
        inactivityTimerStarted = false;
        return;
    }

    // Start counting inactivity.
    if (!inactivityTimerStarted)
    {
        inactiveSince = millis();
        inactivityTimerStarted = true;

        Serial.println("[DOBOT] Inactivity timer started.");
        return;
    }

    // Five minutes have elapsed.
    if (millis() - inactiveSince >= INACTIVITY_TIMEOUT)
    {
        Serial.println("[DOBOT] Inactive for 5 minutes. Disabling...");

        inactivityTimerStarted = false;

        if (disableRobot())
        {
            Serial.println("[DOBOT] Automatically disabled.");
            showPopup(
                PopupType::Information,
                "Inatividade",
                "Robô bloqueado por inatividade.", PopupBehaviour::Local);
        }
        else
            Serial.println("[DOBOT] Automatic disable failed.");
    }
}

// ============================================================
// Enable and start program
// ============================================================

static bool tryGetRobotEnabled(bool &enabled)
{
    uint16_t status = 0;

    if (!readRobotStatus(status))
        return false;

    enabled = (status & (1 << 7)) != 0;
    return true;
}

static bool enableOrStartProgram()
{
    bool enabled = false;

    if (!tryGetRobotEnabled(enabled))
    {
        Serial.println("[DOBOT] Cannot determine robot enabled state");
        return false;
    }

    if (!enabled)
    {
        Serial.println("[DOBOT] Robot is not enabled. Enabling...");
        return enableRobot();
    }

    Serial.println("[DOBOT] Robot already enabled. Starting main project...");

    return selectAndStartProject(
        MAIN_PROJECT,
        "Main");
}

bool dobot_wait_for_connection(uint32_t timeout)
{
    unsigned long startTime = millis();

    while (!messageClient.connected())
    {
        if (millis() - startTime >= timeout)
        {
            Serial.println("[TCP] Connection timeout");
            return false;
        }

        vTaskDelay(pdMS_TO_TICKS(50));
    }

    Serial.println("[TCP] Dobot connected");
    return true;
}

// ============================================================
// Command processing
// ============================================================

static void processRobotCommand(RobotCommand command)
{
    switch (command)
    {
    case RobotCommand::Present:
    {
        bool enabled = false;

        if (!tryGetRobotEnabled(enabled))
        {
            Serial.println("[DOBOT] Cannot determine robot enabled state");
            break;
        }

        if (!enabled)
            enableRobot();

        if (!selectAndStartProject(MAIN_PROJECT, "Main"))
            break;

        if (!dobot_wait_for_connection(10000))
        {
            Serial.println("[TCP] Lua script failed to connect");
            break;
        }

        Serial.println("[DOBOT] Sending PRESENT...");
        bool success = dobot_send_message("PRESENT");

        Serial.println(success
                           ? "[DOBOT] PRESENT sent successfully"
                           : "[DOBOT] Failed to send PRESENT");

        break;
    }
    case RobotCommand::Home:
    {
        bool enabled = false;

        if (!tryGetRobotEnabled(enabled))
        {
            Serial.println("[DOBOT] Cannot determine robot enabled state");
            break;
        }

        if (!enabled)
            enableRobot();

        if (!selectAndStartProject(MAIN_PROJECT, "Main"))
            break;

        if (!dobot_wait_for_connection(10000))
        {
            Serial.println("[TCP] Lua script failed to connect");
            break;
        }

        Serial.println("[DOBOT] Sending HOME...");
        bool success = dobot_send_message("HOME");

        Serial.println(success
                           ? "[DOBOT] HOME sent successfully"
                           : "[DOBOT] Failed to send HOME");

        break;
    }
    case RobotCommand::OpenBox:
    {
        bool enabled = false;

        if (!tryGetRobotEnabled(enabled))
        {
            Serial.println("[DOBOT] Cannot determine robot enabled state");
            break;
        }

        if (!enabled)
            enableRobot();

        if (!selectAndStartProject(MAIN_PROJECT, "Main"))
            break;

        if (!dobot_wait_for_connection(10000))
        {
            Serial.println("[TCP] Lua script failed to connect");
            break;
        }

        Serial.println("[DOBOT] Sending OPEN_BOX...");
        bool success = dobot_send_message("OPEN_BOX");

        Serial.println(success
                           ? "[DOBOT] OPEN_BOX sent successfully"
                           : "[DOBOT] Failed to send OPEN_BOX");

        break;
    }
    case RobotCommand::CloseBox:
    {
        bool enabled = false;

        if (!tryGetRobotEnabled(enabled))
        {
            Serial.println("[DOBOT] Cannot determine robot enabled state");
            break;
        }

        if (!enabled)
            enableRobot();

        if (!selectAndStartProject(MAIN_PROJECT, "Main"))
            break;

        if (!dobot_wait_for_connection(10000))
        {
            Serial.println("[TCP] Lua script failed to connect");
            break;
        }

        Serial.println("[DOBOT] Sending CLOSE_BOX...");
        bool success = dobot_send_message("CLOSE_BOX");

        Serial.println(success
                           ? "[DOBOT] CLOSE_BOX sent successfully"
                           : "[DOBOT] Failed to send CLOSE_BOX");

        break;
    }
    case RobotCommand::PutBox:
    {
        bool enabled = false;

        if (!tryGetRobotEnabled(enabled))
        {
            Serial.println("[DOBOT] Cannot determine robot enabled state");
            break;
        }

        if (!enabled)
            enableRobot();

        if (!selectAndStartProject(MAIN_PROJECT, "Main"))
            break;

        if (!dobot_wait_for_connection(10000))
        {
            Serial.println("[TCP] Lua script failed to connect");
            break;
        }

        Serial.println("[DOBOT] Sending PUT_BOX...");
        bool success = dobot_send_message("PUT_BOX");

        Serial.println(success
                           ? "[DOBOT] PUT_BOX sent successfully"
                           : "[DOBOT] Failed to send PUT_BOX");

        break;
    }
    case RobotCommand::Stop:
    {
        bool success = stopRobot();

        Serial.println(
            success
                ? "[DOBOT] Stop completed"
                : "[DOBOT] Stop failed");
        break;
    }

    case RobotCommand::Reset:
    {
        bool success = resetRobot();

        Serial.println(
            success
                ? "[DOBOT] Alarm reset completed"
                : "[DOBOT] Alarm reset failed");
        break;
    }

    case RobotCommand::Disable:
    {

        bool success = disableRobot();

        Serial.println(
            success
                ? "[DOBOT] Alarm disable completed"
                : "[DOBOT] Alarm disable failed");
        break;
    }
    }
}

// ============================================================
// Background FreeRTOS task
// ============================================================

static void robotCommandTask(void *parameter)
{
    RobotCommand command;

    Serial.println("[TASK] Dobot task started");

    unsigned long lastStatusPoll = 0;

    while (true)
    {
        robotMessagesUpdate();

        if (xQueueReceive(commandQueue, &command, 0) == pdPASS)
        {
            processRobotCommand(command);
        }

        if (millis() - lastStatusPoll >= 1000)
        {
            lastStatusPoll = millis();

            updateRobotStatus();
            checkRobotInactivity();
        }

        vTaskDelay(pdMS_TO_TICKS(10));
    }
}

// ============================================================
// Public API
// ============================================================

void dobot_set_ui_labels(
    lv_obj_t *status)
{
    statusLabel = status;
}

bool dobot_init()
{
    // Initialize Ethernet.

    Serial.println("[INIT] Initializing W5500");

    pinMode(ETH_CS, OUTPUT);
    digitalWrite(ETH_CS, HIGH);

    SPI.begin(
        ETH_SCK,
        ETH_MISO,
        ETH_MOSI,
        ETH_CS);

    Ethernet.init(ETH_CS);

    Ethernet.begin(
        mac,
        localIP,
        zeroIP,
        zeroIP,
        subnet);

    Ethernet.setRetransmissionTimeout(300);
    Ethernet.setRetransmissionCount(1);

    delay(250);

    Serial.print("[ETH] Local IP: ");
    Serial.println(Ethernet.localIP());

    Serial.print("[ETH] Hardware status: ");
    Serial.println((int)Ethernet.hardwareStatus());

    Serial.print("[ETH] Link status: ");
    Serial.println((int)Ethernet.linkStatus());

    // Create command queue.

    commandQueue = xQueueCreate(
        COMMAND_QUEUE_LENGTH,
        sizeof(RobotCommand));

    if (commandQueue == nullptr)
    {
        Serial.println("[ERROR] Command queue creation failed");
        return false;
    }

    // Create background task.

    BaseType_t result = xTaskCreate(
        robotCommandTask,
        "DobotCommands",
        8192,
        nullptr,
        1,
        nullptr);

    if (result != pdPASS)
    {
        Serial.println("[ERROR] Dobot task creation failed");
        vQueueDelete(commandQueue);
        commandQueue = nullptr;
        return false;
    }

    return true;
}

static bool enqueueCommand(RobotCommand command, const char *message)
{
    if (commandQueue == nullptr)
        return false;

    if (xQueueSend(commandQueue, &command, 0) != pdPASS)
        return false;

    // Called from an LVGL callback: do not acquire the LVGL lock.
    if (message != nullptr && statusLabel != nullptr)
    {
        lv_label_set_text(statusLabel, message);
        lastLabelMessageTime = millis();
    }

    return true;
}

bool dobot_present()
{
    if (!enqueueCommand(RobotCommand::Present, "Starting..."))
        return false;

    return true;
}

bool dobot_home()
{
    if (!enqueueCommand(RobotCommand::Home, "Homing..."))
        return false;

    return true;
}

bool dobot_open_box()
{
    if (!enqueueCommand(RobotCommand::OpenBox, "A Abrir a Caixa..."))
        return false;

    return true;
}

bool dobot_close_box()
{
    if (!enqueueCommand(RobotCommand::CloseBox, "A Fechar a Caixa..."))
        return false;

    return true;
}

bool dobot_put_box()
{
    if (!enqueueCommand(RobotCommand::PutBox, "A Guardar a Caixa..."))
        return false;

    return true;
}

bool dobot_stop()
{
    if (!enqueueCommand(RobotCommand::Stop, "A Parar..."))
        return false;
    return true;
}

bool dobot_disable()
{
    if (!enqueueCommand(RobotCommand::Disable, "A Bloquear a Máquina..."))
        return false;
    return true;
}

bool dobot_reset()
{
    if (!enqueueCommand(RobotCommand::Reset, "A Repor a Máquina..."))
        return false;
    return true;
}

// ============================================================
// TCP message server
// ============================================================

void robotMessagesInit()
{
    messageServer.begin();
    Serial.print("[TCP] Ethernet link: ");
    Serial.println(Ethernet.linkStatus() == LinkON ? "ON" : "OFF");

    Serial.print("[TCP] ESP32 IP: ");
    Serial.println(Ethernet.localIP());

    Serial.print("[TCP] Server port: ");
    Serial.println(6001);
}

void popupOverlayShow(bool show)
{
    if (popupOverlay)
    {
        if (show)
        {
            lv_obj_clear_flag(popupOverlay, LV_OBJ_FLAG_HIDDEN);
        }
        else
        {
            lv_obj_add_flag(popupOverlay, LV_OBJ_FLAG_HIDDEN);
        }
    }
}

void popupOverlayInit()
{
    popupOverlay = lv_obj_create(lv_layer_top());

    // Full-screen dimensions
    lv_obj_set_size(popupOverlay, lv_pct(100), lv_pct(100));
    lv_obj_set_pos(popupOverlay, 0, 0);

    // Black background with 130/255 opacity
    lv_obj_set_style_bg_color(
        popupOverlay, lv_color_black(), LV_PART_MAIN);

    lv_obj_set_style_bg_opa(
        popupOverlay, 130, LV_PART_MAIN);

    // Remove borders, padding and rounded corners
    lv_obj_set_style_border_width(popupOverlay, 0, LV_PART_MAIN);
    lv_obj_set_style_pad_all(popupOverlay, 0, LV_PART_MAIN);
    lv_obj_set_style_radius(popupOverlay, 0, LV_PART_MAIN);

    // Prevent interaction with objects behind it
    lv_obj_add_flag(popupOverlay, LV_OBJ_FLAG_CLICKABLE);

    // Hidden until a popup is displayed
    popupOverlayShow(false);
}

void showPopup(
    PopupType type,
    const char *titleText,
    const char *description,
    PopupBehaviour behaviour)
{
    currentPopupBehaviour = behaviour;
    const uint8_t index = static_cast<uint8_t>(type);

    if (index >= sizeof(popupConfigs) / sizeof(popupConfigs[0]))
        return;

    const PopupConfig &config = popupConfigs[index];

    const bool isConfirmation = type == PopupType::Confirmation;

    const bool isResult =
        type == PopupType::Success ||
        type == PopupType::Error;

    // Select the appropriate popup objects
    lv_obj_t *popup;
    lv_obj_t *header;
    lv_obj_t *headerIcon;
    lv_obj_t *typeLabel;
    lv_obj_t *bodyIcon;
    lv_obj_t *title;
    lv_obj_t *text;
    lv_obj_t *button;

    // Finding the popup's objects
    if (isResult)
    {
        popup = objects.popup_result;
        header = objects.popup_result_header;
        headerIcon = objects.popup_result_icon_header;
        typeLabel = objects.popup_type_result;
        bodyIcon = objects.popup_result_icon_body;
        title = objects.popup_result_title;
        text = objects.popup_result_text;
        button = objects.popup_result_btn;
    }
    else
    {
        popup = objects.popup_notification;
        header = objects.popup_notification_header;
        headerIcon = objects.popup_notification_icon_header;
        typeLabel = objects.popup_type_notification;
        bodyIcon = objects.popup_notification_icon_body;
        title = objects.popup_notification_title;
        text = objects.popup_notification_text;
        button = objects.popup_notification_btn;
    }

    lv_color_t color = lv_color_hex(config.color);
    lv_color_t secColor = lv_color_hex(config.secColor);

    if (!lvgl_port_lock(-1))
        return;

    // Header
    lv_obj_set_style_bg_color(
        header, color, LV_PART_MAIN);

    lv_img_set_src(
        headerIcon, config.Icon);

    lv_label_set_text(
        typeLabel, config.typeLabel);

    // Body icon
    lv_img_set_src(
        bodyIcon, config.Icon);

    lv_obj_set_style_img_recolor(
        bodyIcon, color, LV_PART_MAIN);

    lv_obj_set_style_img_recolor_opa(
        bodyIcon, LV_OPA_COVER, LV_PART_MAIN);

    // Variable text
    lv_label_set_text(title, titleText);
    lv_label_set_text(text, description);

    // Main button colours
    lv_obj_set_style_bg_color(
        button, color, LV_PART_MAIN);

    lv_obj_set_style_bg_grad_color(
        button, secColor, LV_PART_MAIN);

    // Button layout
    if (isConfirmation)
    {
        // Notification confirmation: show cancel button
        lv_obj_clear_flag(
            objects.popup_notification_cancel,
            LV_OBJ_FLAG_HIDDEN);

        lv_obj_set_pos(
            objects.popup_notification_btn,
            lv_pct(19),
            lv_pct(-20));

        lv_label_set_text(
            objects.popup_notification_btn_label,
            "YES");
    }
    else
    {
        lv_obj_add_flag(
            objects.popup_notification_cancel,
            LV_OBJ_FLAG_HIDDEN);

        lv_obj_align(
            objects.popup_notification_btn,
            LV_ALIGN_BOTTOM_MID,
            lv_pct(0),
            lv_pct(-20));

        lv_label_set_text(
            objects.popup_notification_btn_label,
            "OK");
    }

    // Display popup
    popupOverlayShow();

    lv_obj_clear_flag(popup, LV_OBJ_FLAG_HIDDEN);

    lv_obj_move_foreground(popup);

    lvgl_port_unlock();
}

bool dobot_send_message(const char *message)
{
    Serial.println("[TCP SEND] Attempting to send message...");

    Serial.print("[TCP SEND] Message: ");
    Serial.println(message);

    Serial.print("[TCP SEND] Client valid: ");
    Serial.println((bool)messageClient);

    Serial.print("[TCP SEND] Connected: ");
    Serial.println(messageClient.connected());

    if (!messageClient || !messageClient.connected())
    {
        Serial.println("[TCP SEND] ERROR: No connected client");
        return false;
    }

    size_t sent = messageClient.println(message);

    Serial.print("[TCP SEND] Bytes sent: ");
    Serial.println(sent);

    return sent > 0;
}

void robotMessagesUpdate()
{
    // Accept a new client if there is no active connection.
    if (!messageClient || !messageClient.connected())
    {
        static unsigned long lastDebug = 0;

        if (millis() - lastDebug >= 2000)
        {
            lastDebug = millis();

            // Serial.print("[TCP] Server running, client connected: ");
            // Serial.println(messageClient.connected());
        }

        EthernetClient newClient = messageServer.accept();

        if (newClient)
        {
            messageClient = newClient;

            Serial.println("[TCP] Dobot connected!");
            Serial.print("[TCP] Client IP: ");
            Serial.println(messageClient.remoteIP());
        }
    }

    if (!messageClient)
        return;

    while (messageClient.available())
    {
        char c = messageClient.read();

        if (c == '\n')
        {
            incomingMessage.trim();

            if (incomingMessage.length() > 0)
            {
                Serial.print("[DOBOT MESSAGE] ");
                Serial.println(incomingMessage);

                if (incomingMessage == "POPUP_ACK")
                {
                    Serial.println("[TCP] Popup acknowledgement received");

                    lvgl_port_lock(-1);

                    lv_obj_add_flag(objects.popup_notification, LV_OBJ_FLAG_HIDDEN);
                    lv_obj_add_flag(objects.popup_result, LV_OBJ_FLAG_HIDDEN);
                    popupOverlayShow(false);

                    lvgl_port_unlock();
                }
                else if (incomingMessage == "NO KEYCHAIN")
                {
                    showPopup(PopupType::Warning, "Sem Porta-Chaves", "A caixa está vazia!");
                }
                else if (incomingMessage == "GRAB BOX")
                {
                    showPopup(PopupType::Warning, "Não foi possível agarrar a caixa", "Por favor, verifique o robô.");
                }
                else if (incomingMessage == "TAKE KEYCHAIN")
                {
                    showPopup(PopupType::Confirmation, "Tire o seu presente", "O seu porta-chaves está entregue!");
                }
                else if (incomingMessage == "GRAB LID")
                {
                    showPopup(PopupType::Warning, "Não foi possível agarrar a tampa", "Por favor, verifique o robô.");
                }
                else if (incomingMessage == "REFILL")
                {
                    showPopup(PopupType::Confirmation, "Reabastece a caixa", "A caixa foi reabastecida:");
                }
            }

            incomingMessage = "";
        }
        else if (incomingMessage.length() < 128)
        {
            incomingMessage += c;
        }
    }

    if (!messageClient.connected())
    {
        messageClient.stop();
        incomingMessage = "";

        Serial.println("[TCP] Dobot disconnected");
    }
}