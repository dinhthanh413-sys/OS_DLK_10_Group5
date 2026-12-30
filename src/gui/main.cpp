#include "../csv/csv.h"
#include <QApplication>
#include <QMainWindow>

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);

    QMainWindow window;
    window.setWindowTitle(
        "OS_DLK_10 - Deadlock Simulator"
    );
    window.resize(1000, 650);
    window.show();

    return app.exec();
}
