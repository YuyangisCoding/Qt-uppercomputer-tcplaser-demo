#pragma once

#include <QByteArray>
#include <QMainWindow>

class QLabel;
class QPushButton;
class QSpinBox;
class QTextEdit;
class QTcpServer;
class QTcpSocket;
class QTimer;
class StageView;

class HardwareSimulatorWindow final : public QMainWindow
{
public:
    explicit HardwareSimulatorWindow(QWidget* parent = nullptr);

private:
    struct MachineState {
        bool homed = false;
        bool moving = false;
        bool homing = false;
        bool estop = false;
        bool alarm = false;

        double positionMm = 230.0;
        double targetMm = 230.0;
        double speedMmPerSecond = 80.0;
    };

    void buildUi();
    void connectSignals();

    void startServer();
    void stopServer();
    void acceptClient();
    void closeClient();
    void processIncomingData();
    void processCommand(const QString& command);

    void sendMessage(const QString& message);
    void sendStatus();
    void updateMotion();
    void stopMotion();
    void updateUi();
    void appendLog(const QString& direction, const QString& text);
    QString machineStateText() const;

    QTcpServer* server_ = nullptr;
    QTcpSocket* client_ = nullptr;
    QTimer* motionTimer_ = nullptr;
    QTimer* statusTimer_ = nullptr;
    QByteArray receiveBuffer_;

    MachineState state_;

    QSpinBox* portInput_ = nullptr;
    QPushButton* serverButton_ = nullptr;
    QLabel* serverStatusLabel_ = nullptr;
    QLabel* clientStatusLabel_ = nullptr;
    QLabel* machineStatusLabel_ = nullptr;

    QPushButton* injectAlarmButton_ = nullptr;
    QPushButton* resetAlarmButton_ = nullptr;
    QPushButton* estopButton_ = nullptr;

    StageView* stageView_ = nullptr;
    QTextEdit* log_ = nullptr;
};
