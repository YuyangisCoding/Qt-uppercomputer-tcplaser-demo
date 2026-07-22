#include "controller/ControllerWindow.hpp"

#include <QApplication>

int main(int argc, char* argv[])
{
    QApplication application(argc, argv);

    ControllerWindow window;
    window.show();

    return application.exec();
}
