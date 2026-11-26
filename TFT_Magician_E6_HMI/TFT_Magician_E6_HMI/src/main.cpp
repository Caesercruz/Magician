
#include <Arduino.h>
#include <SPI.h>
#include <Ethernet.h>

#include "ui/ui.h"
#include "lvgl_port.h"

// --------------------------------------------------
// Ethernet configuration
// --------------------------------------------------

constexpr int ETH_SCK = 12;
constexpr int ETH_MISO = 13;
constexpr int ETH_MOSI = 11;
constexpr int ETH_CS = 6;

byte mac[] = {0x02, 0xE6, 0x00, 0x00, 0x00, 0x10};

IPAddress ip(192, 168, 5, 10);
IPAddress robot(192, 168, 5, 1);
IPAddress mask(255, 255, 255, 0);
IPAddress zero(0, 0, 0, 0);

constexpr uint16_t MODBUS_PORT = 502;
constexpr uint8_t MODBUS_UNIT_ID = 1;

uint16_t transactionID = 0;

unsigned long lastStatusUpdate = 0;
constexpr unsigned long STATUS_UPDATE_INTERVAL = 500;


// --------------------------------------------------
// Screen button callbacks
// --------------------------------------------------

bool readExact(EthernetClient &client, uint8_t *buffer, size_t length)
{
    size_t received = 0;
    unsigned long start = millis();

    while (received < length)
    {
        if (client.available())
        {
            int count = client.read(buffer + received, length - received);

            if (count > 0)
                received += count;
        }

        if (millis() - start > 1000)
            return false;

        if (!client.connected() && !client.available())
            return false;
    }

    return true;
}

bool writeRobotCoil(uint16_t address, bool value)
{
    EthernetClient client;
    client.setConnectionTimeout(800);

    if (!client.connect(robot, MODBUS_PORT))
        return false;

    uint8_t request[12];
    uint16_t id = ++transactionID;

    // Modbus TCP header
    request[0] = id >> 8;
    request[1] = id & 0xFF;
    request[2] = 0;
    request[3] = 0;
    request[4] = 0;
    request[5] = 6;
    request[6] = MODBUS_UNIT_ID;

    // Function code 05: Write Single Coil
    request[7] = 0x05;

    request[8] = address >> 8;
    request[9] = address & 0xFF;

    request[10] = value ? 0xFF : 0x00;
    request[11] = 0x00;

    if (client.write(request, sizeof(request)) != sizeof(request))
    {
        client.stop();
        return false;
    }

    // Function 05 response echoes the request
    uint8_t response[12];

    if (!readExact(client, response, sizeof(response)))
    {
        client.stop();
        return false;
    }

    client.stop();

    return response[0] == request[0] &&
           response[1] == request[1] &&
           response[7] == 0x05 &&
           response[8] == request[8] &&
           response[9] == request[9] &&
           response[10] == request[10] &&
           response[11] == request[11];
}

bool enableRobot()
{
    if (!writeRobotCoil(3, false))
        return false;

    delay(50);

    if (!writeRobotCoil(3, true))
        return false;

    delay(50);

    if (!writeRobotCoil(3, false))
        return false;

    return true;
}

static void start_clicked(lv_event_t * e)
{
    lv_label_set_text(objects.estado_maquina, "Enabling...");

    if (enableRobot())
    {
        lv_label_set_text(objects.estado_maquina, "Enable command sent");
    }
    else
    {
        lv_label_set_text(objects.estado_maquina, "Enable failed");
    }
}

static void stop_clicked(lv_event_t * e)
{
    lv_label_set_text(objects.estado_maquina, "Stopping...");

    if (writeRobotCoil(1, false) &&
        writeRobotCoil(1, true) &&
        writeRobotCoil(1, false))
    {
        lv_label_set_text(objects.estado_maquina, "Stop command sent");
    }
    else
    {
        lv_label_set_text(objects.estado_maquina, "Stop failed");
    }
}


// --------------------------------------------------
// Modbus TCP helpers
// --------------------------------------------------




// --------------------------------------------------
// Read Dobot status
// --------------------------------------------------

bool readRobotStatus(uint16_t &status)
{
    EthernetClient client;
    client.setConnectionTimeout(800);

    if (!client.connect(robot, MODBUS_PORT))
        return false;

    uint8_t request[12];

    uint16_t id = ++transactionID;

    // Transaction ID
    request[0] = id >> 8;
    request[1] = id & 0xFF;

    // Protocol ID
    request[2] = 0;
    request[3] = 0;

    // Remaining message length
    request[4] = 0;
    request[5] = 6;

    // Unit ID
    request[6] = MODBUS_UNIT_ID;

    // Function code 02: Read Discrete Inputs
    request[7] = 0x02;

    // Starting address
    request[8] = 0;
    request[9] = 0;

    // Number of bits
    request[10] = 0;
    request[11] = 11;

    if (client.write(request, sizeof(request)) != sizeof(request))
    {
        client.stop();
        return false;
    }

    // Read MBAP header
    uint8_t header[7];

    if (!readExact(client, header, sizeof(header)))
    {
        client.stop();
        return false;
    }

    uint16_t responseID =
        ((uint16_t)header[0] << 8) | header[1];

    uint16_t protocolID =
        ((uint16_t)header[2] << 8) | header[3];

    uint16_t responseLength =
        ((uint16_t)header[4] << 8) | header[5];

    if (responseID != id ||
        protocolID != 0 ||
        header[6] != MODBUS_UNIT_ID ||
        responseLength < 3 ||
        responseLength > 254)
    {
        client.stop();
        return false;
    }

    uint8_t response[254];

    size_t remaining = responseLength - 1;

    if (!readExact(client, response, remaining))
    {
        client.stop();
        return false;
    }

    client.stop();

    // Check function code and byte count
    if (response[0] != 0x02 || response[1] < 2)
        return false;

    // Extract 11 status bits
    status = response[2] | ((uint16_t)response[3] << 8);

    return true;
}


// --------------------------------------------------
// Convert status bits into text
// --------------------------------------------------

const char *getRobotStatusText(uint16_t status)
{
    bool running   = status & (1 << 0);
    bool stopped   = status & (1 << 1);
    bool paused    = status & (1 << 2);
    bool safety    = status & (1 << 3);
    bool safeSkin  = status & (1 << 4);
    bool idle      = status & (1 << 5);
    bool power     = status & (1 << 6);
    bool enabling  = status & (1 << 7);
    bool alarm     = status & (1 << 8);
    bool collision = status & (1 << 9);
    bool drag      = status & (1 << 10);

    if (alarm)     return "Alarm";
    if (collision) return "Collision";
    if (safeSkin)  return "SafeSkin pause";
    if (safety)    return "Safety posture";
    if (paused)    return "Paused";
    if (running)   return "Running";
    if (drag)      return "Drag mode";
    if (enabling)  return "Enabling";
    if (idle)      return "Idle";
    if (stopped)   return "Stopped";
    if (power)     return "Powered";

    return "Unknown";
}




// --------------------------------------------------
// Update screen label with robot status
// --------------------------------------------------

void updateRobotStatus()
{
    uint16_t status;
    const char *statusText;

    if (readRobotStatus(status))
    {
        statusText = getRobotStatusText(status);
    }
    else
    {
        statusText = "Disconnected";
    }

    if (lvgl_port_lock(-1))
    {
        lv_label_set_text(objects.estado_maquina, statusText);
        lvgl_port_unlock();
    }

    Serial.print("Robot status: ");
    Serial.println(statusText);
}


// --------------------------------------------------
// Setup
// --------------------------------------------------

void setup()
{
    Serial.begin(115200);
    delay(1000);

    // Initialize W5500
    pinMode(ETH_CS, OUTPUT);
    digitalWrite(ETH_CS, HIGH);

    SPI.begin(ETH_SCK, ETH_MISO, ETH_MOSI, ETH_CS);

    Ethernet.init(ETH_CS);
    Ethernet.begin(mac, ip, zero, zero, mask);

    Ethernet.setRetransmissionTimeout(300);
    Ethernet.setRetransmissionCount(1);

    Serial.print("IP local: ");
    Serial.println(Ethernet.localIP());

    // Initialize touchscreen
    static esp_lcd_touch_handle_t tp_handle = NULL;
    tp_handle = touch_gt911_init();

    // Initialize LCD
    static esp_lcd_panel_handle_t panel_handle = NULL;
    panel_handle = waveshare_esp32_s3_rgb_lcd_init();

    // Initialize LVGL
    ESP_ERROR_CHECK(lvgl_port_init(panel_handle, tp_handle));

    // Initialize EEZ Studio UI and callbacks
    if (lvgl_port_lock(-1))
    {
        ui_init();

        lv_obj_add_event_cb(
            objects.start,
            start_clicked,
            LV_EVENT_CLICKED,
            NULL
        );

        lv_obj_add_event_cb(
            objects.stop,
            stop_clicked,
            LV_EVENT_CLICKED,
            NULL
        );

        lv_label_set_text(objects.estado_maquina, "Connecting...");

        lvgl_port_unlock();
    }
}


// --------------------------------------------------
// Main loop
// --------------------------------------------------

void loop()
{
    if (millis() - lastStatusUpdate >= STATUS_UPDATE_INTERVAL)
    {
        lastStatusUpdate = millis();
        updateRobotStatus();
    }

    delay(5);
}
