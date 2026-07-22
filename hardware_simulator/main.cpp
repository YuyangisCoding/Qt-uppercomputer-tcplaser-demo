#include "hardware_simulator/HardwareSimulatorWindow.hpp"

#include <QApplication>

int main(int argc, char* argv[])
{
    QApplication application(argc, argv);

    HardwareSimulatorWindow window;
    window.show();

    return application.exec();
}
