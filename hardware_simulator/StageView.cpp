#include "hardware_simulator/StageView.hpp"
#include "shared/UiText.hpp"

#include <QFontMetrics>
#include <QPainter>
#include <QPaintEvent>
#include <QRectF>
#include <QtGlobal>

StageView::StageView(QWidget* parent)
    : QWidget(parent)
{
    setMinimumHeight(230);
}

void StageView::setPositionMm(double positionMm)
{
    positionMm_ = qBound(0.0, positionMm, 500.0);
    update();
}

void StageView::setTargetMm(double targetMm)
{
    targetMm_ = qBound(0.0, targetMm, 500.0);
    update();
}

void StageView::setMachineFlags(
    bool homed,
    bool moving,
    bool estop,
    bool alarm
)
{
    homed_ = homed;
    moving_ = moving;
    estop_ = estop;
    alarm_ = alarm;
    update();
}

void StageView::paintEvent(QPaintEvent* event)
{
    Q_UNUSED(event);

    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, true);

    const QRectF drawingArea = rect().adjusted(35, 35, -35, -45);
    const double railY = drawingArea.center().y();
    const double left = drawingArea.left();
    const double right = drawingArea.right();
    const double railWidth = right - left;

    painter.fillRect(rect(), palette().window());

    QPen railPen(palette().mid().color(), 8);
    railPen.setCapStyle(Qt::RoundCap);
    painter.setPen(railPen);
    painter.drawLine(
        QPointF(left, railY),
        QPointF(right, railY)
    );

    // 0 mm 位置的原点传感器。
    QPen homePen(QColor(35, 150, 90), 4);
    painter.setPen(homePen);
    painter.drawLine(
        QPointF(left, railY - 45),
        QPointF(left, railY + 45)
    );
    painter.drawText(
        QPointF(left - 12, railY + 72),
        "原点"
    );

    // 目标位置标记。
    const double targetX =
        left + (targetMm_ / 500.0) * railWidth;

    QPen targetPen(QColor(220, 145, 20), 2, Qt::DashLine);
    painter.setPen(targetPen);
    painter.drawLine(
        QPointF(targetX, railY - 55),
        QPointF(targetX, railY + 55)
    );
    painter.drawText(
        QPointF(targetX - 28, railY - 68),
        QString("目标 %1 mm").arg(targetMm_, 0, 'f', 1)
    );

    // 运动滑台。
    const double carriageX =
        left + (positionMm_ / 500.0) * railWidth;

    QRectF carriage(
        carriageX - 28,
        railY - 25,
        56,
        50
    );

    QColor carriageColor(60, 120, 210);

    if (estop_) {
        carriageColor = QColor(190, 45, 45);
    } else if (alarm_) {
        carriageColor = QColor(225, 125, 30);
    } else if (moving_) {
        carriageColor = QColor(70, 155, 95);
    }

    painter.setPen(QPen(Qt::black, 1));
    painter.setBrush(carriageColor);
    painter.drawRoundedRect(carriage, 8, 8);

    painter.setPen(Qt::white);
    painter.drawText(
        carriage,
        Qt::AlignCenter,
        "X"
    );

    painter.setPen(palette().text().color());
    painter.drawText(
        QRectF(left, drawingArea.bottom() + 5, railWidth, 30),
        Qt::AlignCenter,
        QString("位置：%1 mm   |   已回零：%2")
            .arg(positionMm_, 0, 'f', 1)
            .arg(homed_ ? "是" : "否")
    );

    const QString state = UiText::machineState(
        homed_, moving_, false, estop_, alarm_
    );

    painter.drawText(
        QRectF(left, 5, railWidth, 25),
        Qt::AlignCenter,
        "模拟直线运动平台 — " + state
    );
}
