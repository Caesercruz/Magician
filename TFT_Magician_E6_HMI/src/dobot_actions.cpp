static bool readContactBits(uint8_t bits[2])
{
    uint8_t request[12] = {
        uint8_t(transactionID >> 8),
        uint8_t(transactionID),

        0x00, 0x00,       // Protocol ID
        0x00, 0x06,       // Message length

        MODBUS_UNIT_ID,
        0x02,             // Read Discrete Inputs

        0x00, 0x00,       // Starting address: 0
        0x00, 0x0B        // Number of bits: 11
    };

    uint8_t response[11];

    bool result = sendRequest(
        request, sizeof(request),
        response, sizeof(response)
    );

    transactionID++;

    if (!result)
        return false;

    // Expect two bytes containing 11 status bits
    if (response[8] != 2)
        return false;

    bits[0] = response[9];
    bits[1] = response[10];

    return true;
}