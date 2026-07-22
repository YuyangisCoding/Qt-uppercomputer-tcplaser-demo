#pragma once

#include <QWidget>

class StageView final : public QWidget
{
public:
    explicit StageView(QWidget* parent = nullptr);

    void setPositionMm(double positionMm);
    void setTargetMm(double targetMm);
    void setMachineFlags(
        bool homed,
        bool moving,
        bool estop,
        bool alarm
    );

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    double positionMm_ = 0.0;
    double targetMm_ = 0.0;
    bool homed_ = false;
    bool moving_ = false;
    bool estop_ = false;
    bool alarm_ = false;
};
