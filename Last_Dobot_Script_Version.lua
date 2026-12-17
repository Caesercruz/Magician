-- Connect to the ESP32
function Reset()
    ToolDO(1, OFF)
    MovJ(P1) -- Home
end

function ConnectToESP32()
    local esp32IP = "192.168.200.10"
    local port = 6001

    err, socket = TCPCreate(false, esp32IP, port)

    if err == 0 then err = TCPStart(socket, 5) end

    if err ~= 0 then
        print("Could not connect to ESP32. Error: " .. err)
    else
        print("Connected to ESP32")
    end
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

    if response == "POPUP_CLOSED" then
        local writeErr = TCPWrite(socket, "POPUP_ACK\n")

        if writeErr ~= 0 then
            print("Failed to send popup acknowledgement")
            return nil
        end

        print("Popup acknowledgement sent")
    end

    return response
end

--------------------------------------------
--------------Check Suction----------------
--------------------------------------------

function CheckSuction(fails)
    if (fails == nil) then fails = 5 end

    for i = 1, fails do
        Wait(500)

        if (ToolDI(1) == ON) then return true end
    end

    return false
end

--------------------------------------------
------------------Open Lid------------------
--------------------------------------------

function OpenLid()
    MovJ(P9) -- Open Lid
    MovJ(P10) -- Lift Lid
    MovJ(P16) -- In-Between
    MovJ(P11) -- Carry Lid
    MovJ(P12) -- Drop Lid

    ToolDO(1, OFF)
    Wait(800)

    MovJ(P13) -- Get away from Lid
end

--------------------------------------------
------------------Lift Box------------------
--------------------------------------------

function LiftBox()
    MovJ(P4)
    MovJ(P3)
    MovJ(P2) -- Box

    ToolDO(1, ON)

    if (not CheckSuction()) then
        TCPWrite(socket, "GRAB BOX\n")
        Reset()
        return false
    end

    MovJ(P5) -- Lift Box
    MovJ(P6) -- Give Box
    TCPWrite(socket, "TAKE KEYCHAIN\n")
    WaitForPopupResponse()

    MovJ(P5) -- Lift Box Pos
    MovJ(P2) -- Box Pos

    ToolDO(1, OFF)

    return true
end

---------------------------------------------
------------------Close Lid------------------
---------------------------------------------

function closeLid()
    MovJ(P4) -- Get away from Lid
    MovJ(P11) -- Carry Lid
    MovJ(P12) -- Drop Lid
    ToolDO(1, ON)
    if (not CheckSuction()) then
        TCPWrite(socket, "GRAB LID\n")
        Reset()
        return
    end

    MovJ(P11) -- Lift Lid
    MovJ(P16) -- In-Between
    MovJ(P10) -- Carry Lid

    MovJ(P14) -- Put Lid
    MovJ(P15) -- Close Lid

    ToolDO(1, OFF)
    MovJ(P7) -- Prox Lid
end

--------------------------------------------
----------------Main Program----------------
--------------------------------------------

ConnectToESP32()

Reset()

-- Check if box has gift
if (DI(8) == ON) then
    TCPWrite(socket, "NO KEYCHAIN\n")
    WaitForPopupResponse()
    return
end

MovJ(P7) -- Prox Lid
MovJ(P8) -- Lid Pos

ToolDO(1, ON)

if (not CheckSuction()) then
    TCPWrite(socket, "GRAB LID\n")
    Reset()
    return
end

OpenLid()

if (not LiftBox()) then return end
Wait(1000)

if (DI(8) == OFF) then closeLid() end

TCPWrite(socket, "REFILL\n")
response = WaitForPopupResponse()

if (response == "POPUP_CLOSED") then
    for i = 0, 9 do
        if (DI(8) == OFF) then
            closeLid()
            break
        end
        Wait(50)
    end
end

MovJ(P1) -- Home
TCPWrite(socket, "END\n")