#pragma once

#include <Arduino.h>

namespace Dobot
{
    enum class RobotState
    {
        Disconnected,
        Running,
        Stopped,
        Paused,
        Idle,
        Alarm,
        Collision,
        Unknown
    };

    bool startProgram(uint16_t program);
    bool stop();
    bool resetAlarms();

    RobotState readRobotState();
}