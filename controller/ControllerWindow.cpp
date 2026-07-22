#include "controller/ControllerWindow.hpp"
#include "shared/LineProtocol.hpp"
#include "shared/UiText.hpp"

#include <QAbstractSocket>
#include <QDateTime>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMap>
#include <QPushButton>
#include <QSpinBox>
#include <QStatusBar>
#include <QStringList>
#include <QTcpSocket>
#include <QTextEdit>
#include <QVBoxLayout>
#include <QWidget>

ControllerWindow::ControllerWindow(QWidget* parent)
    : QMainWindow(parent),
      socket_(new QTcpSocket(this))
{
    setWindowTitle("上位机运动控制器");
    resize(720, 560);

    buildUi();
    connectSignals();
    updateControls();

    statusBar()->showMessage(
        "请先启动硬件模拟器，再连接到 127.0.0.1:5555"
    );
}

void ControllerWindow::buildUi()
{
    auto* central = new QWidget(this);
    auto* rootLayout = new QVBoxLayout(central);

    auto* connectionGroup = new QGroupBox("TCP 连接", central);
    auto* connectionLayout = new QHBoxLayout(connectionGroup);

    hostInput_ = new QLineEdit("127.0.0.1", connectionGroup);
    portInput_ = new QSpinBox(connectionGroup);
    portInput_->setRange(1, 65535);
    portInput_->setValue(5555);

    connectButton_ = new QPushButton("连接", connectionGroup);

    connectionLayout->addWidget(new QLabel("主机：", connectionGroup));
    connectionLayout->addWidget(hostInput_, 1);
    connectionLayout->addWidget(new QLabel("端口：", connectionGroup));
    connectionLayout->addWidget(portInput_);
    connectionLayout->addWidget(connectButton_);

    auto* statusGroup = new QGroupBox("硬件状态", central);
    auto* statusLayout = new QFormLayout(statusGroup);

    connectionLabel_ = new QLabel("未连接", statusGroup);
    hardwareStateLabel_ = new QLabel("未知", statusGroup);
    positionLabel_ = new QLabel("0.0 mm", statusGroup);

    statusLayout->addRow("TCP：", connectionLabel_);
    statusLayout->addRow("设备：", hardwareStateLabel_);
    statusLayout->addRow("X 轴位置：", positionLabel_);

    auto* controlGroup = new QGroupBox("运动指令", central);
    auto* controlLayout = new QFormLayout(controlGroup);

    targetInput_ = new QDoubleSpinBox(controlGroup);
    targetInput_->setRange(0.0, 500.0);
    targetInput_->setDecimals(1);
    targetInput_->setSuffix(" mm");
    targetInput_->setValue(100.0);

    speedInput_ = new QDoubleSpinBox(controlGroup);
    speedInput_->setRange(1.0, 200.0);
    speedInput_->setDecimals(1);
    speedInput_->setSuffix(" mm/s");
    speedInput_->setValue(80.0);

    auto* buttonRow = new QWidget(controlGroup);
    auto* buttonLayout = new QHBoxLayout(buttonRow);
    buttonLayout->setContentsMargins(0, 0, 0, 0);

    homeButton_ = new QPushButton("回零", buttonRow);
    moveButton_ = new QPushButton("移动", buttonRow);
    stopButton_ = new QPushButton("停止", buttonRow);
    statusButton_ = new QPushButton("查询状态", buttonRow);
    resetAlarmButton_ = new QPushButton("复位报警", buttonRow);

    buttonLayout->addWidget(homeButton_);
    buttonLayout->addWidget(moveButton_);
    buttonLayout->addWidget(stopButton_);
    buttonLayout->addWidget(statusButton_);
    buttonLayout->addWidget(resetAlarmButton_);

    controlLayout->addRow("目标位置：", targetInput_);
    controlLayout->addRow("速度：", speedInput_);
    controlLayout->addRow(buttonRow);

    auto* logGroup = new QGroupBox("TCP 通信日志", central);
    auto* logLayout = new QVBoxLayout(logGroup);
    log_ = new QTextEdit(logGroup);
    log_->setReadOnly(true);
    log_->setPlaceholderText(
        "TCP 收发消息将显示在这里。"
    );
    logLayout->addWidget(log_);

    rootLayout->addWidget(connectionGroup);
    rootLayout->addWidget(statusGroup);
    rootLayout->addWidget(controlGroup);
    rootLayout->addWidget(logGroup, 1);

    setCentralWidget(central);
}

void ControllerWindow::connectSignals()
{
    connect(connectButton_, &QPushButton::clicked, this, [this]() {
        if (socket_->state() == QAbstractSocket::ConnectedState ||
            socket_->state() == QAbstractSocket::ConnectingState) {
            disconnectFromHardware();
        } else {
            connectToHardware();
        }
    });

    connect(homeButton_, &QPushButton::clicked, this, [this]() {
        sendCommand("HOME");
    });

    connect(moveButton_, &QPushButton::clicked, this, [this]() {
        sendCommand(
            QString("MOVE %1 %2")
                .arg(targetInput_->value(), 0, 'f', 1)
                .arg(speedInput_->value(), 0, 'f', 1)
        );
    });

    connect(stopButton_, &QPushButton::clicked, this, [this]() {
        sendCommand("STOP");
    });

    connect(statusButton_, &QPushButton::clicked, this, [this]() {
        sendCommand("STATUS");
    });

    connect(resetAlarmButton_, &QPushButton::clicked, this, [this]() {
        sendCommand("RESET");
    });

    connect(socket_, &QTcpSocket::connected, this, [this]() {
        receiveBuffer_.clear();
        connectionLabel_->setText("已连接");
        appendLog("INFO", "TCP 连接已建立");
        sendCommand("HELLO CONTROLLER_APP 1");
        updateControls();
    });

    connect(socket_, &QTcpSocket::disconnected, this, [this]() {
        connectionLabel_->setText("未连接");
        hardwareStateLabel_->setText("未知");
        appendLog("INFO", "TCP 连接已关闭");
        updateControls();
    });

    connect(socket_, &QTcpSocket::readyRead, this, [this]() {
        processIncomingData();
    });

    connect(
        socket_,
        &QTcpSocket::errorOccurred,
        this,
        [this](QAbstractSocket::SocketError) {
            appendLog("ERROR", socket_->errorString());
            updateControls();
        }
    );
}

void ControllerWindow::connectToHardware()
{
    const QString host = hostInput_->text().trimmed();

    if (host.isEmpty()) {
        appendLog("ERROR", "主机地址不能为空");
        return;
    }

    appendLog(
        "INFO",
        QString("正在连接 %1:%2……")
            .arg(host)
            .arg(portInput_->value())
    );

    connectionLabel_->setText("正在连接……");
    socket_->connectToHost(
        host,
        static_cast<quint16>(portInput_->value())
    );
    updateControls();
}

void ControllerWindow::disconnectFromHardware()
{
    appendLog("INFO", "已请求断开连接");
    socket_->disconnectFromHost();
}

void ControllerWindow::sendCommand(const QString& command)
{
    if (socket_->state() != QAbstractSocket::ConnectedState) {
        appendLog("ERROR", "尚未连接硬件模拟器");
        return;
    }

    const QByteArray framed = LineProtocol::frame(command);
    const qint64 accepted = socket_->write(framed);

    if (accepted < 0) {
        appendLog("ERROR", socket_->errorString());
        return;
    }

    appendLog("TX", command);
}

void ControllerWindow::processIncomingData()
{
    receiveBuffer_.append(socket_->readAll());

    const QList<QString> messages =
        LineProtocol::takeCompleteLines(receiveBuffer_);

    for (const QString& message : messages) {
        processMessage(message);
    }
}

void ControllerWindow::processMessage(const QString& message)
{
    appendLog("RX", message);

    if (message.startsWith("STATUS ")) {
        updateStatusFromMessage(message);
        return;
    }

    if (message == "EVENT HOMED") {
        hardwareStateLabel_->setText("就绪");
        return;
    }

    if (message.startsWith("EVENT MOVE_DONE")) {
        hardwareStateLabel_->setText("就绪");
        return;
    }

    if (message == "EVENT ESTOP 1") {
        hardwareStateLabel_->setText("紧急停止");
        return;
    }

    if (message == "EVENT ESTOP 0") {
        hardwareStateLabel_->setText("未回零");
        return;
    }

    if (message == "EVENT ALARM 1") {
        hardwareStateLabel_->setText("报警");
        return;
    }

    if (message == "EVENT ALARM 0") {
        hardwareStateLabel_->setText("未回零");
    }
}

void ControllerWindow::updateStatusFromMessage(const QString& message)
{
    const QStringList parts = message.split(' ', Qt::SkipEmptyParts);
    QMap<QString, QString> values;

    for (qsizetype index = 1; index < parts.size(); ++index) {
        const qsizetype equals = parts[index].indexOf('=');

        if (equals <= 0) {
            continue;
        }

        values.insert(
            parts[index].left(equals),
            parts[index].mid(equals + 1)
        );
    }

    bool positionOk = false;
    const double position =
        values.value("position_mm").toDouble(&positionOk);

    if (positionOk) {
        positionLabel_->setText(
            QString("%1 mm").arg(position, 0, 'f', 1)
        );
    }

    const bool estop = values.value("estop") == "1";
    const bool alarm = values.value("alarm") == "1";
    const bool moving = values.value("moving") == "1";
    const bool homing = values.value("homing") == "1";
    const bool homed = values.value("homed") == "1";

    hardwareStateLabel_->setText(
        UiText::machineState(homed, moving, homing, estop, alarm)
    );
}

void ControllerWindow::updateControls()
{
    const bool connected =
        socket_->state() == QAbstractSocket::ConnectedState;

    const bool connecting =
        socket_->state() == QAbstractSocket::ConnectingState;

    connectButton_->setText(
        connected || connecting ? "断开连接" : "连接"
    );

    hostInput_->setEnabled(!connected && !connecting);
    portInput_->setEnabled(!connected && !connecting);

    homeButton_->setEnabled(connected);
    moveButton_->setEnabled(connected);
    stopButton_->setEnabled(connected);
    statusButton_->setEnabled(connected);
    resetAlarmButton_->setEnabled(connected);
}

void ControllerWindow::appendLog(
    const QString& direction,
    const QString& text
)
{
    const QString timestamp =
        QDateTime::currentDateTime().toString("HH:mm:ss.zzz");

    log_->append(
        QString("[%1] %2  %3")
            .arg(timestamp, UiText::logDirection(direction), text)
    );
}
