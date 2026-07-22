#pragma once

#include <QString>

namespace UiText
{
inline QString machineState(
    bool homed,
    bool moving,
    bool homing,
    bool estop,
    bool alarm
)
{
    if (estop) {
        return QStringLiteral("紧急停止");
    }

    if (alarm) {
        return QStringLiteral("报警");
    }

    if (homing) {
        return QStringLiteral("正在回零");
    }

    if (moving) {
        return QStringLiteral("正在移动");
    }

    if (homed) {
        return QStringLiteral("就绪");
    }

    return QStringLiteral("未回零");
}

inline QString logDirection(const QString& direction)
{
    if (direction == QStringLiteral("INFO")) {
        return QStringLiteral("信息");
    }

    if (direction == QStringLiteral("ERROR")) {
        return QStringLiteral("错误");
    }

    if (direction == QStringLiteral("TX")) {
        return QStringLiteral("发送");
    }

    if (direction == QStringLiteral("RX")) {
        return QStringLiteral("接收");
    }

    return direction;
}
}
