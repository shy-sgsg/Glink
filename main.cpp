#include <QApplication>
#include "mainwindow.h"

int main(int argc, char *argv[])
{
    QApplication a(argc, argv);
    qputenv("QT_IMAGEIO_MAXALLOC", QByteArray("1073741824")); // Set to 1 GB
    MainWindow w; // 创建主窗口实例
    w.show();    // 显示主窗口
    return a.exec();
}
