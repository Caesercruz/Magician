
#include "dobot.h"

#include <SPI.h>
#include <Ethernet.h>
#include <lvgl.h>
#include "lvgl_port.h"

// ============================================================
// Ethernet / Dobot configuration
// ============================================================

#define ETH_SCK 12
#define ETH_MISO 13
#define ETH_MOSI 11
#define ETH_CS 6

static byte mac[] = {
    0x02, 0xE6, 0x00, 0x00, 0x00, 0x10
};

static IPAddress localIP(192, 168, 200, 10);
static IPAddress robotIP(192, 168, 200, 1);
static IPAddress subnet(255, 255, 255, 0);
static IPAddress zeroIP(0, 0, 0, 0);

static constexpr uint16_t MODBUS_PORT = 502;
static constexpr uint8_t MODBUS_UNIT_ID = 1;

static constexpr uint16_t START_COIL = 0;
static constexpr uint16_t STOP_COIL = 1;
static constexpr uint16_t ENABLE_COIL = 3;
static constexpr uint16_t RESET_COIL = 5;

// ============================================================
// UI references
// ============================================================

static lv_obj_t *statusLabel = nullptr;
static lv_obj_t *startLabel = nullptr;
static lv_obj_t *stopLabel = nullptr;
static lv_obj_t *resetLabel = nullptr;

// ============================================================
// Command queue
// ============================================================

enum class RobotCommand : uint8_t {
    Start,
    Stop,
    Reset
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

// ============================================================
// Modbus TCP helpers
// ============================================================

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
        0x00
    };

    if (client.write(request, sizeof(request)) != sizeof(request))
    {
        client.stop();
        return false;
    }

    uint8_t response[12];

    bool success = readExact(
        client,
        response,
        sizeof(response)
    );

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

static bool enableRobot()
{
    return pulseRobotCoil(ENABLE_COIL, "Enable");
}

static bool startProgram()
{
    return pulseRobotCoil(START_COIL, "Start program");
}

static bool stopRobot()
{
    return pulseRobotCoil(STOP_COIL, "Stop");
}

static bool resetRobot()
{
    return pulseRobotCoil(RESET_COIL, "Clear alarm");
}

// ============================================================
// Read robot status
// ============================================================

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
        0x00, 0x0B
    };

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
        responseLength > 10)
    {
        client.stop();
        return false;
    }

    uint8_t response[9] = {};
    size_t remaining = responseLength - 1;

    if (!readExact(client, response, remaining))
    {
        client.stop();
        return false;
    }

    client.stop();

    if (response[0] != 0x02 || response[1] < 2)
        return false;

    status =
        (uint16_t)response[2] |
        ((uint16_t)response[3] << 8);

    status &= 0x07FF;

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

    if (alarm) return "Alarm";
    if (collision) return "Collision";
    if (safety) return "Safety posture";
    if (safeSkin) return "SafeSkin pause";
    if (running) return "Running";
    if (paused) return "Paused";
    if (dragMode) return "Drag mode";
    if (idleIndicator || idle) return "Idle";
    if (stopped) return "Stopped";
    if (powered) return "Powered";

    return "Unknown";
}

static void updateRobotStatus()
{
    uint16_t status = 0;

    if (readRobotStatus(status))
    {
        const char *text = getRobotStatusText(status);

        Serial.print("[DOBOT] Status: ");
        Serial.println(text);

        setLabel(statusLabel, text);
    }
    else
    {
        Serial.println("[DOBOT] Status read failed");
        setLabel(statusLabel, "Disconnected");
    }
}

// ============================================================
// Enable and start program
// ============================================================

static bool isRobotEnabled()
{
    uint16_t status = 0;

    if (!readRobotStatus(status))
        return false;

    return (status & (1 << 7)) != 0;
}

static bool enableAndStartProgram()
{
    if (!isRobotEnabled())
    {
        Serial.println("[DOBOT] Enabling robot");

        if (!enableRobot())
            return false;

        unsigned long startTime = millis();
        bool ready = false;

        while (millis() - startTime < 10000)
        {
            if (isRobotEnabled())
            {
                ready = true;
                break;
            }

            delay(200);
        }

        if (!ready)
        {
            Serial.println("[DOBOT] Enable timeout");
            return false;
        }
    }

    Serial.println("[DOBOT] Starting default project");

    return startProgram();
}

// ============================================================
// Command processing
// ============================================================

static void processRobotCommand(RobotCommand command)
{
    switch (command)
    {
        case RobotCommand::Start:
        {
            bool success = enableAndStartProgram();

            Serial.println(
                success
                    ? "[DOBOT] Program start completed"
                    : "[DOBOT] Program start failed"
            );

            setLabel(startLabel, "Start");
            break;
        }

        case RobotCommand::Stop:
        {
            bool success = stopRobot();

            Serial.println(
                success
                    ? "[DOBOT] Stop completed"
                    : "[DOBOT] Stop failed"
            );

            setLabel(stopLabel, "Stop");
            break;
        }

        case RobotCommand::Reset:
        {
            bool success = resetRobot();

            Serial.println(
                success
                    ? "[DOBOT] Alarm reset completed"
                    : "[DOBOT] Alarm reset failed"
            );

            setLabel(resetLabel, "Reset");
            break;
        }
    }

    updateRobotStatus();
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
        if (xQueueReceive(commandQueue, &command, 0) == pdPASS)
        {
            processRobotCommand(command);
        }

        if (millis() - lastStatusPoll >= 1000)
        {
            lastStatusPoll = millis();
            updateRobotStatus();
        }

        vTaskDelay(pdMS_TO_TICKS(10));
    }
}

// ============================================================
// Public API
// ============================================================

void dobot_set_ui_labels(
    lv_obj_t *status,
    lv_obj_t *start,
    lv_obj_t *stop,
    lv_obj_t *reset)
{
    statusLabel = status;
    startLabel = start;
    stopLabel = stop;
    resetLabel = reset;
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
        ETH_CS
    );

    Ethernet.init(ETH_CS);

    Ethernet.begin(
        mac,
        localIP,
        zeroIP,
        zeroIP,
        subnet
    );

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
        sizeof(RobotCommand)
    );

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
        nullptr
    );

    if (result != pdPASS)
    {
        Serial.println("[ERROR] Dobot task creation failed");
        vQueueDelete(commandQueue);
        commandQueue = nullptr;
        return false;
    }

    return true;
}

static bool enqueueCommand(
    RobotCommand command,
    lv_obj_t *label,
    const char *pendingText)
{
    if (commandQueue == nullptr)
        return false;

    if (xQueueSend(commandQueue, &command, 0) != pdPASS)
    {
        Serial.println("[HMI] Command queue full");

        if (lvgl_port_lock(-1))
        {
            lv_label_set_text(label, "Busy");
            lvgl_port_unlock();
        }

        return false;
    }

    if (lvgl_port_lock(-1))
    {
        lv_label_set_text(label, pendingText);
        lvgl_port_unlock();
    }

    return true;
}

bool dobot_start()
{
    return enqueueCommand(
        RobotCommand::Start,
        startLabel,
        "Starting..."
    );
}

bool dobot_stop()
{
    return enqueueCommand(
        RobotCommand::Stop,
        stopLabel,
        "Stopping..."
    );
}

bool dobot_reset()
{
    return enqueueCommand(
        RobotCommand::Reset,
        resetLabel,
        "Resetting..."
    );
}
