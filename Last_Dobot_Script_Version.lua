-- ============================================================
-- Connection and setup
-- ============================================================

local socket = nil

function ConnectToESP32()
    local err

    err, socket = TCPCreate(false, "192.168.200.10", 6001)

    if err ~= 0 then
        print("Failed to create TCP connection: " .. tostring(err))
        return false
    end

    err = TCPStart(socket, 5)

    if err ~= 0 then
        print("Failed to connect to ESP32: " .. tostring(err))
        return false
    end

    print("Connected to ESP32")
    return true
end

function ReceiveCommand()
    print("Waiting for command...")

    if socket == nil then
        print("TCP socket is nil")
        return nil
    end

    local err, response = TCPRead(socket, 0, "string")

    if err ~= 0 then
        print("TCPRead error: " .. tostring(err))
        return nil
    end

    response = string.gsub(response, "[\r\n]", "")
    response = string.gsub(response, "^%s*(.-)%s*$", "%1")

    print("Received command: [" .. response .. "]")

    return response
end

function GoHome()
    ToolDO(1, OFF)
    MovJ(P1)
end

-- ============================================================
-- TCP communication
-- ============================================================

function SendMessage(message)
    local err = TCPWrite(socket, message .. "\n")

    if err ~= 0 then
        print("Failed to send: " .. message)
        return false
    end

    return true
end

function ReceiveCommand()
    print("Waiting for ESP32 command...")

    local err, response = TCPRead(socket, 0, "string")

    if err ~= 0 then
        print("Failed to receive command")
        return nil
    end

    response = string.gsub(response, "[\r\n]", "")
    response = string.gsub(response, "^%s*(.-)%s*$", "%1")

    print("Command received: [" .. response .. "]")

    return response
end

function WaitForPopupResponse()
    print("Waiting for popup response...")

    local readErr, response = TCPRead(socket, 0, "string")

    if readErr ~= 0 then
        print("Failed to receive popup response")
        return nil
    end

    response = string.gsub(response, "[\r\n]", "")
    response = string.gsub(response, "^%s*(.-)%s*$", "%1")

    print("Received: [" .. response .. "]")

    if response == "POPUP_CLOSED" or response == "POPUP_CANCELED" then
        local writeErr = TCPWrite(socket, "POPUP_ACK\n")

        if writeErr ~= 0 then
            print("Failed to send popup acknowledgement")
            return nil
        end

        print("Popup acknowledgement sent")
    end

    return response
end

-- ============================================================
-- Check Suction
-- ============================================================

function CheckSuction(fails)
    if fails == nil then fails = 5 end

    for i = 1, fails do
        Wait(500)

        if ToolDI(1) == ON then
            return true
        end
    end

    return false
end

-- ============================================================
-- Open Lid
-- ============================================================

function OpenLid()
    MovJ(P9)
    MovJ(P10)
    MovJ(P16)
    MovJ(P11)
    MovJ(P12)

    ToolDO(1, OFF)
    Wait(800)

    MovJ(P13)
end

-- ============================================================
-- Lift Box
-- ============================================================

function LiftBox(placeOnly)
    if placeOnly then
        MovJ(P5)
        MovJ(P2)

        ToolDO(1, OFF)

        return true
    end

    MovJ(P4)
    MovJ(P3)
    MovJ(P2)

    ToolDO(1, ON)

    if not CheckSuction() then
        SendMessage("GRAB BOX")
        GoHome()
        return false
    end

    MovJ(P5)
    MovJ(P6)

    SendMessage("TAKE KEYCHAIN")

    local response = WaitForPopupResponse()

    if response ~= "POPUP_CLOSED" then
        print("Keychain popup was not confirmed")
        return false
    end

    MovJ(P5)
    MovJ(P2)

    ToolDO(1, OFF)

    return true
end

-- ============================================================
-- Close Lid
-- ============================================================

function CloseLid()
    MovJ(P4)
    MovJ(P11)
    MovJ(P12)

    ToolDO(1, ON)

    if not CheckSuction() then
        SendMessage("GRAB LID")
        GoHome()
        return false
    end

    MovJ(P11)
    MovJ(P16)
    MovJ(P10)

    MovJ(P14)
    MovJ(P15)

    ToolDO(1, OFF)
    MovJ(P7)

    return true
end

-- ============================================================
-- Main Program
-- ============================================================

function Main()
    GoHome()
    
    -- Check if box has a keychain
    if DI(8) == ON then
        SendMessage("NO KEYCHAIN")

        local response = WaitForPopupResponse()

        if response == "POPUP_CLOSED" then
            print("Waiting for refill...")

            while DI(8) == ON do
                Wait(100)
            end
        end

        return
    end

    -- Pick up and open lid
    MovJ(P7)
    MovJ(P8)

    ToolDO(1, ON)

    if not CheckSuction() then
        SendMessage("GRAB LID")
        GoHome()
        return
    end

    OpenLid()

    if not LiftBox(false) then
        return
    end

    -- Check if a keychain is available
    if DI(8) == OFF then
        CloseLid()
    else
        SendMessage("REFILL")

        local response = WaitForPopupResponse()

        if response == "POPUP_CLOSED" then
            while DI(8) == ON do
                Wait(100)
            end

            CloseLid()

        elseif response == "POPUP_CANCELED" then
            CloseLid()
        end
    end

    GoHome()
    SendMessage("END")
end

-- ============================================================
-- Command dispatcher
-- ============================================================

function ExecuteCommand(command)

    if command == "PRESENT" then
        Main()

    elseif command == "HOME" then
            print("Home")
        GoHome()

    elseif command == "OPEN_LID" then
        OpenLid()

    elseif command == "LIFT_BOX" then
        LiftBox(false)
        
    elseif command == "PUT_BOX" then
        LiftBox(true)

    elseif command == "CLOSE_LID" then
        CloseLid()

    else
        print("Unknown command: " .. tostring(command))
    end
end

-- ============================================================
-- Program entry point
-- ============================================================

if ConnectToESP32() then
    local command = ReceiveCommand()

    if command ~= nil then
        ExecuteCommand(command)
    end
end