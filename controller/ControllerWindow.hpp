#pragma once

#include <QByteArray>
#include <QMainWindow>

class QLabel;
class QLineEdit;
class QPushButton;
class QDoubleSpinBox;
class QSpinBox;
class QTextEdit;
class QTcpSocket;

class ControllerWindow final : public QMainWindow
{
public:
    explicit ControllerWindow(QWidget* parent = nullptr);

private:
    void buildUi();
    void connectSignals();
    void connectToHardware();
    void disconnectFromHardware();
    void sendCommand(const QString& command);
    void processIncomingData();
    void processMessage(const QString& message);
    void updateControls();
    void appendLog(const QString& direction, const QString& text);
    void updateStatusFromMessage(const QString& message);

    QTcpSocket* socket_ = nullptr;
    QByteArray receiveBuffer_;

    QLineEdit* hostInput_ = nullptr;
    QSpinBox* portInput_ = nullptr;
    QPushButton* connectButton_ = nullptr;

    QLabel* connectionLabel_ = nullptr;
    QLabel* hardwareStateLabel_ = nullptr;
    QLabel* positionLabel_ = nullptr;

    QDoubleSpinBox* targetInput_ = nullptr;
    QDoubleSpinBox* speedInput_ = nullptr;
    QPushButton* homeButton_ = nullptr;
    QPushButton* moveButton_ = nullptr;
    QPushButton* stopButton_ = nullptr;
    QPushButton* statusButton_ = nullptr;
    QPushButton* resetAlarmButton_ = nullptr;

    QTextEdit* log_ = nullptr;
};
