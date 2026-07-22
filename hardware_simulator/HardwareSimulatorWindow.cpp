#include "hardware_simulator/HardwareSimulatorWindow.hpp"
#include "hardware_simulator/StageView.hpp"
#include "shared/LineProtocol.hpp"
#include "shared/UiText.hpp"

#include <QAbstractSocket>
#include <QDateTime>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHostAddress>
#include <QLabel>
#include <QPushButton>
#include <QRegularExpression>
#include <QSpinBox>
#include <QStatusBar>
#include <QStringList>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTextEdit>
#include <QTimer>
#include <QVBoxLayout>
#include <QWidget>
#include <QtGlobal>

HardwareSimulatorWindow::HardwareSimulatorWindow(QWidget* parent)
    : QMainWindow(parent),
      server_(new QTcpServer(this)),
      motionTimer_(new QTimer(this)),
      statusTimer_(new QTimer(this))
{
    setWindowTitle("激光/运动硬件模拟器");
    resize(820, 650);

    motionTimer_->setInterval(50);
    statusTimer_->setInterval(200);

    buildUi();
    connectSignals();
    updateUi();

    QTimer::singleShot(0, this, [this]() {
        startServer();
    });
}

void HardwareSimulatorWindow::buildUi()
{
    auto* central = new QWidget(this);
    auto* rootLayout = new QVBoxLayout(central);

    auto* serverGroup = new QGroupBox("模拟硬件 TCP 服务器", central);
    auto* serverLayout = new QHBoxLayout(serverGroup);

    portInput_ = new QSpinBox(serverGroup);
    portInput_->setRange(1, 65535);
    portInput_->setValue(5555);

    serverButton_ = new QPushButton("启动服务器", serverGroup);
    serverStatusLabel_ = new QLabel("已停止", serverGroup);
    clientStatusLabel_ = new QLabel("未连接控制器", serverGroup);

    serverLayout->addWidget(new QLabel("端口：", serverGroup));
    serverLayout->addWidget(portInput_);
    serverLayout->addWidget(serverButton_);
    serverLayout->addWidget(new QLabel("服务器：", serverGroup));
    serverLayout->addWidget(serverStatusLabel_);
    serverLayout->addSpacing(16);
    serverLayout->addWidget(new QLabel("客户端：", serverGroup));
    serverLayout->addWidget(clientStatusLabel_, 1);

    auto* animationGroup = new QGroupBox("硬件运动模拟", central);
    auto* animationLayout = new QVBoxLayout(animationGroup);

    machineStatusLabel_ = new QLabel("未回零", animationGroup);
    stageView_ = new StageView(animationGroup);

    animationLayout->addWidget(machineStatusLabel_);
    animationLayout->addWidget(stageView_);

    auto* faultRow = new QWidget(animationGroup);
    auto* faultLayout = new QHBoxLayout(faultRow);
    faultLayout->setContentsMargins(0, 0, 0, 0);

    injectAlarmButton_ = new QPushButton("注入报警", faultRow);
    resetAlarmButton_ = new QPushButton("复位报警", faultRow);
    estopButton_ = new QPushButton("启用急停", faultRow);

    faultLayout->addWidget(injectAlarmButton_);
    faultLayout->addWidget(resetAlarmButton_);
    faultLayout->addWidget(estopButton_);
    faultLayout->addStretch(1);

    animationLayout->addWidget(faultRow);

    auto* logGroup = new QGroupBox("硬件端 TCP 日志", central);
    auto* logLayout = new QVBoxLayout(logGroup);

    log_ = new QTextEdit(logGroup);
    log_->setReadOnly(true);
    log_->setPlaceholderText(
        "模拟器会记录从控制器收到的每条指令。"
    );
    logLayout->addWidget(log_);

    rootLayout->addWidget(serverGroup);
    rootLayout->addWidget(animationGroup);
    rootLayout->addWidget(logGroup, 1);

    setCentralWidget(central);
}

void HardwareSimulatorWindow::connectSignals()
{
    connect(serverButton_, &QPushButton::clicked, this, [this]() {
        if (server_->isListening()) {
            stopServer();
        } else {
            startServer();
        }
    });

    connect(server_, &QTcpServer::newConnection, this, [this]() {
        acceptClient();
    });

    connect(motionTimer_, &QTimer::timeout, this, [this]() {
        updateMotion();
    });

    connect(statusTimer_, &QTimer::timeout, this, [this]() {
        if (client_ != nullptr) {
            sendStatus();
        }
    });

    connect(injectAlarmButton_, &QPushButton::clicked, this, [this]() {
        if (state_.estop) {
            appendLog("INFO", "急停启用时无法注入报警");
            return;
        }

        state_.alarm = true;
        state_.homed = false;
        stopMotion();
        sendMessage("EVENT ALARM 1");
        sendStatus();
        updateUi();
    });

    connect(resetAlarmButton_, &QPushButton::clicked, this, [this]() {
        state_.alarm = false;
        state_.homed = false;
        sendMessage("EVENT ALARM 0");
        sendStatus();
        updateUi();
    });

    connect(estopButton_, &QPushButton::clicked, this, [this]() {
        state_.estop = !state_.estop;
        state_.homed = false;
        stopMotion();

        sendMessage(
            QString("EVENT ESTOP %1").arg(state_.estop ? 1 : 0)
        );
        sendStatus();
        updateUi();
    });
}

void HardwareSimulatorWindow::startServer()
{
    if (server_->isListening()) {
        return;
    }

    const quint16 port =
        static_cast<quint16>(portInput_->value());

    if (!server_->listen(QHostAddress::AnyIPv4, port)) {
        appendLog("ERROR", server_->errorString());
        serverStatusLabel_->setText("启动失败");
        return;
    }

    appendLog(
        "INFO",
        QString("正在监听 0.0.0.0:%1").arg(port)
    );

    serverStatusLabel_->setText(
        QString("正在监听端口 %1").arg(port)
    );
    serverButton_->setText("停止服务器");
    portInput_->setEnabled(false);
    statusTimer_->start();

    statusBar()->showMessage(
        QString("控制器可连接到 127.0.0.1:%1").arg(port)
    );
}

void HardwareSimulatorWindow::stopServer()
{
    closeClient();
    statusTimer_->stop();
    server_->close();

    serverStatusLabel_->setText("已停止");
    serverButton_->setText("启动服务器");
    portInput_->setEnabled(true);

    appendLog("INFO", "服务器已停止");
}

void HardwareSimulatorWindow::acceptClient()
{
    while (server_->hasPendingConnections()) {
        QTcpSocket* incoming = server_->nextPendingConnection();

        if (client_ != nullptr) {
            const QByteArray busy =
                LineProtocol::frame("ERROR code=BUSY message=one_client_only");
            incoming->write(busy);
            incoming->disconnectFromHost();
            incoming->deleteLater();
            continue;
        }

        client_ = incoming;
        receiveBuffer_.clear();

        connect(client_, &QTcpSocket::readyRead, this, [this]() {
            processIncomingData();
        });

        connect(client_, &QTcpSocket::disconnected, this, [this]() {
            appendLog("INFO", "控制器已断开连接");
            closeClient();
        });

        connect(
            client_,
            &QTcpSocket::errorOccurred,
            this,
            [this](QAbstractSocket::SocketError) {
                if (client_ != nullptr) {
                    appendLog("ERROR", client_->errorString());
                }
            }
        );

        const QString peer =
            QString("%1:%2")
                .arg(client_->peerAddress().toString())
                .arg(client_->peerPort());

        clientStatusLabel_->setText(peer);
        appendLog("INFO", "控制器已连接，来源：" + peer);

        sendMessage("WELCOME HARDWARE_SIM 1");
        sendStatus();
    }
}

void HardwareSimulatorWindow::closeClient()
{
    if (client_ == nullptr) {
        clientStatusLabel_->setText("未连接控制器");
        return;
    }

    QTcpSocket* oldClient = client_;
    client_ = nullptr;
    receiveBuffer_.clear();

    oldClient->disconnect(this);
    oldClient->disconnectFromHost();
    oldClient->deleteLater();

    clientStatusLabel_->setText("未连接控制器");
}

void HardwareSimulatorWindow::processIncomingData()
{
    if (client_ == nullptr) {
        return;
    }

    receiveBuffer_.append(client_->readAll());

    const QList<QString> commands =
        LineProtocol::takeCompleteLines(receiveBuffer_);

    for (const QString& command : commands) {
        appendLog("RX", command);
        processCommand(command.trimmed());
    }
}

void HardwareSimulatorWindow::processCommand(const QString& command)
{
    const QStringList parts =
        command.split(' ', Qt::SkipEmptyParts);

    if (parts.isEmpty()) {
        return;
    }

    const QString verb = parts.front().toUpper();

    if (verb == "HELLO") {
        sendMessage("ACK HELLO");
        sendStatus();
        return;
    }

    if (verb == "STATUS") {
        sendStatus();
        return;
    }

    if (verb == "STOP") {
        stopMotion();
        sendMessage("ACK STOP");
        sendStatus();
        updateUi();
        return;
    }

    if (verb == "RESET") {
        if (state_.estop) {
            sendMessage(
                "ERROR code=ESTOP message=release_estop_on_hardware"
            );
            return;
        }

        state_.alarm = false;
        state_.homed = false;
        sendMessage("ACK RESET");
        sendMessage("EVENT ALARM 0");
        sendStatus();
        updateUi();
        return;
    }

    if (state_.estop) {
        sendMessage(
            "ERROR code=ESTOP message=emergency_stop_active"
        );
        return;
    }

    if (state_.alarm) {
        sendMessage(
            "ERROR code=ALARM message=reset_alarm_first"
        );
        return;
    }

    if (verb == "HOME") {
        state_.homing = true;
        state_.moving = true;
        state_.targetMm = 0.0;
        state_.speedMmPerSecond = 100.0;

        stageView_->setTargetMm(state_.targetMm);
        motionTimer_->start();

        sendMessage("ACK HOME");
        sendStatus();
        updateUi();
        return;
    }

    if (verb == "MOVE") {
        if (parts.size() != 3) {
            sendMessage(
                "ERROR code=BAD_FORMAT message=use_MOVE_target_speed"
            );
            return;
        }

        bool targetOk = false;
        bool speedOk = false;

        const double target = parts[1].toDouble(&targetOk);
        const double speed = parts[2].toDouble(&speedOk);

        if (!targetOk || !speedOk) {
            sendMessage(
                "ERROR code=BAD_NUMBER message=target_and_speed_must_be_numeric"
            );
            return;
        }

        if (!state_.homed) {
            sendMessage(
                "ERROR code=NOT_HOMED message=home_axis_first"
            );
            return;
        }

        if (target < 0.0 || target > 500.0) {
            sendMessage(
                "ERROR code=LIMIT message=target_outside_0_to_500_mm"
            );
            return;
        }

        if (speed <= 0.0 || speed > 200.0) {
            sendMessage(
                "ERROR code=SPEED message=speed_outside_0_to_200_mm_per_s"
            );
            return;
        }

        state_.homing = false;
        state_.moving = true;
        state_.targetMm = target;
        state_.speedMmPerSecond = speed;

        stageView_->setTargetMm(state_.targetMm);
        motionTimer_->start();

        sendMessage(
            QString("ACK MOVE target_mm=%1 speed_mm_s=%2")
                .arg(target, 0, 'f', 1)
                .arg(speed, 0, 'f', 1)
        );
        sendStatus();
        updateUi();
        return;
    }

    sendMessage(
        "ERROR code=UNKNOWN_COMMAND message=unsupported_command"
    );
}

void HardwareSimulatorWindow::sendMessage(const QString& message)
{
    if (client_ == nullptr ||
        client_->state() != QAbstractSocket::ConnectedState) {
        return;
    }

    client_->write(LineProtocol::frame(message));
    appendLog("TX", message);
}

void HardwareSimulatorWindow::sendStatus()
{
    sendMessage(
        QString(
            "STATUS homed=%1 moving=%2 homing=%3 estop=%4 alarm=%5 "
            "position_mm=%6 target_mm=%7 speed_mm_s=%8"
        )
            .arg(state_.homed ? 1 : 0)
            .arg(state_.moving ? 1 : 0)
            .arg(state_.homing ? 1 : 0)
            .arg(state_.estop ? 1 : 0)
            .arg(state_.alarm ? 1 : 0)
            .arg(state_.positionMm, 0, 'f', 1)
            .arg(state_.targetMm, 0, 'f', 1)
            .arg(state_.speedMmPerSecond, 0, 'f', 1)
    );
}

void HardwareSimulatorWindow::updateMotion()
{
    if (!state_.moving || state_.estop || state_.alarm) {
        stopMotion();
        updateUi();
        return;
    }

    constexpr double secondsPerTick = 0.05;
    const double maximumStep =
        state_.speedMmPerSecond * secondsPerTick;

    const double difference =
        state_.targetMm - state_.positionMm;

    if (qAbs(difference) <= maximumStep) {
        state_.positionMm = state_.targetMm;
        state_.moving = false;
        motionTimer_->stop();

        if (state_.homing) {
            state_.homing = false;
            state_.homed = true;
            sendMessage("EVENT HOMED");
        } else {
            sendMessage(
                QString("EVENT MOVE_DONE position_mm=%1")
                    .arg(state_.positionMm, 0, 'f', 1)
            );
        }

        sendStatus();
        updateUi();
        return;
    }

    state_.positionMm +=
        difference > 0.0 ? maximumStep : -maximumStep;

    updateUi();
}

void HardwareSimulatorWindow::stopMotion()
{
    state_.moving = false;
    state_.homing = false;
    state_.targetMm = state_.positionMm;
    motionTimer_->stop();

    if (stageView_ != nullptr) {
        stageView_->setTargetMm(state_.targetMm);
    }
}

void HardwareSimulatorWindow::updateUi()
{
    machineStatusLabel_->setText(machineStateText());

    stageView_->setPositionMm(state_.positionMm);
    stageView_->setTargetMm(state_.targetMm);
    stageView_->setMachineFlags(
        state_.homed,
        state_.moving,
        state_.estop,
        state_.alarm
    );

    estopButton_->setText(
        state_.estop ? "解除急停" : "启用急停"
    );

    injectAlarmButton_->setEnabled(!state_.alarm && !state_.estop);
    resetAlarmButton_->setEnabled(state_.alarm && !state_.estop);
}

void HardwareSimulatorWindow::appendLog(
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

QString HardwareSimulatorWindow::machineStateText() const
{
    return UiText::machineState(
        state_.homed,
        state_.moving,
        state_.homing,
        state_.estop,
        state_.alarm
    );
}
